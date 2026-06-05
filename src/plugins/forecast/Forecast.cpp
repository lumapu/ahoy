//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_FORECAST)



#include "Forecast.hpp"



Forecast::Forecast(IApp *app, HmSystem *sys, HttpClientQueue* httpQueue, NewDataCb newDataCb)
    : Component(Type::Forecast)
    , app {app}
    , sys {sys}

    , cfg {nullptr}

    #if defined(ENABLE_MQTT)
       , mqttTopic {}
    //    , mqttSendData {false}
    //    , mqttSendDataAsJSON {false}
       , mqtt {nullptr}
    #endif /*ENABLE_MQTT*/

    , isInitialized {false}

    , lastRun {0}

    , httpQueue {httpQueue}

    // , newData {false}
    // , newDataCb {newDataCb}

//    , val {}
//    , txTopic {}
//    , txPayload {}
{}



#if defined(ENABLE_MQTT)
    void Forecast::setup(SettingForecast *cfg, const std::string mqttBaseTopic, bool mqttSendDataAsJSON, PubMqtt *mqtt) {
        this->cfg = cfg;

        this->mqttTopic = mqttBaseTopic;
    //    this->mqttSendDataAsJSON = mqttSendDataAsJSON;
        this->mqtt = mqtt;

    //    if(this->mqtt->isConnected())
    //        this->onMqttConnect();

        forEachCfg([this](Forecast_Cfg& fcCfg) {
            if (!fcCfg.enabled)
                return true; // continue forEachCfg

// mqtt subscribe

            return true; // continue forEachCfg
        });

        this->isInitialized = true;
    }
#else
    void Forecast::setup(SettingForecast *cfg) {
        this->cfg = cfg;

        forEachCfg([this](Forecast_Cfg& fcCfg) {
            if (!fcCfg.enabled)
                return true; // continue forEachCfg


            return true; // continue forEachCfg
        });

        this->isInitialized = true;
    }
#endif /*ENABLE_MQTT*/



void Forecast::loop() {
    if ((!this->isInitialized) || (!this->cfg->enabled)) {
        return; // skip when not initialized and not enabled
    }

    this->cleanDeferredCfgDeletes();

    uint32_t Tsp = millis();
    if (Tsp - this->lastRun <= 60000) {
        return; // skip when it is to fast
    }
    this->lastRun = Tsp;

    Log.verbose(DebugPrint::Function::Forecast, "loop().");

    this->forEachCfg([this, Tsp](Forecast_Cfg& cfg) {
        if ((Tsp - cfg.lastRun) <= (cfg.wait * 1000)) {
            return true; // continue forEachCfg, skip cfg
        }
        cfg.lastRun = Tsp;

        Log.verbose(DebugPrint::Function::Forecast, "loop(): cfg: %d", cfg.id);

        uint8_t cfgId = cfg.id;
        uint8_t cfgGeneration = cfg.generation;

//        switch (this->state) {
//            case NONE:
//                break;
//            case INIT:
//                break;
//            case RUN:
                switch (cfg.service) {

                    #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_MQTT)
                        case Forecast_Service::MQTT:
                            this->loop_Type_Mqtt(cfg, cfgId, cfgGeneration);
                            break;
                    #endif /* defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_MQTT) */

                    #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_FORECASTSOLAR)
                        case Forecast_Service::ForecastSolar:
                            this->loop_Type_ForecastSolar(cfg, cfgId, cfgGeneration);
                            break;
                    #endif /* defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_FORECASTSOLAR) */

                    #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_SOLCAST)
                        case Forecast_Service::Solcast:
                            this->loop_Type_Solcast(cfg, cfgId, cfgGeneration);
                            break;
                    #endif /* defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_SOLCAST) */

                    #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_METEOMATICS)
                        case Forecast_Service::Meteomatics:
                            this->loop_Type_Meteomatics(cfg, cfgId, cfgGeneration);
                            break;
                    #endif /* defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_METEOMATICS) */

                    default:
                        Log.error(DebugPrint::Function::Forecast, "loop: cfg: %d state: %d error: service not available/configured.", cfg.id, cfg.state);
//                        cfg.state = Forecast_Cfg::ForecastState::ERROR;
                        cfg.wait = Forecast_Cfg::refreshInit + 60;
                        break;
                } // end switch (cfg.type)

//            default:
//                break;
//        } // end switch (this->state)

        // if (cfg.wait < Forecast_Cfg::refreshMin) {
        //     cfg.wait = Forecast_Cfg::refreshMin;
        // }

        // if (cfg.wait > Forecast_Cfg::refreshMax) {
        //     cfg.wait = Forecast_Cfg::refreshMax;
        // }

        return true;
    });

    if(this->newData && this->newDataCb) {
        this->newData = false;
        (this->newDataCb)();
    }
}



