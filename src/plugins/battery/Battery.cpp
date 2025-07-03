//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_BATTERY)

#include "Battery.hpp"

Battery::Battery(IApp *app, HmSystem *sys, HttpClientHelper* httpHelper, NewDataCb newDataCb)
    : Component("Battery")
    , app {app}
    , sys {sys}

    , cfg {nullptr}

    , isInitialized {false}

    , mqttTopic {}
    , mqtt {nullptr}

    , previousTsp {millis()}

    , newData {false}
    , newDataCb {newDataCb}

    , log {}
{}

void Battery::setup(SettingBattery *cfg, const std::string mqttTopic, PubMqtt *mqtt) {
    this->cfg = cfg;
    this->mqttTopic = mqttTopic;
    this->mqtt = mqtt;

    if(this->mqtt->isConnected())
        this->onMqttConnect();

    this->isInitialized = true;
}

void Battery::loop() {
    this->cleanDeferredCfgDeletes();

    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip when not initialized and not enabled

    if ((millis() - this->previousTsp) <= 15000)
        return;  // skip when it is to fast
    this->previousTsp = millis();

    if (this->cfg->debug)
        Log.debug(DebugPrint::Function::Battery, "bat: loop");

    this->loopThroughCfgs([this](BatteryCfg* cfg) {
        if (cfg == nullptr) {
// TODO: Log
            return true; // skip, continue loopThroughCfgs
        }
        if (!cfg->enabled)
            return true; // skip cfg

        uint8_t bit = cfg->id;
        uint8_t addr = 0;
        while (bit >= 8) {
            bit -= 8;
            addr++;
        }

        if (!cfg->mainSwitchInitialized) {
        //     if (((1 << bit) && store_read<uint8_t>(STORE_PLUGIN_BATTERY_MAiNSWITCH + addr)) > 0) {
        //         cfg->mainSwitch = true;
        //         this->newData = true;
        //     } else {
                cfg->mainSwitch = false;
                this->newData = true;
        //     }
            cfg->mainSwitchInitialized = true;
        }

        Log.info("bat: loop: cfg: %d switch: %d", cfg->id, (uint8_t)cfg->mainSwitch);

        switch (cfg->type) {
            //case BatteryCfg::BatteryType_t::None:
            //    break;
            case BatteryCfg::BatteryType_t::Hoymiles:
                Inverter *iv = this->sys->findInverterById(cfg->ivId);
                if (iv == nullptr) {
//                    if (this->cfg->debug)
//                        Log.error("bat: loop: cfg %d switch: %d, iv cfg %d not found", cfg->id, (uint8_t)cfg->mainSwitch, cfg->ivId);
                        Log.error("bat: loop: cfg %d switch: %d, iv cfg %d not found", cfg->id, (uint8_t)cfg->mainSwitch, 1);
                    return true; // skip cfg when inverter not found
                }

                record_t *rec;
                rec = iv->getRecordStruct(RealTimeRunData_Debug);
                if (rec == nullptr) {
                    Log.error("bat: loop: cfg %d switch: %d, iv cfg %d iv rec RealTimeData_Debug not found", cfg->id, (uint8_t)cfg->mainSwitch, 1);
                    return true;
                }
                cfg->SoC = 0.0;
                cfg->U = iv->getChannelFieldValue(CH1, FLD_UDC, rec);
                cfg->P = iv->getChannelFieldValue(CH1, FLD_PDC, rec);
                cfg->value = cfg->U;
                break;
            //case BatteryCfg::BatteryType_t::MqttU:
            //    break;
            //case BatteryCfg::BatteryType_t::MqttSoC:
            //    break;
            //default:
            //    break;
        }

        if ((cfg->mainSwitch == false) && (cfg->value > cfg->limitOn)) {
        //     uint8_t eeValue = store_read<uint8_t>(0 + addr);
        //     eeValue |= (1 << bit);
        //     store_write<uint8_t>(0 + addr, eeValue);

            cfg->mainSwitch = true;

            this->newData = true;

            Log.info("switch on");
        //    Log.info("bat: loop: cfg: %d value: %.2f eeValue %d on %.2f off %.2f", cfg->id, cfg->value, eeValue, cfg->limitOn, cfg->limitOff);
            return true;
        }
        if ((cfg->mainSwitch == true) && (cfg->value < cfg->limitOff)) {
        //     uint8_t eeValue = store_read<uint8_t>(STORE_PLUGIN_BATTERY_MAiNSWITCH + addr);
        //     eeValue &= ~(1 << bit);
        //     store_write<uint8_t>(STORE_PLUGIN_BATTERY_MAiNSWITCH + addr, eeValue);

            cfg->mainSwitch = false;

            this->newData = true;

            Log.info("switch off");
        //    Log.info("bat: loop: cfg: %d value: %.2f eeValue %d on %.2f off %.2f", cfg->id, cfg->value, eeValue, cfg->limitOn, cfg->limitOff);
            return true;
        }

        Log.info("bat: loop: cfg: %d switch: %d", cfg->id, (uint8_t)cfg->mainSwitch);;

        return true;
    });

    if(this->newData && this->newDataCb) {
        this->newData = false;
        (this->newDataCb)();
    }
}

