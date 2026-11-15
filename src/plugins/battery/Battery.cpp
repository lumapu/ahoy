//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_BATTERY)

    #include "plugins/battery/Battery.h"
    #include "plugins/battery/Battery_Type.h"

    #if defined(ENABLE_UTIL_RTCMEMORY)
        #include "utils/RTCmemory.h"
    #endif /*ENABLE_UTIL_RTCMEMORY*/

Battery::Battery(IApp* app, HmSystem* sys, std::shared_ptr<HttpClientQueue> httpQueue, NewDataCb newDataCb)
    : Component(Type::Battery)
    , app {app}
    , sys {sys}

    , cfg {nullptr}

    #if defined(ENABLE_MQTT)
    , mqttTopic {}
    , mqtt {nullptr}
    #endif

    , isInitialized {false}

    , nextExec {millis() + 10000}

    , newData {false}
    , newDataCb {newDataCb}

    // , log {}

    , networkConnected {false} {
}

    #if defined(ENABLE_MQTT)
void Battery::setup(SettingBattery* setting, const std::string mqttTopic, PubMqtt* mqtt) {
    #else  /*ENABLE_MQTT*/
void Battery::setup(SettingBattery* setting) {
    #endif /*ENABLE_MQTT*/
    this->cfg = setting;
    #if defined(ENABLE_MQTT)
    this->mqttTopic = mqttTopic;
    this->mqtt      = mqtt;
    #endif /*ENABLE_MQTT*/

    Log.verbose(DebugPrint::Function::Battery, "bat: setup");

    // #if defined(ENABLE_MQTT)
    // this->mqtt->subscribe("bat/ctrl/#", PubMqtt::QOS_2);
    // #endif /*ENABLE_MQTT*/

    if (this->cfg->enabled) {
        //     forEachCfg([this](BatteryCfg& batCfg) {
        //         if (batCfg.enabled) {
        //             batCfg.valueIsValid = false;
        // #if defined(ENABLE_MQTT)
        //             if ((batCfg.type == Battery_Type::MqttU) || (batCfg.type == Battery_Type::MqttSoC)) {
        //                 if (!batCfg.topicSoC.empty())
        //                     this->mqtt->subscribeExtern(batCfg.topicSoC, PubMqtt::QOS_2);
        //                 if (!batCfg.topicU.empty())
        //                     this->mqtt->subscribeExtern(batCfg.topicU, PubMqtt::QOS_2);
        //                 if (!batCfg.topicP.empty())
        //                     this->mqtt->subscribeExtern(batCfg.topicP, PubMqtt::QOS_2);
        //             }
        // #endif /*ENABLE_MQTT*/
        //         }
        //         return true; // continue loop over cfgs
        //     });
    }

    this->isInitialized = true;
}

uint32_t Battery::loop() {
    if ((!this->isInitialized) || (!this->cfg->enabled)) {
        return 0; // skip when not initialized or not enabled
    }

    uint32_t Tsp = millis();
    if (Tsp < this->nextExec) {
        return 0; // skip when it is to fast
    }
    this->nextExec = Tsp + 15000;

    if (this->cfg->debug) {
        Log.verbose(DebugPrint::Function::Battery, "loop()");
    }

    this->cleanDeferredCfgDeletes();

    // if(!this->networkConnected)
    //     return; // skip when no network connection

    this->forEachCfg([this, Tsp](BatteryCfg& batCfg) {
        //     if (!batCfg.enabled)
        //         return true; // skip cfg

        //     Log.debug(DebugPrint::Function::Battery, "bat: loop(): cfg: %d", batCfg.id);

        //     switch (batCfg.type) {
        //         case Battery_Type::None: {
        //             Log.error(DebugPrint::Function::Battery, "loop: cfg %d config error, no source available",
        //             batCfg.id); break;
        //         }
        //         case Battery_Type::Hoymiles: {
        //             //                 Inverter *iv = this->sys->findInverterById(batCfg.ivId);
        //             //                 if (iv == nullptr) {
        //             // //                    if (this->setting->debug)
        //             // //                        Log.error(DebugPrint::Function::Battery, "loop: cfg %d switch: %d,
        //             iv cfg
        //             // %d not found", batCfg.id, (uint8_t)batCfg.mainSwitch, batCfg.ivId);
        //             //                         Log.error(DebugPrint::Function::Battery, "loop: cfg %d switch: %d, iv
        //             cfg %d
        //             //                         not found", batCfg.id, (uint8_t)batCfg.mainSwitch, 1);
        //             //                     return true; // skip cfg when inverter not found
        //             //                 }
        //             //                 batCfg.SoC = 0.0;
        //             //                 #warning subscribe Voltage DC
        //             //                 //batCfg.U = iv->getChannelFieldValue(CH1, FLD_UDC, rec);
        //             //                 #warning subscribe Power DC
        //             //                 //batCfg.P = iv->getChannelFieldValue(CH1, FLD_PDC, rec);
        //             //                 batCfg.value = batCfg.U;
        //             // cfg.valueIsValid = true;
        //             break;
        //         }
        //         case Battery_Type::MqttU:
        //         case Battery_Type::MqttSoC:
        //         default: {
        //             break;
        //         }
        //     }

        //     switch (batCfg.state) {
        //         case tristate::True: {
        //             if ((batCfg.valueIsValid) && (batCfg.value < batCfg.limitOff)) {
        //                 batCfg.state = tristate::False;
        //                 RTCmemory::instance().modify([&batCfg](RTCstorage& data) {
        //                     if (batCfg.id < MaxRtcStorageBattery) {
        //                         data.state[batCfg.id] = batCfg.state;
        //                     }
        //                 });
        //                 Log.info(DebugPrint::Function::Battery, "loop(): cfg: %d switch to Off", batCfg.id);
        //                 this->newData = true;
        //             }
        //             break;
        //         }
        //         case tristate::False: {
        //             if ((batCfg.valueIsValid) && (batCfg.value > batCfg.limitOn)) {
        //                 batCfg.state = tristate::True;
        //                 RTCmemory::instance().modify([&batCfg](RTCstorage& data) {
        //                     if (batCfg.id < MaxRtcStorageBattery) {
        //                         data.state[batCfg.id] = batCfg.state;
        //                     }
        //                 });
        //                 Log.info(DebugPrint::Function::Battery, "loop(): cfg: %d switch to On", batCfg.id);
        //                 this->newData = true;
        //             }
        //             break;
        //         }
        //         default: {
        // #if defined(ENABLE_UTIL_RTCMEMORY)
        //             RTCmemory::instance().read([this, &batCfg](const RTCstorage& data) {
        //                 if (batCfg.id < MaxRtcStorageBattery) {
        //                     batCfg.state = data.state[batCfg.id];
        //                     Log.info(DebugPrint::Function::Battery, "loop: cfg: %d, state from RTCmemory: %d",
        //                     batCfg.id,
        //                              (uint8_t)batCfg.state);
        //                     this->newData = true;
        //                 } else {
        //                     batCfg.state = tristate::False;
        //                     Log.warn(DebugPrint::Function::Battery, "loop: cfg: %d, error: id out of range for
        //                     RTCmemory",
        //                              batCfg.id);
        //                     this->newData = true;
        //                 }
        //             });
        // #endif
        //             if (batCfg.state == tristate::Invalid) {
        //                 batCfg.state = tristate::False;
        //                 Log.info(DebugPrint::Function::Battery,
        //                          "loop: cfg: %d, state set to Off because Invalid read from RTCmemory", batCfg.id);
        //                 this->newData = true;
        //             }
        //             break;
        //         }
        //     }

        //     Log.debug(DebugPrint::Function::Battery, "bat: loop(): cfg: %d switch: %d", batCfg.id,
        //     (uint8_t)batCfg.state);

        return true;
    });

    if (this->newData && this->newDataCb) {
        this->newData = false;
        (this->newDataCb)();
    }

    return 0;
}

void Battery::onNetworkConnectionChanged(bool connected) { this->networkConnected = connected; }

    #if defined(ENABLE_MQTT)
bool Battery::onMqttMessage(const std::string& topic, const std::string& payload) {
    if (!this->isInitialized)
        return false;

    bool topicHasTargetReached = false;

    // String baseTopic = this->mqttTopic.c_str();
    // if (strncmp(topic.c_str(), baseTopic.c_str(), baseTopic.length()) != 0) {
    //     this->forEachCfg([this, topic, payload, &topicHasTargetReached](BatteryCfg& cfg) {
    //         if (!cfg.enabled)
    //             return true; // continue forEachCfg

    //         if ((cfg.type != Battery_Type::MqttU) && (cfg.type != Battery_Type::MqttSoC))
    //             return true; // continue forEachCfg

    //         // topicSoC
    //         if (mqttHelper::matchTopic(cfg.topicSoC, topic)) {
    //             float oldSoC = cfg.SoC;
    //             if (checkIntegerProperty(topic, cfg.topicSoC, payload, &cfg.SoC, &this->log)) {
    //                 topicHasTargetReached = true;
    //                 if (cfg.SoC != oldSoC) {
    //                     Log.info(DebugPrint::Function::Battery, "mqtt SoC %.2f %", cfg.SoC);
    //                 } else {
    //                     Log.debug(DebugPrint::Function::Battery, "bat: onMqttMessage(): cfg: %d SoC no change %.2f
    //                     %", cfg.id, cfg.SoC);
    //                 }
    //             }
    //         }

    //         // topicU
    //         if (mqttHelper::matchTopic(cfg.topicU, topic)) {
    //             float oldU = cfg.U;
    //             if (checkIntegerProperty(topic, cfg.topicU, payload, &cfg.U, &this->log)) {
    //                 topicHasTargetReached = true;
    //                 if (cfg.U != oldU) {
    //                     Log.info(DebugPrint::Function::Battery, "mqtt U %.2f V", cfg.U);
    //                 } else {
    //                     Log.debug(DebugPrint::Function::Battery, "bat: onMqttMessage(): cfg: %d U no change %.2f V",
    //                     cfg.id, cfg.U);
    //                 }
    //             }
    //         }

    //         // topicP
    //         if (mqttHelper::matchTopic(cfg.topicP, topic)) {
    //             float oldP = cfg.P;
    //             if (checkIntegerProperty(topic, cfg.topicP, payload, &cfg.P, &this->log)) {
    //                 topicHasTargetReached = true;
    //                 if (cfg.P != oldP) {
    //                     Log.info(DebugPrint::Function::Battery, "mqtt P %.2f W", cfg.P);
    //                 } else {
    //                     Log.debug(DebugPrint::Function::Battery, "bat: onMqttMessage(): cfg: %d P no change %.2f W",
    //                     cfg.id, cfg.P);
    //                 }
    //             }
    //         }

    //         switch(cfg.type) {
    //             case Battery_Type::MqttSoC:
    //                 cfg.value = cfg.SoC;
    //                 cfg.valueIsValid = true;
    //                 break;
    //             case Battery_Type::MqttU:
    //                 cfg.value = cfg.U;
    //                 cfg.valueIsValid = true;
    //                 break;
    //             default:
    //                break;
    //         }

    //         return true; // continue forEachCfg
    //     });
    // }

    return topicHasTargetReached;
}
    #endif

#endif /*ENABLE_PLUGIN_BATTERY*/
