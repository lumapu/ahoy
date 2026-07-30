//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_POWERMETER)



#include "Powermeter.hpp"

#if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER)
    #include <sml.h>
#endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER*/



Powermeter::Powermeter(IApp *app, HmSystem *sys, std::shared_ptr<HttpClientQueue> httpQueue, NewDataCb newDataCb)
    : Component(Type::Powermeter)
    , app {app}
    , sys {sys}

    , cfg {nullptr}

    #if defined(ENABLE_MQTT)
        , mqttTopic {}
        , mqttSendDataAsJSON {false}
        , mqtt {nullptr}
    #endif /*ENABLE_MQTT*/

    , isInitialized {false}

    , previousTsp {0}

    , httpQueue {httpQueue}

    , newData {false}
    , newDataCb {newDataCb}

    , state {state_t::NONE}
    , oldState {state_t::NONE}

    , val {}
    , txTopic {}
    , txPayload {}

    , networkConnected {false}
{}



#if defined(ENABLE_MQTT)
    void Powermeter::setup(SettingPowermeter *cfg, const std::string mqttBaseTopic, bool mqttSendDataAsJSON, PubMqtt *mqtt) {
#else /*ENABLE_MQTT*/
    void Powermeter::setup(SettingPowermeter *cfg) {
#endif /*ENABLE_MQTT*/
        this->cfg = cfg;
        #if defined(ENABLE_MQTT)
            this->mqttTopic = mqttBaseTopic;
            this->mqttSendDataAsJSON = mqttSendDataAsJSON;
            this->mqtt = mqtt;
        #endif /*ENABLE_MQTT*/

        Log.verbose(DebugPrint::Function::Powermeter, "pm: setup");

        #if defined(ENABLE_MQTT)
            this->mqtt->subscribe("pm/ctrl/#", PubMqtt::QOS_2);
        #endif /*ENABLE_MQTT*/

        if (this->cfg->enabled) {
            forEachCfg([this](PowermeterCfg& pmCfg) {
                if (pmCfg.enabled) {
                    #if defined(ENABLE_MQTT) && defined(ENABLE_PLUGIN_POWERMETER_TYPE_MQTT)
                        if (pmCfg.type == PowermeterCfg::PowermeterType::Mqtt) {
                            if (!pmCfg.url.empty()) {
                                this->mqtt->subscribeExtern(pmCfg.url, PubMqtt::QOS_2);
                            }
                        }
                    #endif /*ENABLE_MQTT && ENABLE_PLUGIN_POWERMETER_TYPE_MQTT*/
                }
                return true; // continue forEachCfg
            });
        }

        this->isInitialized = true;
    }



void Powermeter::loop() {
    if ((!this->isInitialized) || (!this->cfg->enabled)) {
        // skip when not initialized and not enabled
        return;
    }

    if ((millis() - this->previousTsp) <= 1000) {
        // skip when it is to fast
        return;
    }
    this->previousTsp = millis();

    Log.verbose(DebugPrint::Function::Powermeter, "pm: loop");

    this->cleanDeferredCfgDeletes();

    this->forEachCfg([this](PowermeterCfg& cfg) {
        if ((millis() - cfg.previousTsp) < ((uint32_t)cfg.wait * 1000)) {
            // skip when it is not time yet
            return true; // continue forEachCfg
        }
        cfg.previousTsp = millis();

        uint8_t cfgId = cfg.id;
        uint8_t cfgGeneration = cfg.generation;

//        switch (this->state) {
//            case NONE:
//                break;
//            case INIT:
//                break;
//            case RUN:
                switch (cfg.type) {

                    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY)
                        case PowermeterCfg::PowermeterType::Shelly:
                            this->loop_Type_Shelly(cfg, cfgId, cfgGeneration);
                            break;
                    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY*/

                    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA)
                        case PowermeterCfg::PowermeterType::Tasmota:
                            this->loop_Type_Tasmota(cfg, cfgId, cfgGeneration);
                            break;
                    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA*/

                    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_MQTT)
                        case PowermeterCfg::PowermeterType::Mqtt:
                            this->loop_Type_Mqtt(cfg, cfgId, cfgGeneration);
                            break;
                    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_MQTT*/

                    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_HICHI)
                        case PowermeterCfg::PowermeterType::Hichi:
                            this->loop_Type_Hichi(cfg, cfgId, cfgGeneration);
                            break;
                    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_HICHI*/

                    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER)
                        case PowermeterCfg::PowermeterType::Tibber:
                            this->loop_Type_Tibber(cfg, cfgId, cfgGeneration);
                            break;
                    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER*/

                    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHRDZM)
                        case PowermeterCfg::PowermeterType::Shrdzm:
                            this->loop_Type_Shrdzm(cfg, cfgId, cfgGeneration);
                            break;
                    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHRDZM*/

                    default:
                        break;
                } // end switch (cfg.type)

//            default:
//                break;
//        } // end switch (this->state)

        return true; // continue forEachCfg
    });

    if (this->newData && this->newDataCb) {
        this->newData = false;
        (this->newDataCb)();
    }
}



