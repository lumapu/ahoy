//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_BATTERY)



#include "Battery.hpp"



Battery::Battery(IApp *app, HmSystem *sys, HttpClientQueue* httpQueue, NewDataCb newDataCb)
    : Component(Type::Battery)
    , app {app}
    , sys {sys}

    , cfg {nullptr}

    #if defined(ENABLE_MQTT)
    , mqttTopic {}
    , mqtt {nullptr}
    #endif

    , isInitialized {false}

    , previousTsp {0}

    , newData {false}
    , newDataCb {newDataCb}

    , log {}

    , networkConnected {false}
{}



#if defined(ENABLE_MQTT)
    void Battery::setup(SettingBattery *cfg, const std::string mqttTopic, PubMqtt *mqtt) {
#else /*ENABLE_MQTT*/
    void Battery::setup(SettingBattery *cfg) {
#endif /*ENABLE_MQTT*/
        this->cfg = cfg;
        #if defined(ENABLE_MQTT)
            this->mqttTopic = mqttTopic;
            this->mqtt = mqtt;
        #endif /*ENABLE_MQTT*/

        Log.verbose(DebugPrint::Function::Battery, "bat: setup");

        #if defined(ENABLE_MQTT)
            this->mqtt->subscribe("bat/ctrl/#", PubMqtt::QOS_2);
        #endif /*ENABLE_MQTT*/

        if (this->cfg->enabled) {
            forEachCfg([this](BatteryCfg& batCfg) {
                if (batCfg.enabled) {
                    #if defined(ENABLE_MQTT)
                        if ((batCfg.type == BatteryCfg::BatteryType_t::MqttU) || (batCfg.type == BatteryCfg::BatteryType_t::MqttSoC)) {
                            if(!batCfg.topicSoC.empty())
                                this->mqtt->subscribeExtern(batCfg.topicSoC, PubMqtt::QOS_2);
                            if(!batCfg.topicU.empty())
                                this->mqtt->subscribeExtern(batCfg.topicU, PubMqtt::QOS_2);
                            if(!batCfg.topicP.empty())
                                this->mqtt->subscribeExtern(batCfg.topicP, PubMqtt::QOS_2);
                        }
                    #endif /*ENABLE_MQTT*/
                }
                return true; // continue loop over cfgs
            });
        }

        this->isInitialized = true;
    }



void Battery::loop() {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip when not initialized or not enabled

    this->cleanDeferredCfgDeletes();


    if (millis() < this->previousTsp)
        return;  // skip when it is to fast

    this->previousTsp = millis() + 15000;

    if (this->cfg->debug)
        Log.debug(DebugPrint::Function::Battery, "bat: loop");

    if(!this->networkConnected)
        return; // skip when no network connection

    this->forEachCfg([this](BatteryCfg& cfg) {

        if (!cfg.enabled)
            return true; // skip cfg

        uint8_t bit = cfg.id;
        uint8_t addr = 0;
        while (bit >= 8) {
            bit -= 8;
            addr++;
        }

        if (!cfg.mainSwitchInitialized) {
        //     if (((1 << bit) && store_read<uint8_t>(STORE_ENABLE_PLUGIN_BATTERY_MAiNSWITCH + addr)) > 0) {
        //         cfg.mainSwitch = true;
        //         this->newData = true;
        //     } else {
                cfg.mainSwitch = false;
                this->newData = true;
        //     }
            cfg.mainSwitchInitialized = true;
        }

        Log.info("bat: loop: cfg: %d switch: %d", cfg.id, (uint8_t)cfg.mainSwitch);

        switch (cfg.type) {
            case BatteryCfg::BatteryType_t::None: {
                Log.error("bat: loop: cfg %d failed", cfg.id);
                break;
            }
            case BatteryCfg::BatteryType_t::Hoymiles: {
                Inverter *iv = this->sys->findInverterById(cfg.ivId);
                if (iv == nullptr) {
//                    if (this->cfg.debug)
//                        Log.error("bat: loop: cfg %d switch: %d, iv cfg %d not found", cfg.id, (uint8_t)cfg.mainSwitch, cfg.ivId);
                        Log.error("bat: loop: cfg %d switch: %d, iv cfg %d not found", cfg.id, (uint8_t)cfg.mainSwitch, 1);
                    return true; // skip cfg when inverter not found
                }


                cfg.SoC = 0.0;
                #warning subscribe Voltage DC
                //cfg.U = iv->getChannelFieldValue(CH1, FLD_UDC, rec);
                #warning subscribe Power DC
                //cfg.P = iv->getChannelFieldValue(CH1, FLD_PDC, rec);
                cfg.value = cfg.U;
                break;
            }
            case BatteryCfg::BatteryType_t::MqttU:
            case BatteryCfg::BatteryType_t::MqttSoC:
            default:
                break;
        }

        if ((cfg.mainSwitch == false) && (cfg.value > cfg.limitOn)) {
        //     uint8_t eeValue = store_read<uint8_t>(0 + addr);
        //     eeValue |= (1 << bit);
        //     store_write<uint8_t>(0 + addr, eeValue);

            cfg.mainSwitch = true;

            this->newData = true;

            Log.info("switch on");
        //    Log.info("bat: loop: cfg: %d value: %.2f eeValue %d on %.2f off %.2f", cfg.id, cfg.value, eeValue, cfg.limitOn, cfg.limitOff);
            return true;
        }
        if ((cfg.mainSwitch == true) && (cfg.value < cfg.limitOff)) {
        //     uint8_t eeValue = store_read<uint8_t>(STORE_ENABLE_PLUGIN_BATTERY_MAiNSWITCH + addr);
        //     eeValue &= ~(1 << bit);
        //     store_write<uint8_t>(STORE_ENABLE_PLUGIN_BATTERY_MAiNSWITCH + addr, eeValue);

            cfg.mainSwitch = false;

            this->newData = true;

            Log.info("switch off");
        //    Log.info("bat: loop: cfg: %d value: %.2f eeValue %d on %.2f off %.2f", cfg.id, cfg.value, eeValue, cfg.limitOn, cfg.limitOff);
            return true;
        }

        Log.info("bat: loop: cfg: %d switch: %d", cfg.id, (uint8_t)cfg.mainSwitch);;

        return true;
    });

    if(this->newData && this->newDataCb) {
        this->newData = false;
        (this->newDataCb)();
    }
}



void Battery::onNetworkConnectionChanged(bool connected) {
    this->networkConnected = connected;
}



#if defined(ENABLE_MQTT)
bool Battery::onMqttMessage(const std::string& topic, const std::string& payload) {
    if (!this->isInitialized)
        return false;

    bool topicHasTargetReached = false;

    String baseTopic = this->mqttTopic.c_str();
    if (strncmp(topic.c_str(), baseTopic.c_str(), baseTopic.length()) != 0) {
        this->forEachCfg([this, topic, payload, &topicHasTargetReached](BatteryCfg& cfg) {
            if (!cfg.enabled)
                return true; // continue forEachCfg

            if ((cfg.type != BatteryCfg::BatteryType_t::MqttU) && (cfg.type != BatteryCfg::BatteryType_t::MqttSoC))
                return true; // continue forEachCfg

            // topicSoC
            if (mqttHelper::matchTopic(cfg.topicSoC, topic)) {
                float oldSoC = cfg.SoC;
                if (checkIntegerProperty(topic, cfg.topicSoC, payload, &cfg.SoC, &this->log)) {
                    topicHasTargetReached = true;
                    if (cfg.SoC != oldSoC) {
                        Log.info("bat: mqtt SoC %.2f %", cfg.SoC);
                    } else {
                        Log.debug(DebugPrint::Function::Battery, "bat: mqtt SoC no change %.2f %", cfg.SoC);
                    }
                }
            }

            // topicU
            if (mqttHelper::matchTopic(cfg.topicU, topic)) {
                float oldU = cfg.U;
                if (checkIntegerProperty(topic, cfg.topicU, payload, &cfg.U, &this->log)) {
                    topicHasTargetReached = true;
                    if (cfg.U != oldU) {
                        Log.info("bat: mqtt U %.2f V", cfg.U);
                    } else {
                        Log.debug(DebugPrint::Function::Battery, "bat: mqtt U no change %.2f V", cfg.U);
                    }
                }
            }

            // topicP
            if (mqttHelper::matchTopic(cfg.topicP, topic)) {
                float oldP = cfg.P;
                if (checkIntegerProperty(topic, cfg.topicP, payload, &cfg.P, &this->log)) {
                    topicHasTargetReached = true;
                    if (cfg.P != oldP) {
                        Log.info("bat: mqtt P %.2f W", cfg.P);
                    } else {
                        Log.debug(DebugPrint::Function::Battery, "bat: mqtt P no change %.2f W", cfg.P);
                    }
                }
            }

            switch(cfg.type) {
                case BatteryCfg::BatteryType_t::MqttSoC:
                    cfg.value = cfg.SoC;
                    break;
                case BatteryCfg::BatteryType_t::MqttU:
                    cfg.value = cfg.U;
                    break;
                default:
                   break;
            }

            return true; // continue forEachCfg
        });
    }

    return topicHasTargetReached;
}
#endif



#endif /* #if defined(ENABLE_PLUGIN_BATTERY) */