void Battery::cleanDeferredCfgDeletes() {
    uint32_t now = millis();

    while (!deferredCfgDeletes.empty()) {
        auto& front = deferredCfgDeletes.front();

        if ((int32_t)(now - front.second) >= 0) {  // correct even with millis() overflow
            Log.debug(DebugPrint::Function::Battery, "bat: cleanDeferredCfgDeletes: delete cfg: %d, gen: %d", front.first->id, front.first->generation);
            deferredCfgDeletes.pop();
        } else
            break;
    }
}

uint8_t Battery::getNumberOfCfgs() {
    return this->cfgs.size();
}

BatteryCfg* Battery::addCfg(uint8_t id) {
    BatteryCfg* retval = nullptr;

    std::unique_ptr<BatteryCfg> cfg {new BatteryCfg(id)};
    retval = this->cfgs.emplace_back(std::move(cfg)).get();

    return retval;
}

bool Battery::removeCfg(BatteryCfg* cfg) {
    bool retval = false;

    uint8_t index = cfg->id;
    if (index < (uint8_t)this->cfgs.size() && this->cfgs[index].get() == cfg) {
        auto it = this->cfgs.begin();
        std::advance(it, index);
        it = this->cfgs.erase(it);
    }

    return retval;
}

BatteryCfg* Battery::findCfgById(uint8_t id) {
    BatteryCfg* retval = nullptr;
    if (auto lookup = std::find_if(this->cfgs.begin(), this->cfgs.end(), [id](const std::unique_ptr<BatteryCfg> &cfg) { return cfg->id == id; }); lookup != this->cfgs.end())
        retval = lookup->get();
    return retval;
}

void Battery::loopThroughCfgs(std::function<bool(BatteryCfg* cfg)> cb) {
    for(auto&& cfg : this->cfgs) {
        if(!cb(cfg.get()))
            break;
    }
}

void Battery::onMqttConnect(void) {
    if (!this->isInitialized)
        return;

    this->mqtt->subscribe("bat/ctrl/#", PubMqtt::QOS_2);

    if (!this->cfg->enabled)
        return;

    this->loopThroughCfgs([this](BatteryCfg* cfg) {
        if (cfg == nullptr) {
// TODO: Log
            return true; // skip, continue loopThroughCfgs
        }

        if (!cfg->enabled)
            return true; // continue loopThroughCfgs

        if ((cfg->type != BatteryCfg::BatteryType_t::MqttU) && (cfg->type != BatteryCfg::BatteryType_t::MqttSoC))
            return true; // continue loopThroughCfgs

        if (strcmp(cfg->topicSoC, "") != 0) {
            this->mqtt->subscribeExtern(String(cfg->topicSoC).c_str(), PubMqtt::QOS_2);
        }

        if (strcmp(cfg->topicU, "") != 0) {
            this->mqtt->subscribeExtern(String(cfg->topicU).c_str(), PubMqtt::QOS_2);
        }

        if (strcmp(cfg->topicP, "") != 0) {
            this->mqtt->subscribeExtern(String(cfg->topicP).c_str(), PubMqtt::QOS_2);
        }

        return true; // continue loopThroughCfgs
    });

    return;
}