#if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY)
void Powermeter::loop_Type_Shelly(PowermeterCfg& cfg, uint8_t cfgId, uint8_t cfgGeneration) {

    Log.debug(DebugPrint::Function::Powermeter, "pm: loop: cfg: %d state: %d", cfg.id, cfg.state);

    switch (cfg.state) {

        case PowermeterCfg::state_t::ERROR:
#warning("TODO: Errorhandling implementieren")
// Statusseite Powermeter blinkt mit gelbem Ausrufezeichen
// Status über MQTT melden
//            if (cfg.errorState < 3) {
//            } else {}
            cfg.state = PowermeterCfg::state_t::SEND_REQUEST;
            cfg.wait = minWaitTime;
            break;

        case PowermeterCfg::state_t::FAILED:
            if (cfg.errorState < 255) {
                cfg.errorState++;
            }
            Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d - Request failed, retrying ...", cfg.id);
            cfg.state = PowermeterCfg::state_t::ERROR;
            cfg.wait = noWaitTime;
            break;

        case PowermeterCfg::state_t::OK:
            if (cfg.errorState > 0) {
                cfg.errorState--;
            }

            Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d power: P: %.1f W, P1: %.1f W, P2: %.1f W, P3: %.1f W", cfg.id, cfg.powerSum, cfg.powerL1, cfg.powerL2, cfg.powerL3);

            Log.debug(DebugPrint::Function::Powermeter, "pm: loop: cfg: %d - Request successful - state: %d", cfg.id, cfg.errorState);
            cfg.state = PowermeterCfg::state_t::SEND_REQUEST;
            cfg.wait = cfg.refresh;
            break;

        case PowermeterCfg::state_t::WAIT_FOR_RESPONSE:
            Log.error(DebugPrint::Function::Powermeter, "loop: cfg: %d - Request timeout", cfg.id);
//            httpQueue->del(cfg.url);
            cfg.state = PowermeterCfg::state_t::FAILED;
            cfg.wait = noWaitTime;
            break;

        case PowermeterCfg::state_t::SEND_REQUEST:
            httpQueue->add(cfg.url, "", HttpClientQueue::AcceptType::All, [this, cfgId, cfgGeneration](uint32_t queueId, int returnCode, std::string payload) {
                PowermeterCfg* cfg = findCfgById(cfgId);

                if (!cfg) {
                    Log.error(DebugPrint::Function::Powermeter, "cfg %d - Request cfg not found", cfgId);
                    cfg->state = PowermeterCfg::state_t::FAILED;
                    cfg->wait = minWaitTime;
                    return;
                }

                if (cfg->generation != cfgGeneration) {
                    Log.debug(DebugPrint::Function::Powermeter, "cfg %d - Ignoring response for outdated configuration", cfgId);
                    cfg->state = PowermeterCfg::state_t::FAILED;
                    cfg->wait = minWaitTime;
                    return;
                }

                Log.debug(DebugPrint::Function::Powermeter, "pm: loop: cfg: %d - Request received response", cfg->id);

                if (returnCode != this->HttpCodeOk) {
                    Log.error(DebugPrint::Function::Powermeter, "loop: cfg: %d - Request %d received error: %d", cfg->id, queueId, returnCode);
                    cfg->state = PowermeterCfg::state_t::FAILED;
                    cfg->wait = minWaitTime;
                    return;
                }

                if (payload.length() == 0) {
                    Log.error(DebugPrint::Function::Powermeter, "loop: cfg: %d - Request received empty payload", cfg->id);
                    cfg->state = PowermeterCfg::state_t::FAILED;
                    cfg->wait = minWaitTime;
                    return;
                }

                size_t start = payload.find('{');
                if (start == std::string::npos) {
                    Log.error(DebugPrint::Function::Powermeter, "loop: cfg: %d - Request payload contains no JSON object", cfg->id);
                    cfg->state = PowermeterCfg::state_t::FAILED;
                    cfg->wait = minWaitTime;
                    return;
                }

                const char* jsonPayload = payload.c_str() + start;
                size_t jsonLen = payload.length() - start;
                size_t capacity = jsonLen * 2;
                size_t freeHeapBlock = ESP.getMaxAllocHeap();

                if (capacity > freeHeapBlock) {
                    Log.error(DebugPrint::Function::Powermeter, "loop: cfg: %d - Request memory: required: %d, max allocatable block: %d", cfg->id, capacity, freeHeapBlock);
                    cfg->state = PowermeterCfg::state_t::FAILED;
                    cfg->wait = minWaitTime;
                    return;
                }

                DynamicJsonDocument doc(capacity);
                DeserializationError error = deserializeJson(doc, jsonPayload, jsonLen);

                if (error || doc.overflowed()) {
                    Log.error(DebugPrint::Function::Powermeter,
                        "loop: cfg: %d error: request deserializeJson: %s overflow=%u docCap=%u docMem=%u",
                        cfg->id,
                        error.c_str(),
                        doc.overflowed(),
                        doc.capacity(),
                        doc.memoryUsage()
                    );
                    cfg->state = PowermeterCfg::state_t::FAILED;
                    cfg->wait = minWaitTime;
                    return;
                }

                cfg->powerSum = evaluateJsonExpression(doc, cfg->jsonPathPowerSum);
                cfg->powerL1 = evaluateJsonExpression(doc, cfg->jsonPathPowerL1);
                cfg->powerL2 = evaluateJsonExpression(doc, cfg->jsonPathPowerL2);
                cfg->powerL3 = evaluateJsonExpression(doc, cfg->jsonPathPowerL3);
                cfg->consum = evaluateJsonExpression(doc, cfg->jsonPathConsum);
                cfg->deliver = evaluateJsonExpression(doc, cfg->jsonPathDeliver);

                doc.clear();

                Data.set(SubscriptionTopic::makePowermeter(cfg->id, Powermeter_DataField::PowerSum), cfg->powerSum, DataRegistry::DefaultTtlPowermeter);
                Data.set(SubscriptionTopic::makePowermeter(cfg->id, Powermeter_DataField::PowerL1), cfg->powerL1, DataRegistry::DefaultTtlPowermeter);
                Data.set(SubscriptionTopic::makePowermeter(cfg->id, Powermeter_DataField::PowerL2), cfg->powerL2, DataRegistry::DefaultTtlPowermeter);
                Data.set(SubscriptionTopic::makePowermeter(cfg->id, Powermeter_DataField::PowerL3), cfg->powerL3, DataRegistry::DefaultTtlPowermeter);
                Data.set(SubscriptionTopic::makePowermeter(cfg->id, Powermeter_DataField::EnergyImport), cfg->consum, DataManagement::DataPoint::Infinity);
                Data.set(SubscriptionTopic::makePowermeter(cfg->id, Powermeter_DataField::EnergyExport), cfg->deliver, DataManagement::DataPoint::Infinity);

                this->newData = true;

                #if defined(ENABLE_MQTT)
                    this->sendData(cfg);
                #endif /*ENABLE_MQTT*/

                cfg->state = PowermeterCfg::state_t::OK;
                cfg->wait = noWaitTime;
            });
            Log.verbose(DebugPrint::Function::Powermeter, "pm: loop: cfg: %d state: %d -> %d", cfg.id, cfg.state, PowermeterCfg::state_t::WAIT_FOR_RESPONSE);
            cfg.state = PowermeterCfg::state_t::WAIT_FOR_RESPONSE;
            cfg.wait = cfg.refresh;
            if (cfg.wait < minWaitTime) {
                cfg.wait = minWaitTime; // minimum wait time to receive response
            }
            break;

        case PowermeterCfg::state_t::ENABLED:
            Log.verbose(DebugPrint::Function::Powermeter, "pm: loop: cfg: %d state: %d -> %d", cfg.id, cfg.state, PowermeterCfg::state_t::SEND_REQUEST);
            cfg.state = PowermeterCfg::state_t::SEND_REQUEST;
            cfg.wait = noWaitTime;
            break;

        case PowermeterCfg::state_t::NONE:
        default:
            Log.verbose(DebugPrint::Function::Powermeter, "pm: loop: cfg: %d state: %d", cfg.id, cfg.state);
            cfg.wait = maxWaitTime;
            if (cfg.enabled) {
                Log.verbose(DebugPrint::Function::Powermeter, "pm: loop: cfg: %d state: %d -> %d", cfg.id, cfg.state, PowermeterCfg::state_t::ENABLED);
                cfg.state = PowermeterCfg::state_t::ENABLED;
                cfg.wait = noWaitTime;
            }
            break;

    }
}
#endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY*/