#if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_MQTT)
    void Forecast::loop_Type_Mqtt(Forecast_Cfg& cfg, uint8_t cfgId, uint8_t cfgGeneration) {
        // Implementation for MQTT type
    }
#endif /* defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_MQTT) */



#if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_FORECASTSOLAR)
    void Forecast::loop_Type_ForecastSolar(Forecast_Cfg& cfg, uint8_t cfgId, uint8_t cfgGeneration) {
        Log.debug(DebugPrint::Function::Forecast, "loop(): cfg: %d state: %d", cfg.id, cfg.state);

        switch (cfg.state) {

            case Forecast_Cfg::ForecastState::ERROR:
    // #warning("TODO: Errorhandling implementieren")
    // // Statusseite Forecast blinkt mit gelbem Ausrufezeichen
    // // Status über MQTT melden
    // //            if (cfg.errorState < 3) {
    // //            } else {}
                Log.debug(DebugPrint::Function::Forecast, "loop(): cfg: %d state: %d -> %d", cfg.id, cfg.state, Forecast_Cfg::ForecastState::ENABLED);
                cfg.state = Forecast_Cfg::ForecastState::ENABLED;
                cfg.wait = Forecast_Cfg::refreshInit;
                break;

            case Forecast_Cfg::ForecastState::FAILED:
                if (cfg.errorState < 255) {
                    cfg.errorState++;
                }
                Log.debug(DebugPrint::Function::Forecast, "loop(): cfg: %d - Request failed, retrying ... - state: %d -> %d", cfg.id, cfg.state, Forecast_Cfg::ForecastState::ERROR);
                cfg.state = Forecast_Cfg::ForecastState::ERROR;
                cfg.wait = Forecast_Cfg::refreshDisabled;
                break;

            case Forecast_Cfg::ForecastState::OK:
                if (cfg.errorState > 0) {
                    cfg.errorState--;
                }

                // Log.info(DebugPrint::Function::Forecast, "loop: cfg: %d power: P: %f W, P1: %f W, P2: %f W, P3: %f W", cfg.id, cfg.powerSum, cfg.powerL1, cfg.powerL2, cfg.powerL3);

                Log.debug(DebugPrint::Function::Forecast, "loop(): cfg: %d - Request successful - state: %d -> %d", cfg.id, cfg.state, Forecast_Cfg::ForecastState::SLEEP);
                cfg.state = Forecast_Cfg::ForecastState::SLEEP;
                cfg.wait = Forecast_Cfg::refreshDisabled;
                break;

            case Forecast_Cfg::ForecastState::WAIT:
                Log.error(DebugPrint::Function::Forecast, "loop(): cfg: %d - Request timeout", cfg.id);
    //           httpQueue->del(cfg.url);

                Log.debug(DebugPrint::Function::Forecast, "loop(): cfg: %d state: %d -> %d", cfg.id, cfg.state, Forecast_Cfg::ForecastState::FAILED);
                cfg.state = Forecast_Cfg::ForecastState::FAILED;
                cfg.wait = Forecast_Cfg::refreshDisabled;
                break;

            case Forecast_Cfg::ForecastState::REQUEST:
                httpQueue->add(cfg.url, "", HttpClientQueue::AcceptType::Json, [this, cfgId, cfgGeneration](int returnCode, uint32_t queueId, std::string payload) {
                    Forecast_Cfg* cfg = findCfgById(cfgId);

                    Log.debug(DebugPrint::Function::Forecast, "loop(): cfg: %d - Request received response", cfg->id);

                    if (!cfg || (cfg->generation != cfgGeneration)) {
                        Log.error(DebugPrint::Function::Forecast, "cfg %d - Request cfg not found", cfg->id);
                        cfg->state = Forecast_Cfg::ForecastState::FAILED;
                        cfg->wait = Forecast_Cfg::refreshDisabled;
                        return;
                    }

                    if (returnCode == 422) {
                        Log.error(DebugPrint::Function::Forecast, "loop(): cfg: %d - %d Request payload: %s", cfg->id, returnCode, payload.c_str());
                        cfg->state = Forecast_Cfg::ForecastState::SLEEP;
//                        cfg->wait = Forecast_Cfg::refreshDisabled;
// TODO: Fehlerhandling ungültige Daten
                        cfg->wait = cfg->refresh * 4;
                        return;
                    }

                    if (returnCode == 429) {
                        Log.error(DebugPrint::Function::Forecast, "loop(): cfg: %d - %d Request payload: %s", cfg->id, returnCode, payload.c_str());
                        cfg->state = Forecast_Cfg::ForecastState::SLEEP;
//                        cfg->wait = Forecast_Cfg::refreshDisabled;
// TODO: Fehlerhandling Unzureichendes Kontingent
                        cfg->wait = cfg->refresh * 4;
                        return;
                    }

                    if (returnCode != this->HttpCodeOk) {
                        Log.error(DebugPrint::Function::Forecast, "loop(): cfg: %d - %d Request %d received error - payload: %s", cfg->id, queueId, returnCode, payload.c_str());
                        cfg->state = Forecast_Cfg::ForecastState::FAILED;
                        cfg->wait = Forecast_Cfg::refreshDisabled;
                        return;
                    }

                    if (payload.length() == 0) {
                        Log.error(DebugPrint::Function::Forecast, "loop(): cfg: %d - Request received empty payload", cfg->id);
                        cfg->state = Forecast_Cfg::ForecastState::FAILED;
                        cfg->wait = Forecast_Cfg::refreshDisabled;
                        return;
                    }

// Log.info(DebugPrint::Function::Forecast, "loop(): cfg: %d - Request payload: %s", cfg->id, payload.c_str());

                    size_t capacity = payload.length() * 2;
                    size_t freeHeapBlock = ESP.getMaxAllocHeap();
                    if (capacity > freeHeapBlock) {
                        Log.error(DebugPrint::Function::Forecast, "loop(): cfg: %d - Request memory: required: %d, max allocatable block: %d", cfg->id, capacity, freeHeapBlock);
                        cfg->state = Forecast_Cfg::ForecastState::FAILED;
                        cfg->wait = Forecast_Cfg::refreshDisabled;
                        return;
                    }

                    // strip payload to JSON (Tasmota sends in cmnd format which has the number of bytes in front of JSON)
                    size_t start = payload.find('{');
                    size_t end   = payload.rfind('}');
                    if (start != std::string::npos && end != std::string::npos && end > start) {
                        payload = payload.substr(start, end - start + 1);
                    }

                    std::unique_ptr<DynamicJsonDocument> doc = std::make_unique<DynamicJsonDocument>(capacity);
                    DeserializationError error = deserializeJson(*doc, payload);
                    if (error) {
                        Log.error(DebugPrint::Function::Forecast, "loop(): cfg: %d error: request deserializeJson: %s", cfg->id, error.c_str());
                        cfg->state = Forecast_Cfg::ForecastState::FAILED;
                        cfg->wait = Forecast_Cfg::refreshDisabled;
                        return;
                    }

                    JsonObject result = (*doc)["result"];
                    if (!result.isNull()) {
                        String currentDocDate = "";
                        float lastValue = 0;
                        int targetHour = 0;

                        for (JsonPair kv : result) {
                            String timestamp = kv.key().c_str();
                            float value = kv.value().as<float>();

                            Log.debug(DebugPrint::Function::Forecast, "cfg: %d - Zeit: %s, Wert: %.2f Wh", cfg->id, timestamp.c_str(), value);

                            String jsonDate = timestamp.substring(0, 10);
                            int jsonHour = timestamp.substring(11, 13).toInt();

                            if (jsonDate != currentDocDate) {
                                if (currentDocDate == "") {
                                    // set all hours to '0' before the first JSON (-hour)
                                    for (; targetHour < jsonHour; targetHour++) {
                                        Data.setForecastData(targetHour, static_cast<uint8_t>(ForecastField::Hourly), 0, 1);
                                    }
                                } else
                                    break;

                                currentDocDate = jsonDate;
                            }

                            Data.setForecastData(jsonHour, static_cast<uint8_t>(ForecastField::Hourly), (value - lastValue), 1); // store diff
                            lastValue = value;
                            targetHour = jsonHour + 1;
                        }

                        // fill rest of the day with '0'
                        for (; targetHour <= 23; targetHour++) {
                            Data.setForecastData(targetHour, static_cast<uint8_t>(ForecastField::Hourly), 0, 1);
                        }
                    } else {
                        Log.error(DebugPrint::Function::Forecast, "cfg: %d - 'result' nicht gefunden in Payload", cfg->id);
                    }
    //                 cfg->powerSum = evaluateJsonExpression(*doc, cfg->jsonPathPowerSum);
    //                 cfg->powerL1 = evaluateJsonExpression(*doc, cfg->jsonPathPowerL1);
    //                 cfg->powerL2 = evaluateJsonExpression(*doc, cfg->jsonPathPowerL2);
    //                 cfg->powerL3 = evaluateJsonExpression(*doc, cfg->jsonPathPowerL3);
    //                 cfg->consum = evaluateJsonExpression(*doc, cfg->jsonPathConsum);
    //                 cfg->deliver = evaluateJsonExpression(*doc, cfg->jsonPathDeliver);

    //                 cfg->setPower(cfg->powerSum, PowermeterCfg::TargetType::Sum);
    //                 cfg->setPower(cfg->powerL1, PowermeterCfg::TargetType::L1);
    //                 cfg->setPower(cfg->powerL2, PowermeterCfg::TargetType::L2);
    //                 cfg->setPower(cfg->powerL3, PowermeterCfg::TargetType::L3);

                    this->newData = true;

    //                 #if defined(ENABLE_MQTT)
    //                     this->sendData(cfg);
    //                 #endif /*ENABLE_MQTT*/

                    cfg->state = Forecast_Cfg::ForecastState::OK;
                    cfg->wait = Forecast_Cfg::refreshDisabled;
                });
                Log.debug(DebugPrint::Function::Forecast, "fc: loop: cfg: %d state: %d -> %d", cfg.id, cfg.state, Forecast_Cfg::ForecastState::WAIT);
                cfg.state = Forecast_Cfg::ForecastState::WAIT;
                cfg.wait = Forecast_Cfg::waitTimeout;
                break;

            case Forecast_Cfg::ForecastState::ENABLED:
                cfg.url = "http://api.forecast.solar";
                cfg.url += "/estimate/watthours";
                cfg.url += "/" + std::to_string(cfg.lat) + "/" + std::to_string(cfg.lon);
                cfg.url += "/" + std::to_string(cfg.ele);
                cfg.url += "/" + std::to_string(cfg.azi);
                cfg.url += "/" + std::to_string(cfg.kwp);
                //cfg.url += "&api_key=" + cfg.apiKey;
//std::string url = "http://api.forecast.solar";
// "/estimate/point?lat=" + std::to_string(cfg.lat) + "&lon=" + std::to_string(cfg.lon) + "&kwp=" + std::to_string(cfg.kwp) + "&azi=" + std::to_string(cfg.azi) + "&ele=" + std::to_string(cfg.ele) + "&api_key=" + cfg.apiKey;
                Log.verbose(DebugPrint::Function::Forecast, "fc: loop: cfg: %d - URL: %s", cfg.id, cfg.url.c_str());
                Log.debug(DebugPrint::Function::Forecast, "fc: loop: cfg: %d state: %d -> %d", cfg.id, cfg.state, Forecast_Cfg::ForecastState::REQUEST);
                cfg.state = Forecast_Cfg::ForecastState::REQUEST;
                cfg.wait = Forecast_Cfg::refreshDisabled;
                break;

            case Forecast_Cfg::ForecastState::SLEEP:
                if (cfg.refresh == 0) {
                    Log.error(DebugPrint::Function::Forecast, "loop: cfg: %d refresh is 0", cfg.id);
                    cfg.state = Forecast_Cfg::ForecastState::ERROR;
                    cfg.wait = Forecast_Cfg::refreshInit;
                } else {
                    uint32_t espTime = Timer.getTimestamp();
                    uint32_t next = ((espTime / cfg.refresh) * cfg.refresh) + cfg.refresh;
                    Log.verbose(DebugPrint::Function::Forecast, "fc: loop: cfg: %d espTime: %d next: %d", cfg.id, espTime, next);
                    Log.debug(DebugPrint::Function::Forecast, "fc: loop: cfg: %d state: %d -> %d", cfg.id, cfg.state, Forecast_Cfg::ForecastState::ENABLED);
                    cfg.state = Forecast_Cfg::ForecastState::ENABLED;
                    cfg.wait = next - espTime;
                }
                break;

            case Forecast_Cfg::ForecastState::NONE:
            default:
                if (cfg.enabled == true) {
                    Log.debug(DebugPrint::Function::Forecast, "fc: loop: cfg: %d - start - state: %d -> %d", cfg.id, cfg.state, Forecast_Cfg::ForecastState::ENABLED);
                    cfg.state = Forecast_Cfg::ForecastState::ENABLED;
                    cfg.wait = Forecast_Cfg::refreshInit;
                } else {
                    Log.debug(DebugPrint::Function::Forecast, "fc: loop: cfg: %d disabled", cfg.id);
                    // cfg.state = Forecast_Cfg::ForecastState::NONE;
                    cfg.wait = Forecast_Cfg::refreshInit;
                }
                break;

        }
    }
