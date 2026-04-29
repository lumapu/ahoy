//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_FORECAST)



#include "Forecast.h"



Forecast::Forecast(IApp *app, HmSystem *sys, HttpClientQueue* httpQueue, NewDataCb newDataCb)
    : Component(Type::Forecast)
    , app {app}
    , sys {sys}

    , cfg {nullptr}

    #if defined(ENABLE_MQTT)
    //    , mqttTopic {}
    //    , mqttSendData {false}
    //    , mqttSendDataAsJSON {false}
       , mqtt {nullptr}
    #endif /*ENABLE_MQTT*/

    , isInitialized {false}

    , previousTsp {millis()}

    , httpQueue {httpQueue}

    , newData {false}
    , newDataCb {newDataCb}

//    , val {}
//    , txTopic {}
//    , txPayload {}
{}



#if defined(ENABLE_MQTT)
    void Forecast::setup(SettingForecast *cfg, const std::string mqttBaseTopic, bool mqttSendDataAsJSON, PubMqtt *mqtt) {
        this->cfg = cfg;
    //    this->mqttTopic = mqttBaseTopic;
    //    this->mqttSendDataAsJSON = mqttSendDataAsJSON;
        this->mqtt = mqtt;

    //    if(this->mqtt->isConnected())
    //        this->onMqttConnect();

        this->isInitialized = true;
    }
#else
    void Forecast::setup(SettingForecast *cfg) {
        this->cfg = cfg;

        this->isInitialized = true;
    }
#endif /*ENABLE_MQTT*/



void Forecast::loop() {
    if ((!this->isInitialized) || (!this->cfg->enabled)) {
        // skip when not initialized and not enabled
        return;
    }

    if ((millis() - this->previousTsp) <= 1000) {
        // skip when it is to fast
        return;
    }
    this->previousTsp = millis();

    Log.verbose(DebugPrint::Function::Forecast, "fc: loop");

    this->cleanDeferredCfgDeletes();

    this->forEachCfg([this](ForecastCfg& cfg) {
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
                switch (cfg.service) {

                    #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_MQTT)
                        case ForecastCfg::ForecastService::MQTT:
                            this->loop_Type_Mqtt(cfg, cfgId, cfgGeneration);
                            break;
                    #endif /* defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_MQTT) */

                    #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_FORECASTSOLAR)
                        case ForecastCfg::ForecastService::ForecastSolar:
                            this->loop_Type_ForecastSolar(cfg, cfgId, cfgGeneration);
                            break;
                    #endif /* defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_FORECASTSOLAR) */

                    #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_SOLCAST)
                        case ForecastCfg::ForecastService::Solcast:
                            this->loop_Type_Solcast(cfg, cfgId, cfgGeneration);
                            break;
                    #endif /* defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_SOLCAST) */

                    #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_METEOMATICS)
                        case ForecastCfg::ForecastService::Meteomatics:
                            this->loop_Type_Meteomatics(cfg, cfgId, cfgGeneration);
                            break;
                    #endif /* defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_METEOMATICS) */

                    default:
                        Log.error(DebugPrint::Function::Forecast, "loop: cfg: %d state: %d error: service not available/configured.", cfg.id, cfg.state);
//                        cfg.state = ForecastCfg::ForecastState::ERROR;
                        cfg.wait = ForecastCfg::refreshInit + 60;
                        break;
                } // end switch (cfg.type)

//            default:
//                break;
//        } // end switch (this->state)

        // if (cfg.wait < ForecastCfg::refreshMin) {
        //     cfg.wait = ForecastCfg::refreshMin;
        // }

        // if (cfg.wait > ForecastCfg::refreshMax) {
        //     cfg.wait = ForecastCfg::refreshMax;
        // }

        return true;
    });

    if(this->newData && this->newDataCb) {
        this->newData = false;
        (this->newDataCb)();
    }
}



#if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_MQTT)
    void Forecast::loop_Type_Mqtt(ForecastCfg& cfg, uint8_t cfgId, uint8_t cfgGeneration) {
        // Implementation for MQTT type
    }
#endif /* defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_MQTT) */