#if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA)
void Powermeter::loop_Type_Tasmota(PowermeterCfg& cfg, uint8_t cfgId, uint8_t cfgGeneration) {
    switch (cfg.state) {
        case PowermeterCfg::state_t::ENABLED:
// TODO:
            break;
        case PowermeterCfg::state_t::NONE:
        default:
// TODO:
            if (cfg.enabled) {
                                if (this->cfg->debug) {
                                    Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d state: %d -> %d", cfg.id, cfg.state, PowermeterCfg::state_t::ENABLED);
                                }
                cfg.state = PowermeterCfg::state_t::ENABLED;
            }
            break;
    }
}
#endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA*/



#if defined(ENABLE_PLUGIN_POWERMETER_TYPE_MQTT)
void Powermeter::loop_Type_Mqtt(PowermeterCfg& cfg, uint8_t cfgId, uint8_t cfgGeneration) {
//    switch (cfg.state) {
//                        case PowermeterCfg::state_t::MQTT:
// TODO:
//                            // nothing to do, everything is handled in onMqttMessage
//                            break;
//        case PowermeterCfg::state_t::ENABLED:
// TODO:
//                                    // subscribe topic
//                                    this->mqtt->subscribeExtern(cfg.url, PubMqtt::QOS_2);
//                                    // log
//                                    if (this->cfg->debug) {
//                                        Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d state: %d -> %d", cfg.id, cfg.state, PowermeterCfg::state_t::MQTT);
//                                    }
//                                    // next state
//                                    cfg.state = PowermeterCfg::state_t::MQTT;
//            break;
//        case PowermeterCfg::state_t::NONE:
//        default:
// TODO:
//            if (cfg.enabled) {
//                if (this->cfg->debug) {
//                    Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d state: %d -> %d", cfg.id, cfg.state, PowermeterCfg::state_t::ENABLED);
//                }
//                cfg.state = PowermeterCfg::state_t::ENABLED;
//            }
//            break;
//    }
}
#endif /*ENABLE_PLUGIN_POWERMETER_TYPE_MQTT*/



#if defined(ENABLE_PLUGIN_POWERMETER_TYPE_HICHI)
void Powermeter::loop_Type_Hichi(PowermeterCfg& cfg, uint8_t cfgId, uint8_t cfgGeneration) {
    switch (cfg.state) {
        case PowermeterCfg::state_t::ENABLED:
// TODO:
            break;
        case PowermeterCfg::state_t::NONE:
        default:
// TODO:
            if (cfg.enabled) {
                                if (this->cfg->debug) {
                                    Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d state: %d -> %d", cfg.id, cfg.state, PowermeterCfg::state_t::ENABLED);
                                }
                cfg.state = PowermeterCfg::state_t::ENABLED;
            }
            break;
    }
}
#endif /*ENABLE_PLUGIN_POWERMETER_TYPE_HICHI*/