#endif /* defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_FORECASTSOLAR) */



#if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_SOLCAST)
    void Forecast::loop_Type_Solcast(Forecast_Cfg& cfg, uint8_t cfgId, uint8_t cfgGeneration) {
        // Implementation for Solcast type
    }
#endif /* defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_SOLCAST) */



#if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_METEOMATICS)
    void Forecast::loop_Type_Meteomatics(Forecast_Cfg& cfg, uint8_t cfgId, uint8_t cfgGeneration) {
        // Implementation for Meteomatics type
    }
#endif /* defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_METEOMATICS) */



void Forecast::onNetworkConnectionChanged(bool connected) {
    this->networkConnected = connected;
}



#if defined(ENABLE_MQTT)
bool Forecast::onMqttMessage(const std::string& topic, const std::string& payload) {
    if (!this->isInitialized)
        return false;

    bool topicHasTargetReached = false;

    // baseTopic:
    std::string baseTopic = std::string(this->mqttTopic) + "/fc/ctrl";

    if (topic.compare(0, baseTopic.length(), baseTopic) == 0) {

        // tmpTopic ist der Rest nach baseTopic
        std::string tmpTopic = topic.substr(baseTopic.length());

        auto msgTopicParts = splitTopic(tmpTopic, '/');

        if (msgTopicParts.size() == 1) {
            // /enabled
            if (msgTopicParts[0] == "enabled") {
                if (getBoolProperty(payload, &this->cfg->enabled, sizeof(this->cfg->enabled))) {
                    Log.info(DebugPrint::Function::Forecast, "mqtt set enabled = %u", this->cfg->enabled);
                    return true;
                }
            }
        }

    }

    // Fremdtopic:
    String baseTopic2 = this->mqttTopic.c_str();
    if (strncmp(topic.c_str(), baseTopic2.c_str(), baseTopic2.length()) != 0) {
        this->forEachCfg([this, topic, payload, &topicHasTargetReached](Forecast_Cfg& cfg) {
            if (!cfg.enabled)
                return true; // continue forEachCfg

            if (cfg.service != Forecast_Service::MQTT)
                return true; // continue forEachCfg

            // topic
            if (mqttHelper::matchTopic(cfg.url, topic)) {
                size_t capacity = payload.length() * 2 + 1024;
                DynamicJsonDocument doc(capacity);
                DeserializationError err = deserializeJson(doc, payload);
                if (err) {
                    Log.error(DebugPrint::Function::Forecast, "payload deserializeJson failed: %s", err.c_str());
                } else {
                    doc.shrinkToFit();



// time_t parseTimestamp(const char* datetime, struct tm* outTm = nullptr) {
//     struct tm tm = {};

//     sscanf(datetime, "%d-%d-%d %d:%d:%d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour, &tm.tm_min, &tm.tm_sec);
//     tm.tm_year -= 1900;
//     tm.tm_mon  -= 1;

//     time_t ts = mktime(&tm);

//     if (outTm) {
//         *outTm = tm;
//     }

//     return ts;
// }



// for (uint8_t i = 0; i < 24; i++) {
//     struct tm tm;
//     time_t ts = parseTimestamp("2026-06-04 21:25:03", &tm);
//     Log.info(DebugPrint::Function::Forecast, "Index: %d", tm.tm_hour);
// }



                }
            //     float oldSoC = cfg.SoC;
            //     if (checkIntegerProperty(topic, cfg.topicSoC, payload, &cfg.SoC, &this->log)) {
            //         topicHasTargetReached = true;
            //         if (cfg.SoC != oldSoC) {
            //             Log.info(DebugPrint::Function::Battery, "mqtt SoC %.2f %", cfg.SoC);
            //         } else {
            //             Log.debug(DebugPrint::Function::Battery, "bat: onMqttMessage(): cfg: %d SoC no change %.2f %", cfg.id, cfg.SoC);
            //         }
            //     }
            }

            // switch(cfg.type) {
            //     case Battery_Type::MqttSoC:
            //         cfg.value = cfg.SoC;
            //         cfg.valueIsValid = true;
            //         break;
            //     case Battery_Type::MqttU:
            //         cfg.value = cfg.U;
            //         cfg.valueIsValid = true;
            //         break;
            //     default:
            //        break;
            // }

            return true; // continue forEachCfg
        });
    }

    return topicHasTargetReached;
}
#endif /*ENABLE_MQTT*/



#endif /*ENABLE_PLUGIN_FORECAST*/