bool Battery::onMqttMessage(const std::string& topic, const std::string& payload) {
    if (!this->isInitialized)
        return false;

    bool topicHasTargetReached = false;

    String baseTopic = this->mqttTopic.c_str();
    if (strncmp(topic.c_str(), baseTopic.c_str(), baseTopic.length()) != 0) {
        this->loopThroughCfgs([this, topic, payload, &topicHasTargetReached](BatteryCfg* cfg) {

            if (cfg == nullptr) {
                Log.error("bat: mqtt nullptr");
                return true; // continue loopThroughCfgs
            }

            if (!cfg->enabled)
                return true; // continue loopThroughCfgs

            if ((cfg->type != BatteryCfg::BatteryType_t::MqttU) && (cfg->type != BatteryCfg::BatteryType_t::MqttSoC))
                return true; // continue loopThroughCfgs

            // topicSoC
            if (mqttHelper::matchTopic(cfg->topicSoC, topic.c_str())) {
                if (checkIntegerProperty(topic, cfg->topicSoC, payload, &cfg->SoC, &this->log)) {
                    topicHasTargetReached = true;
                    Log.info("bat: mqtt SoC %.2f %", cfg->SoC);
                }
            }

            // topicU
            if (mqttHelper::matchTopic(cfg->topicU, topic.c_str())) {
                if (checkIntegerProperty(topic, cfg->topicU, payload, &cfg->U, &this->log)) {
                    topicHasTargetReached = true;
                    Log.info("bat: mqtt U %.2f V", cfg->U);
                }
            }

            // topicP
            if (mqttHelper::matchTopic(cfg->topicP, topic.c_str())) {
                if (checkIntegerProperty(topic, cfg->topicP, payload, &cfg->P, &this->log)) {
                    topicHasTargetReached = true;
                    Log.info("bat: mqtt P %.2f W", cfg->P);
                }
            }

            switch(cfg->type) {
                case BatteryCfg::BatteryType_t::MqttSoC:
                    cfg->value = cfg->SoC;
                    break;
                case BatteryCfg::BatteryType_t::MqttU:
                    cfg->value = cfg->U;
                    break;
                default:
                   break;
            }

            return true; // continue loopThroughCfgs
        });
    }

    return topicHasTargetReached;
}

bool Battery::onMqttMessage(const char* topic, const uint8_t* payload, size_t len) {
    if (!this->isInitialized)
        return false;

    bool topicHasTargetReached = false;

    if(this->mqttTopic.compare(topic) != 0) {
        this->loopThroughCfgs([this, topic, payload, len, &topicHasTargetReached](BatteryCfg* cfg) {

            if (cfg == nullptr) {
// TODO: Log
                return true; // skip, continue loopThroughCfgs
            }

            if (!cfg->enabled)
                return true; // continue loopThroughCfgs

            if ((cfg->type != BatteryCfg::BatteryType_t::MqttU) && (cfg->type != BatteryCfg::BatteryType_t::MqttSoC))
                return true; // continue loopThroughCfgs

            // topicSoC
            if (mqttHelper::matchTopic(cfg->topicSoC, topic)) {
                if (checkIntegerProperty(topic, cfg->topicSoC, payload, len, &cfg->SoC, &this->log)) {
                    String sPayload = String((const char*)payload).substring(0, len);
                    Log.info("bat: mqtt SoC %.2f %", cfg->SoC);
                }
            }

            // topicU
            if (mqttHelper::matchTopic(cfg->topicU, topic)) {
                if (checkIntegerProperty(topic, cfg->topicU, payload, len, &cfg->U, &this->log)) {
                    String sPayload = String((const char*)payload).substring(0, len);
                    Log.info("bat: mqtt U %.2f V", cfg->U);
                }
            }

            // topicP
            if (mqttHelper::matchTopic(cfg->topicP, topic)) {
                if (checkIntegerProperty(topic, cfg->topicP, payload, len, &cfg->P, &this->log)) {
                    String sPayload = String((const char*)payload).substring(0, len);
                    Log.info("bat: mqtt P %.2f W", cfg->P);
                }
            }

            switch(cfg->type) {
                case BatteryCfg::BatteryType_t::MqttSoC:
                    cfg->value = cfg->SoC;
                    return false;
                    break;
                case BatteryCfg::BatteryType_t::MqttU:
                    cfg->value = cfg->U;
                    return false;
                    break;
                //default:
                //    break;
            }

            return true; // continue loopThroughCfgs
        });
    }

    return topicHasTargetReached;
}

#endif /*PLUGIN_BATTERY*/