#if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER)
void Powermeter::loop_Type_Tibber(PowermeterCfg& cfg, uint8_t cfgId, uint8_t cfgGeneration) {

    Log.debug(DebugPrint::Function::Powermeter, "pm: loop: cfg: %d state: %d", cfg.id, cfg.state);

    switch (cfg.state) {

        case PowermeterCfg::state_t::ERROR:
#warning("TODO: Errorhandling implementieren")
// Statusseite Powermeter blinkt mit gelbem Ausrufezeichen
// Status über MQTT melden
//            if (cfg.errorState < 3) {
//            } else {}
            cfg.state = PowermeterCfg::state_t::SEND_REQUEST;
            cfg.wait = 1;
            break;

        case PowermeterCfg::state_t::FAILED:
            if (cfg.errorState < 255) {
                cfg.errorState++;
            }
            Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d - Request failed, retrying ...", cfg.id);
            cfg.state = PowermeterCfg::state_t::ERROR;
            cfg.wait = 0;
            break;

        case PowermeterCfg::state_t::OK:
            if (cfg.errorState > 0) {
                cfg.errorState--;
            }

            Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d power: P: %.1f W, P1: %.1f W, P2: %.1f W, P3: %.1f W", cfg.id, cfg.powerSum, cfg.powerL1, cfg.powerL2, cfg.powerL3);

            Log.debug(DebugPrint::Function::Powermeter, "pm: loop: cfg: %d - Request successful - state: %d", cfg.id, cfg.errorState);
            cfg.state = PowermeterCfg::state_t::SEND_REQUEST;
            cfg.wait = cfg.refresh;
            break;

        case PowermeterCfg::state_t::WAIT_FOR_RESPONSE:
            Log.error(DebugPrint::Function::Powermeter, "loop: cfg: %d - Request timeout", cfg.id);
            cfg.state = PowermeterCfg::state_t::FAILED;
            cfg.wait = 0;
            break;

        case PowermeterCfg::state_t::SEND_REQUEST:
            httpQueue->add(cfg.url, "", HttpClientQueue::AcceptType::All, [this, cfgId, cfgGeneration](uint32_t queueId, int returnCode, std::string payload) {
                PowermeterCfg* cfg = findCfgById(cfgId);

                if (!cfg) {
                    Log.error(DebugPrint::Function::Powermeter, "cfg %d - Request cfg not found", cfgId);
                    cfg->state = PowermeterCfg::state_t::FAILED;
                    cfg->wait = minWaitTime;
                    return;
                }

                if (cfg->generation != cfgGeneration) {
                    Log.debug(DebugPrint::Function::Powermeter, "cfg %d - Ignoring response for outdated configuration", cfgId);
                    cfg->state = PowermeterCfg::state_t::FAILED;
                    cfg->wait = minWaitTime;
                    return;
                }

                Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d - Request received response", cfg->id);

                if (returnCode != this->HttpCodeOk) {
                    Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d - Request %d received error: %d", cfg->id, queueId, returnCode);
                    cfg->state = PowermeterCfg::state_t::FAILED;
                    cfg->wait = 1;
                    cfg->errorState++;
                    return;
                }

                if (payload.length() == 0) {
                    Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d - Request received empty payload", cfg->id);
                    cfg->state = PowermeterCfg::state_t::FAILED;
                    cfg->wait = 1;
                    cfg->errorState++;
                    return;
                }

                float _powerMeterTotal = 0.0;
                float _powerMeter1Power = 0.0;
                float _powerMeter2Power = 0.0;
                float _powerMeter3Power = 0.0;
                float _powerMeterImport = 0.0;
                float _powerMeterExport = 0.0;

                const std::list<OBISHandler> smlHandlerList{
                    {{0x01, 0x00, 0x10, 0x07, 0x00, 0xff}, &smlOBISW, &_powerMeterTotal},   // OBIS-Kennzahl für momentane Wirkleistung Gesamt
                    {{0x01, 0x00, 0x24, 0x07, 0x00, 0xff}, &smlOBISW, &_powerMeter1Power},  // OBIS-Kennzahl für momentane Wirkleistung in Phase L1
                    {{0x01, 0x00, 0x38, 0x07, 0x00, 0xff}, &smlOBISW, &_powerMeter2Power},  // OBIS-Kennzahl für momentane Wirkleistung in Phase L2
                    {{0x01, 0x00, 0x4c, 0x07, 0x00, 0xff}, &smlOBISW, &_powerMeter3Power},  // OBIS-Kennzahl für momentane Wirkleistung in Phase L3
                    {{0x01, 0x00, 0x01, 0x08, 0x00, 0xff}, &smlOBISWh, &_powerMeterImport},
                    {{0x01, 0x00, 0x02, 0x08, 0x00, 0xff}, &smlOBISWh, &_powerMeterExport}
                };

                double readVal = 0;
                unsigned char c;

                for (int i = 0; i < payload.length(); ++i) {
                    c = payload[i];
                    sml_states_t smlCurrentState = smlState(c);

                    switch (smlCurrentState) {
                        case SML_LISTEND:
                            for (auto &handler : smlHandlerList) {
                                if (smlOBISCheck(handler.OBIS)) {
                                    handler.Fn(readVal);
                                    *handler.Arg = readVal;
                                }
                            }
                            break;
                        case SML_FINAL:
                            cfg->powerSum = _powerMeterTotal;
                            cfg->powerL1 = _powerMeter1Power;
                            cfg->powerL2 = _powerMeter2Power;
                            cfg->powerL3 = _powerMeter3Power;
                            cfg->consum = _powerMeterImport / 1000.0f; // Wh -> kWh
                            cfg->deliver = _powerMeterExport / 1000.0f; // Wh -> kWh

                            Data.set(SubscriptionTopic::makePowermeter(cfg->id, Powermeter_DataField::PowerSum), cfg->powerSum, DataRegistry::DefaultTtlPowermeter);
                            Data.set(SubscriptionTopic::makePowermeter(cfg->id, Powermeter_DataField::PowerL1), cfg->powerL1, DataRegistry::DefaultTtlPowermeter);
                            Data.set(SubscriptionTopic::makePowermeter(cfg->id, Powermeter_DataField::PowerL2), cfg->powerL2, DataRegistry::DefaultTtlPowermeter);
                            Data.set(SubscriptionTopic::makePowermeter(cfg->id, Powermeter_DataField::PowerL3), cfg->powerL3, DataRegistry::DefaultTtlPowermeter);
                            Data.set(SubscriptionTopic::makePowermeter(cfg->id, Powermeter_DataField::EnergyImport), cfg->consum, DataManagement::DataPoint::Infinity);
                            Data.set(SubscriptionTopic::makePowermeter(cfg->id, Powermeter_DataField::EnergyExport), cfg->deliver, DataManagement::DataPoint::Infinity);

                            this->newData = true;

                            #if defined(ENABLE_MQTT)
                                this->sendData(cfg);
                            #endif /*ENABLE_MQTT*/

                            cfg->state = PowermeterCfg::state_t::OK;
                            cfg->wait = 0;
                            break;
                        default:
                            break;
                    }
                }
            });
            Log.verbose(DebugPrint::Function::Powermeter, "pm: loop: cfg: %d state: %d -> %d", cfg.id, cfg.state, PowermeterCfg::state_t::WAIT_FOR_RESPONSE);
            cfg.state = PowermeterCfg::state_t::WAIT_FOR_RESPONSE;
            cfg.wait = 2;
            break;

        case PowermeterCfg::state_t::ENABLED:
            Log.verbose(DebugPrint::Function::Powermeter, "pm: loop: cfg: %d state: %d -> %d", cfg.id, cfg.state, PowermeterCfg::state_t::SEND_REQUEST);
            cfg.state = PowermeterCfg::state_t::SEND_REQUEST;
            cfg.wait = 0;
            break;

        case PowermeterCfg::state_t::NONE:
        default:
            Log.verbose(DebugPrint::Function::Powermeter, "pm: loop: cfg: %d state: %d", cfg.id, cfg.state);
            cfg.wait = 60;
            if (cfg.enabled) {
                Log.verbose(DebugPrint::Function::Powermeter, "pm: loop: cfg: %d state: %d -> %d", cfg.id, cfg.state, PowermeterCfg::state_t::ENABLED);
                cfg.state = PowermeterCfg::state_t::ENABLED;
                cfg.wait = 0;
            }
            break;

    }
}
#endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER*/