#if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_FORECASTSOLAR)
    void Forecast::loop_Type_ForecastSolar(ForecastCfg& cfg, uint8_t cfgId, uint8_t cfgGeneration) {
        Log.debug(DebugPrint::Function::Forecast, "fc: loop: cfg: %d state: %d", cfg.id, cfg.state);

        switch (cfg.state) {

            case ForecastCfg::ForecastState::ERROR:
    // #warning("TODO: Errorhandling implementieren")
    // // Statusseite Forecast blinkt mit gelbem Ausrufezeichen
    // // Status über MQTT melden
    // //            if (cfg.errorState < 3) {
    // //            } else {}
                Log.debug(DebugPrint::Function::Forecast, "fc: loop: cfg: %d state: %d -> %d", cfg.id, cfg.state, ForecastCfg::ForecastState::ENABLED);
                cfg.state = ForecastCfg::ForecastState::ENABLED;
                cfg.wait = ForecastCfg::refreshInit;
                break;

            case ForecastCfg::ForecastState::FAILED:
                if (cfg.errorState < 255) {
                    cfg.errorState++;
                }
                Log.debug(DebugPrint::Function::Forecast, "fc: loop: cfg: %d - Request failed, retrying ... - state: %d -> %d", cfg.id, cfg.state, ForecastCfg::ForecastState::ERROR);
                cfg.state = ForecastCfg::ForecastState::ERROR;
                cfg.wait = ForecastCfg::refreshDisabled;
                break;

            case ForecastCfg::ForecastState::OK:
                if (cfg.errorState > 0) {
                    cfg.errorState--;
                }

                // Log.info(DebugPrint::Function::Forecast, "loop: cfg: %d power: P: %f W, P1: %f W, P2: %f W, P3: %f W", cfg.id, cfg.powerSum, cfg.powerL1, cfg.powerL2, cfg.powerL3);

                Log.debug(DebugPrint::Function::Forecast, "fc: loop: cfg: %d - Request successful - state: %d -> %d", cfg.id, cfg.state, ForecastCfg::ForecastState::SLEEP);
                cfg.state = ForecastCfg::ForecastState::SLEEP;
                cfg.wait = ForecastCfg::refreshDisabled;
                break;

            case ForecastCfg::ForecastState::WAIT:
                Log.error(DebugPrint::Function::Forecast, "loop: cfg: %d - Request timeout", cfg.id);
    //           httpQueue->del(cfg.url);

                Log.debug(DebugPrint::Function::Forecast, "fc: loop: cfg: %d state: %d -> %d", cfg.id, cfg.state, ForecastCfg::ForecastState::FAILED);
                cfg.state = ForecastCfg::ForecastState::FAILED;
                cfg.wait = ForecastCfg::refreshDisabled;
                break;

            case ForecastCfg::ForecastState::REQUEST:
                httpQueue->add(cfg.url, "", [this, cfgId, cfgGeneration](int returnCode, std::string payload) {
                    ForecastCfg* cfg = findCfgById(cfgId);

                    Log.debug(DebugPrint::Function::Forecast, "fc: loop: cfg: %d - Request received response", cfg->id);

                    if (!cfg || (cfg->generation != cfgGeneration)) {
                        Log.error(DebugPrint::Function::Forecast, "cfg %d - Request cfg not found", cfg->id);
                        cfg->state = ForecastCfg::ForecastState::FAILED;
                        cfg->wait = ForecastCfg::refreshDisabled;
                        return;
                    }

                    if (returnCode == 422) {
                        Log.error(DebugPrint::Function::Forecast, "loop: cfg: %d - %d Request payload: %s", cfg->id, returnCode, payload.c_str());
                        cfg->state = ForecastCfg::ForecastState::SLEEP;
//                        cfg->wait = ForecastCfg::refreshDisabled;
// TODO: Fehlerhandling ungültige Daten
                        cfg->wait = cfg->refresh * 4;
                        return;
                    }

                    if (returnCode == 429) {
                        Log.error(DebugPrint::Function::Forecast, "loop: cfg: %d - %d Request payload: %s", cfg->id, returnCode, payload.c_str());
                        cfg->state = ForecastCfg::ForecastState::SLEEP;
//                        cfg->wait = ForecastCfg::refreshDisabled;
// TODO: Fehlerhandling Unzureichendes Kontingent
                        cfg->wait = cfg->refresh * 4;
                        return;
                    }

                    if (returnCode != this->HttpCodeOk) {
                        Log.error(DebugPrint::Function::Forecast, "loop: cfg: %d - %d Request received error - payload: %s", cfg->id, returnCode, payload.c_str());
                        cfg->state = ForecastCfg::ForecastState::FAILED;
                        cfg->wait = ForecastCfg::refreshDisabled;
                        return;
                    }

                    if (payload.length() == 0) {
                        Log.error(DebugPrint::Function::Forecast, "loop: cfg: %d - Request received empty payload", cfg->id);
                        cfg->state = ForecastCfg::ForecastState::FAILED;
                        cfg->wait = ForecastCfg::refreshDisabled;
                        return;
                    }

Log.info(DebugPrint::Function::Forecast, "loop: cfg: %d - Request payload: %s", cfg->id, payload.c_str());

                    size_t capacity = payload.length() * 2;
                    size_t freeHeapBlock = ESP.getMaxAllocHeap();

                    if (capacity > freeHeapBlock) {
                        Log.error(DebugPrint::Function::Forecast, "loop: cfg: %d - Request memory: required: %d, max allocatable block: %d", cfg->id, capacity, freeHeapBlock);
                        cfg->state = ForecastCfg::ForecastState::FAILED;
                        cfg->wait = ForecastCfg::refreshDisabled;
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
                        Log.error(DebugPrint::Function::Forecast, "loop: cfg: %d error: request deserializeJson: %s", cfg->id, error.c_str());
                        cfg->state = ForecastCfg::ForecastState::FAILED;
                        cfg->wait = ForecastCfg::refreshDisabled;
                        return;
                    }

                    JsonObject result = (*doc)["result"];
                    if (!result.isNull()) {
//cfg->forecastData.clear();  // Vorherige Daten löschen
                        for (JsonPair kv : result) {
                            std::string timeKey = kv.key().c_str();
                            float wattHours = kv.value().as<float>();
//cfg->forecastData[timeKey] = wattHours;  // Speichere in Map
                            Log.debug(DebugPrint::Function::Forecast, "fc: cfg: %d - Zeit: %s, Wert: %.2f Wh", cfg->id, timeKey.c_str(), wattHours);
                        }
//                        Log.info(DebugPrint::Function::Forecast, "cfg: %d - %d Forecast-Datensätze verarbeitet", cfg->id, cfg->forecastData.size());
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

                    cfg->state = ForecastCfg::ForecastState::OK;
                    cfg->wait = ForecastCfg::refreshDisabled;
                });
                Log.debug(DebugPrint::Function::Forecast, "fc: loop: cfg: %d state: %d -> %d", cfg.id, cfg.state, ForecastCfg::ForecastState::WAIT);
                cfg.state = ForecastCfg::ForecastState::WAIT;
                cfg.wait = ForecastCfg::waitTimeout;
                break;

            case ForecastCfg::ForecastState::ENABLED:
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
                Log.debug(DebugPrint::Function::Forecast, "fc: loop: cfg: %d state: %d -> %d", cfg.id, cfg.state, ForecastCfg::ForecastState::REQUEST);
                cfg.state = ForecastCfg::ForecastState::REQUEST;
                cfg.wait = ForecastCfg::refreshDisabled;
                break;

            case ForecastCfg::ForecastState::SLEEP:
                if (cfg.refresh == 0) {
                    Log.error(DebugPrint::Function::Forecast, "loop: cfg: %d refresh is 0", cfg.id);
                    cfg.state = ForecastCfg::ForecastState::ERROR;
                    cfg.wait = ForecastCfg::refreshInit;
                } else {
                    uint32_t espTime = Timer.getTimestamp();
                    uint32_t next = ((espTime / cfg.refresh) * cfg.refresh) + cfg.refresh;
                    Log.verbose(DebugPrint::Function::Forecast, "fc: loop: cfg: %d espTime: %d next: %d", cfg.id, espTime, next);
                    Log.debug(DebugPrint::Function::Forecast, "fc: loop: cfg: %d state: %d -> %d", cfg.id, cfg.state, ForecastCfg::ForecastState::ENABLED);
                    cfg.state = ForecastCfg::ForecastState::ENABLED;
                    cfg.wait = next - espTime;
                }
                break;

            case ForecastCfg::ForecastState::NONE:
            default:
                if (cfg.enabled == true) {
                    Log.debug(DebugPrint::Function::Forecast, "fc: loop: cfg: %d - start - state: %d -> %d", cfg.id, cfg.state, ForecastCfg::ForecastState::ENABLED);
                    cfg.state = ForecastCfg::ForecastState::ENABLED;
                    cfg.wait = ForecastCfg::refreshInit;
                } else {
                    Log.debug(DebugPrint::Function::Forecast, "fc: loop: cfg: %d disabled", cfg.id);
                    // cfg.state = ForecastCfg::ForecastState::NONE;
                    cfg.wait = ForecastCfg::refreshInit;
                }
                break;

        }
    }
#endif /* defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_FORECASTSOLAR) */



#if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_SOLCAST)
    void Forecast::loop_Type_Solcast(ForecastCfg& cfg, uint8_t cfgId, uint8_t cfgGeneration) {
        // Implementation for Solcast type
    }
#endif /* defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_SOLCAST) */



#if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_METEOMATICS)
    void Forecast::loop_Type_Meteomatics(ForecastCfg& cfg, uint8_t cfgId, uint8_t cfgGeneration) {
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

    // TODO:

    return topicHasTargetReached;
}
#endif /*ENABLE_MQTT*/



#endif /* #if defined(ENABLE_PLUGIN_FORECAST) */