#if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHRDZM)
void Powermeter::loop_Type_Shrdzm(PowermeterCfg& cfg, uint8_t cfgId, uint8_t cfgGeneration) {

    Log.debug(DebugPrint::Function::Powermeter, "pm: loop: cfg: %d state: %d", cfg.id, cfg.state);

    switch (cfg.state) {

        case PowermeterCfg::state_t::ERROR:
#warning("TODO: Errorhandling implementieren")
// Statusseite Powermeter blinkt mit gelbem Ausrufezeichen
// Status über MQTT melden
//            if (cfg.errorState < 3) {
//            } else {}
            cfg.state = PowermeterCfg::state_t::SEND_REQUEST;
            cfg.wait = 1;
            break;

        case PowermeterCfg::state_t::FAILED:
            if (cfg.errorState < 255) {
                cfg.errorState++;
            }
            Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d - Request failed, retrying ...", cfg.id);
            cfg.state = PowermeterCfg::state_t::ERROR;
            cfg.wait = 0;
            break;

        case PowermeterCfg::state_t::OK:
            if (cfg.errorState > 0) {
                cfg.errorState--;
            }

            Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d power: P: %.1f W, P1: %.1f W, P2: %.1f W, P3: %.1f W", cfg.id, cfg.powerSum, cfg.powerL1, cfg.powerL2, cfg.powerL3);

            Log.debug(DebugPrint::Function::Powermeter, "pm: loop: cfg: %d - Request successful - state: %d", cfg.id, cfg.errorState);
            cfg.state = PowermeterCfg::state_t::SEND_REQUEST;
            cfg.wait = cfg.refresh;
            break;

        case PowermeterCfg::state_t::WAIT_FOR_RESPONSE:
            Log.error(DebugPrint::Function::Powermeter, "loop: cfg: %d - Request timeout", cfg.id);
            cfg.state = PowermeterCfg::state_t::FAILED;
            cfg.wait = 0;
            break;

        case PowermeterCfg::state_t::SEND_REQUEST:
            httpQueue->add(cfg.url, "", HttpClientQueue::AcceptType::All, [this, cfgId, cfgGeneration](uint32_t queueId, int returnCode, std::string payload) {
                PowermeterCfg* cfg = findCfgById(cfgId);

                if (!cfg) {
                    Log.error(DebugPrint::Function::Powermeter, "cfg %d - Request cfg not found", cfgId);
                    cfg->state = PowermeterCfg::state_t::FAILED;
                    cfg->wait = minWaitTime;
                    return;
                }

                if (cfg->generation != cfgGeneration) {
                    Log.debug(DebugPrint::Function::Powermeter, "cfg %d - Ignoring response for outdated configuration", cfgId);
                    cfg->state = PowermeterCfg::state_t::FAILED;
                    cfg->wait = minWaitTime;
                    return;
                }

                Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d - Request received response", cfg->id);

                if (returnCode != this->HttpCodeOk) {
                    Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d - Request %d received error: %d", cfg->id, queueId, returnCode);
                    cfg->state = PowermeterCfg::state_t::FAILED;
                    cfg->wait = 1;
                    cfg->errorState++;
                    return;
                }

                if (payload.length() == 0) {
                    Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d - Request received empty payload", cfg->id);
                    cfg->state = PowermeterCfg::state_t::FAILED;
                    cfg->wait = 1;
                    cfg->errorState++;
                    return;
                }

                size_t start = payload.find('{');
                if (start == std::string::npos) {
                    Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d - Request payload contains no JSON object", cfg->id);
                    cfg->state = PowermeterCfg::state_t::FAILED;
                    cfg->wait = 2;
                    cfg->errorState++;
                    return;
                }

                const char* jsonPayload = payload.c_str() + start;
                size_t jsonLen = payload.length() - start;
                size_t capacity = jsonLen * 2;
                size_t freeHeapBlock = ESP.getMaxAllocHeap();

                if (capacity > freeHeapBlock) {
                    Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d - Request memory: required: %d, max allocatable block: %d", cfg->id, capacity, freeHeapBlock);
                    cfg->state = PowermeterCfg::state_t::FAILED;
                    cfg->wait = 2;
                    cfg->errorState++;
                    return;
                }

                DynamicJsonDocument doc(capacity);
                DeserializationError error = deserializeJson(doc, jsonPayload, jsonLen);

                if (error || doc.overflowed()) {
                    Log.info(DebugPrint::Function::Powermeter,
                        "loop: cfg: %d error: request deserializeJson: %s overflow=%u docCap=%u docMem=%u",
                        cfg->id,
                        error.c_str(),
                        doc.overflowed(),
                        doc.capacity(),
                        doc.memoryUsage()
                    );
                    cfg->state = PowermeterCfg::state_t::FAILED;
                    cfg->wait = 1;
                    cfg->errorState++;
                    return;
                }

                cfg->powerSum = evaluateJsonExpression(doc, cfg->jsonPathPowerSum);
                //cfg->powerL1 = evaluateJsonExpression(*doc, cfg->jsonPathPowerL1);
                //cfg->powerL2 = evaluateJsonExpression(*doc, cfg->jsonPathPowerL2);
                //cfg->powerL3 = evaluateJsonExpression(*doc, cfg->jsonPathPowerL3);
                //cfg->consum = evaluateJsonExpression(*doc, cfg->jsonPathConsum);
                //cfg->deliver = evaluateJsonExpression(*doc, cfg->jsonPathDeliver);

                Data.set(SubscriptionTopic::makePowermeter(cfg->id, Powermeter_DataField::PowerSum), cfg->powerSum, DataRegistry::DefaultTtlPowermeter);
                /*Data.set(SubscriptionTopic::makePowermeter(cfg->id, Powermeter_DataField::PowerL1), cfg->powerL1);
                Data.set(SubscriptionTopic::makePowermeter(cfg->id, Powermeter_DataField::PowerL2), cfg->powerL2);
                Data.set(SubscriptionTopic::makePowermeter(cfg->id, Powermeter_DataField::PowerL3), cfg->powerL3);
                Data.set(SubscriptionTopic::makePowermeter(cfg->id, Powermeter_DataField::EnergyImport), cfg->consum);
                Data.set(SubscriptionTopic::makePowermeter(cfg->id, Powermeter_DataField::EnergyExport), cfg->deliver);*/

                this->newData = true;

                #if defined(ENABLE_MQTT)
                    this->sendData(cfg);
                #endif /*ENABLE_MQTT*/

                cfg->state = PowermeterCfg::state_t::OK;
                cfg->wait = 0;
            });
            Log.verbose(DebugPrint::Function::Powermeter, "pm: loop: cfg: %d state: %d -> %d", cfg.id, cfg.state, PowermeterCfg::state_t::WAIT_FOR_RESPONSE);
            cfg.state = PowermeterCfg::state_t::WAIT_FOR_RESPONSE;
            cfg.wait = 2;
            break;

        case PowermeterCfg::state_t::ENABLED:
            Log.verbose(DebugPrint::Function::Powermeter, "pm: loop: cfg: %d state: %d -> %d", cfg.id, cfg.state, PowermeterCfg::state_t::SEND_REQUEST);
            cfg.state = PowermeterCfg::state_t::SEND_REQUEST;
            cfg.wait = 0;
            break;

        case PowermeterCfg::state_t::NONE:
        default:
            Log.verbose(DebugPrint::Function::Powermeter, "pm: loop: cfg: %d state: %d", cfg.id, cfg.state);
            cfg.wait = 60;
            if (cfg.enabled) {
                Log.verbose(DebugPrint::Function::Powermeter, "pm: loop: cfg: %d state: %d -> %d", cfg.id, cfg.state, PowermeterCfg::state_t::ENABLED);
                cfg.state = PowermeterCfg::state_t::ENABLED;
                cfg.wait = 0;
            }
            break;

    }
}
#endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHRDZM*/



void Powermeter::onNetworkConnectionChanged(bool connected) {
    this->networkConnected = connected;
}



#if defined(ENABLE_MQTT)
bool Powermeter::onMqttMessage(const std::string& topic, const std::string& payload) {
    if (!this->isInitialized) {
        return false;
    }

    bool topicHasTargetReached = false;

    this->forEachCfg([this, topic, payload, &topicHasTargetReached](PowermeterCfg& cfg) {
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_MQTT)
            if (!cfg.enabled) {
                Log.verbose(DebugPrint::Function::Powermeter, "pm: cfg %u: topic %s ignored, cfg is disabled", cfg.id, topic.c_str());
                return true; // continue forEachCfg
            }

            if (cfg.type != PowermeterCfg::PowermeterType::Mqtt) {
                Log.verbose(DebugPrint::Function::Powermeter, "pm: cfg %u: topic %s ignored, cfg pm is not mqtt", cfg.id, topic.c_str());
                return true; // continue forEachCfg
            }

            if (cfg.url.empty()) {
                Log.error(DebugPrint::Function::Powermeter, "cfg %u: topic %s ignored, cfg url is empty", cfg.id, topic.c_str());
                return true; // continue forEachCfg
            }

            if (!mqttHelper::matchTopic(cfg.url, topic)) {
                Log.debug(DebugPrint::Function::Powermeter, "pm: cfg %u: topic %s ignored, topic %s does not match", cfg.id, topic.c_str(), cfg.url.c_str());
                return true; // continue forEachCfg
            }

            if (this->cfg->debug) {
                Log.debug(DebugPrint::Function::Powermeter, "pm: cfg %u: topic %s accepted, try to decode payload: %s", cfg.id, topic.c_str(), payload.c_str());
            }

            if(payload.empty()) {
                Log.error(DebugPrint::Function::Powermeter, "cfg %u: topic %s ignored, payload is empty", cfg.id, topic.c_str());
                return true; // continue forEachCfg
            }

            if ((payload.front() == '{' && payload.back() == '}') || (payload.front() == '[' && payload.back() == ']')) {

                size_t capacity = payload.length() * 2;
                size_t freeHeapBlock = ESP.getMaxAllocHeap();

                if (capacity > freeHeapBlock) {
                    Log.error(DebugPrint::Function::Powermeter, "loop: cfg: %d - Request memory: required: %d, max allocatable block: %d", cfg.id, capacity, freeHeapBlock);
                    cfg.state = PowermeterCfg::state_t::FAILED;
                    cfg.wait = 2;
                    cfg.errorState++;
                    return true; // continue forEachCfg
                }

                DynamicJsonDocument doc(capacity);
                DeserializationError error = deserializeJson(doc, payload);

                if (error || doc.overflowed()) {
                    Log.error(DebugPrint::Function::Powermeter,
                        "loop: cfg: %d error: request deserializeJson: %s overflow=%u docCap=%u docMem=%u",
                        cfg.id,
                        error.c_str(),
                        doc.overflowed(),
                        doc.capacity(),
                        doc.memoryUsage()
                    );
//                    cfg.state = PowermeterCfg::state_t::FAILED;
//                    cfg.wait = 1;
//                    cfg.errorState++;
                    return true; // continue forEachCfg
                }

                cfg.powerSum = evaluateJsonExpression(doc, cfg.jsonPathPowerSum);
                cfg.powerL1 = evaluateJsonExpression(doc, cfg.jsonPathPowerL1);
                cfg.powerL2 = evaluateJsonExpression(doc, cfg.jsonPathPowerL2);
                cfg.powerL3 = evaluateJsonExpression(doc, cfg.jsonPathPowerL3);
                cfg.consum = evaluateJsonExpression(doc, cfg.jsonPathConsum);
                cfg.deliver = evaluateJsonExpression(doc, cfg.jsonPathDeliver);

                doc.clear();

                Data.set(SubscriptionTopic::makePowermeter(cfg.id, Powermeter_DataField::PowerSum), cfg.powerSum, DataRegistry::DefaultTtlPowermeter);
                Data.set(SubscriptionTopic::makePowermeter(cfg.id, Powermeter_DataField::PowerL1), cfg.powerL1, DataRegistry::DefaultTtlPowermeter);
                Data.set(SubscriptionTopic::makePowermeter(cfg.id, Powermeter_DataField::PowerL2), cfg.powerL2, DataRegistry::DefaultTtlPowermeter);
                Data.set(SubscriptionTopic::makePowermeter(cfg.id, Powermeter_DataField::PowerL3), cfg.powerL3, DataRegistry::DefaultTtlPowermeter);
                Data.set(SubscriptionTopic::makePowermeter(cfg.id, Powermeter_DataField::EnergyImport), cfg.consum, DataManagement::DataPoint::Infinity);
                Data.set(SubscriptionTopic::makePowermeter(cfg.id, Powermeter_DataField::EnergyExport), cfg.deliver, DataManagement::DataPoint::Infinity);

                this->newData = true;

                Log.debug(DebugPrint::Function::Powermeter, "pm: cfg %u: topic %s accepted, payload: %s accepted, P=%.1fW, P1=%.1fW, P2=%.1fW, P3=%.1f, Wc=%.3fkWh, Wd=%.3fkWh", cfg.id, topic.c_str(), payload.c_str(), cfg.powerSum, cfg.powerL1, cfg.powerL2, cfg.powerL3, cfg.consum, cfg.deliver);

                #if defined(ENABLE_MQTT)
                    this->sendData(&cfg);
                #endif /*ENABLE_MQTT*/
            } else {
                if (topic == cfg.jsonPathPowerSum)
                    handlePowerPayload(topic, payload, cfg, Phase::Sum);
                if (topic == cfg.jsonPathPowerL1)
                    handlePowerPayload(topic, payload, cfg, Phase::L1);
                if (topic == cfg.jsonPathPowerL2)
                    handlePowerPayload(topic, payload, cfg, Phase::L2);
                if (topic == cfg.jsonPathPowerL3)
                    handlePowerPayload(topic, payload, cfg, Phase::L3);

                handleEnergyTopic(topic, payload, cfg.jsonPathConsum, this->sumConsum, cfg.consum, "Wc", cfg);
                handleEnergyTopic(topic, payload, cfg.jsonPathDeliver, this->sumDeliver, cfg.deliver, "Wd", cfg);
           }

            topicHasTargetReached = true;

        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_MQTT*/
        return true;
    });

    return topicHasTargetReached;
}
#endif /*ENABLE_MQTT*/



#if defined(ENABLE_PLUGIN_POWERMETER_TYPE_MQTT) && defined(ENABLE_MQTT)
void Powermeter::handlePowerPayload(const std::string& topic, const std::string& payload, PowermeterCfg& cfg, Phase phase) {
    float value = std::stof(payload);
    std::string mqttKey;
    Powermeter_DataField target = Powermeter_DataField::PowerSum;

    switch (phase) {
        case Phase::Sum:
            cfg.powerSum = value;
            target = Powermeter_DataField::PowerSum;
            mqttKey = "P";
            break;
        case Phase::L1:
            cfg.powerL1 = value;
            target = Powermeter_DataField::PowerL1;
            mqttKey = "P1";
            break;
        case Phase::L2:
            cfg.powerL2 = value;
            target = Powermeter_DataField::PowerL2;
            mqttKey = "P2";
            break;
        case Phase::L3:
            cfg.powerL3 = value;
            target = Powermeter_DataField::PowerL3;
            mqttKey = "P3";
            break;
    }

    Data.set(SubscriptionTopic::makePowermeter(cfg.id, target), value, DataRegistry::DefaultTtlPowermeter);

    if (phase != Phase::Sum && !cfg.jsonPathPowerSum.empty()) {
        cfg.powerSum = cfg.powerL1 + cfg.powerL2 + cfg.powerL3;
        Data.set(SubscriptionTopic::makePowermeter(cfg.id, Powermeter_DataField::PowerSum), cfg.powerSum, DataRegistry::DefaultTtlPowermeter);
    }

    this->newData = true;

    if (this->cfg->debug)
        Log.info(DebugPrint::Function::Powermeter, "cfg %u: topic %s accepted, payload: %s accepted, %s=%.1fW", cfg.id, topic.c_str(), payload.c_str(), mqttKey.c_str(), value);

    handleMqttSendData(cfg, mqttKey, value, 1);
}
#endif /*ENABLE_PLUGIN_POWERMETER_TYPE_MQTT*/



#if defined(ENABLE_PLUGIN_POWERMETER_TYPE_MQTT) && defined(ENABLE_MQTT)
void Powermeter::handleEnergyTopic(const std::string& topic, const std::string& payload, const std::string& jsonPath, std::map<std::string, float>& sumMap, float& value, const std::string& mqttKey, PowermeterCfg& cfg) {
    if (!mqttHelper::matchTopic(jsonPath, topic))
        return;

    std::string key = mqttHelper::extractPlusPart(jsonPath, topic);
    sumMap[key] = std::stof(payload);

    value = 0;
    for (const auto& pair : sumMap) {
        value += (pair.second / 1000.0f);
    }

    this->newData = true;

    if (this->cfg->debug)
        Log.info(DebugPrint::Function::Powermeter, "cfg %u: topic %s accepted, payload: %s accepted, %s=%.3fkWh", cfg.id, topic.c_str(), payload.c_str(), mqttKey.c_str(), value);

    handleMqttSendData(cfg, mqttKey, value, 3);
}
#endif /*ENABLE_PLUGIN_POWERMETER_TYPE_MQTT*/



#if defined(ENABLE_PLUGIN_POWERMETER_TYPE_MQTT) && defined(ENABLE_MQTT)
void Powermeter::handleMqttSendData(PowermeterCfg& cfg, const std::string& mqttKey, float value, uint8_t precision) {
    if (this->cfg->mqttSendData) {
//        std::string txTopic;
//        std::string txPayload;

        if (this->mqttSendDataAsJSON) {
            txTopic = "pm/" + std::to_string(cfg.id) + "/state";
            DynamicJsonHandler json;
            json.addProperty(mqttKey, ah::to_string_prec(value, precision));
            txPayload = json.toString().c_str();
        } else {
            txTopic = "pm/" + std::to_string(cfg.id) + "/" + mqttKey;
            txPayload = ah::to_string_prec(value, precision);
        }

        this->mqtt->publish(txTopic.c_str(), txPayload.c_str(), false);

        if (this->cfg->debug) {
            Log.info(DebugPrint::Function::Powermeter, "cfg %u: state%s sent.", cfg.id, this->mqttSendDataAsJSON ? " (json)" : "");
        }
    }
}
#endif /*ENABLE_PLUGIN_POWERMETER_TYPE_MQTT*/



#if defined(ENABLE_MQTT)
void Powermeter::sendData(PowermeterCfg* cfg) {
    if (this->cfg->mqttSendData) {
        if (this->mqttSendDataAsJSON) {
            txTopic = "pm/" + std::to_string(cfg->id) + "/state";
            DynamicJsonHandler json;
            json.addProperty("P", ah::to_string_prec(cfg->powerSum, 1));
            json.addProperty("P1", ah::to_string_prec(cfg->powerL1, 1));
            json.addProperty("P2", ah::to_string_prec(cfg->powerL2, 1));
            json.addProperty("P3", ah::to_string_prec(cfg->powerL3, 1));
            json.addProperty("Wc", ah::to_string_prec(cfg->consum, 3));
            json.addProperty("Wd", ah::to_string_prec(cfg->deliver, 3));
            txPayload = json.toString().c_str();
            this->mqtt->publish(txTopic.c_str(), txPayload.c_str(), false);

            Log.debug(DebugPrint::Function::Powermeter, "pm: cfg %u: state (json) sent.", cfg->id);
        } else {
            txTopic = "pm/" + std::to_string(cfg->id) + "/P";
            snprintf(this->val.data(), this->val.size(), "%.1f", cfg->powerSum);
            this->mqtt->publish(txTopic.c_str(), this->val.data(), false);

            txTopic = "pm/" + std::to_string(cfg->id) + "/P1";
            snprintf(this->val.data(), this->val.size(), "%.1f", cfg->powerL1);
            this->mqtt->publish(txTopic.c_str(), this->val.data(), false);

            txTopic = "pm/" + std::to_string(cfg->id) + "/P2";
            snprintf(this->val.data(), this->val.size(), "%.1f", cfg->powerL2);
            this->mqtt->publish(txTopic.c_str(), this->val.data(), false);

            txTopic = "pm/" + std::to_string(cfg->id) + "/P3";
            snprintf(this->val.data(), this->val.size(), "%.1f", cfg->powerL3);
            this->mqtt->publish(txTopic.c_str(), this->val.data(), false);

            txTopic = "pm/" + std::to_string(cfg->id) + "/Wc";
            snprintf(this->val.data(), this->val.size(), "%.3f", cfg->consum);
            this->mqtt->publish(txTopic.c_str(), this->val.data(), false);

            txTopic = "pm/" + std::to_string(cfg->id) + "/Wd";
            snprintf(this->val.data(), this->val.size(), "%.3f", cfg->deliver);
            this->mqtt->publish(txTopic.c_str(), this->val.data(), false);

            Log.debug(DebugPrint::Function::Powermeter, "pm: cfg %u: state sent.", cfg->id);
        }
    }
}
#endif /*ENABLE_MQTT*/



#endif /*ENABLE_PLUGIN_POWERMETER*/
