//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_FORECAST)

    #include "plugins/forecast/Forecast.hpp"
    #include <cstring>

Forecast::Forecast(IApp* app, HmSystem* sys, std::shared_ptr<HttpClientQueue> httpQueue, NewDataCb newDataCb)
    : Component(Type::Forecast)
    , app {app}
    , sys {sys}

    , cfg {nullptr}

    #if defined(ENABLE_MQTT)
    , mqttTopic {} //    , mqttSendData {false}
                   //    , mqttSendDataAsJSON {false}
    , mqtt {nullptr}
    #endif /*ENABLE_MQTT*/

    , isInitialized {false}

    , lastRun {0}

    , httpQueue {httpQueue}

    , newData {false}
    , newDataCb {newDataCb}

//    , val {}
//    , txTopic {}
//    , txPayload {}
{
}

    #if defined(ENABLE_MQTT)
void Forecast::setup(SettingForecast* cfg, const std::string mqttBaseTopic, bool mqttSendDataAsJSON, PubMqtt* mqtt) {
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
void Forecast::setup(SettingForecast* cfg) {
    this->cfg = cfg;

    forEachCfg([this](Forecast_Cfg& fcCfg) {
        if (!fcCfg.enabled)
            return true; // continue forEachCfg

        return true; // continue forEachCfg
    });

    this->isInitialized = true;
}
    #endif /*ENABLE_MQTT*/

uint32_t Forecast::loop() {
    if ((!this->isInitialized) || (!this->cfg->enabled)) {
        return 0; // skip when not initialized and not enabled
    }

    this->cleanDeferredCfgDeletes();

    uint32_t Tsp = millis();
    if (Tsp - this->lastRun <= 20000) {
        return 0; // skip when it is to fast
    }
    this->lastRun = Tsp;

    Log.verbose(DebugPrint::Function::Forecast, "loop().");

    this->forEachCfg([this, Tsp](Forecast_Cfg& cfg) {
        if ((Tsp - cfg.lastRun) <= (cfg.wait * 1000)) {
            return true; // continue forEachCfg, skip cfg
        }
        cfg.lastRun = Tsp;

        Log.verbose(DebugPrint::Function::Forecast, "loop(): cfg: %d", cfg.id);

        uint8_t cfgId         = cfg.id;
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
                Log.error(DebugPrint::Function::Forecast,
                          "loop: cfg: %d state: %d error: service not available/configured.", cfg.id, cfg.state);
                //                        cfg.state = Forecast_Cfg::ForecastState::ERROR;
                cfg.wait = 2; // Forecast_Cfg::refreshInit + 60;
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

    if (this->newData && this->newDataCb) {
        this->newData = false;
        (this->newDataCb)();
    }

    return 0;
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
            Log.debug(DebugPrint::Function::Forecast, "loop(): cfg: %d state: %d -> %d", cfg.id, cfg.state,
                      Forecast_Cfg::ForecastState::ENABLED);
            cfg.state = Forecast_Cfg::ForecastState::ENABLED;
            cfg.wait  = Forecast_Cfg::refreshInit;
            break;

        case Forecast_Cfg::ForecastState::FAILED:
            if (cfg.errorState < 255) {
                cfg.errorState++;
            }
            Log.debug(DebugPrint::Function::Forecast,
                      "loop(): cfg: %d - Request failed, retrying ... - state: %d -> %d", cfg.id, cfg.state,
                      Forecast_Cfg::ForecastState::ERROR);
            cfg.state = Forecast_Cfg::ForecastState::ERROR;
            cfg.wait  = Forecast_Cfg::refreshDisabled;
            break;

        case Forecast_Cfg::ForecastState::OK:
            if (cfg.errorState > 0) {
                cfg.errorState--;
            }

            // Log.info(DebugPrint::Function::Forecast, "loop: cfg: %d power: P: %f W, P1: %f W, P2: %f W, P3: %f W",
            // cfg.id, cfg.powerSum, cfg.powerL1, cfg.powerL2, cfg.powerL3);

            Log.debug(DebugPrint::Function::Forecast, "loop(): cfg: %d - Request successful - state: %d -> %d", cfg.id,
                      cfg.state, Forecast_Cfg::ForecastState::SLEEP);
            cfg.state = Forecast_Cfg::ForecastState::SLEEP;
            cfg.wait  = Forecast_Cfg::refreshDisabled;
            break;

        case Forecast_Cfg::ForecastState::WAIT:
            Log.error(DebugPrint::Function::Forecast, "loop(): cfg: %d - Request timeout", cfg.id);
            //           httpQueue->del(cfg.url);

            Log.debug(DebugPrint::Function::Forecast, "loop(): cfg: %d state: %d -> %d", cfg.id, cfg.state,
                      Forecast_Cfg::ForecastState::FAILED);
            cfg.state = Forecast_Cfg::ForecastState::FAILED;
            cfg.wait  = Forecast_Cfg::refreshDisabled;
            break;

        case Forecast_Cfg::ForecastState::REQUEST:
            httpQueue->add(
                cfg.url, "", HttpClientQueue::AcceptType::Json,
                [this, cfgId, cfgGeneration](uint32_t queueId, int returnCode, const std::string& payload) {
                    Forecast_Cfg* cfg = findCfgById(cfgId);

                    Log.debug(DebugPrint::Function::Forecast, "loop(): cfg: %d - Request received response", cfg->id);

                    if (!cfg || (cfg->generation != cfgGeneration)) {
                        Log.error(DebugPrint::Function::Forecast, "cfg %d - Request cfg not found", cfg->id);
                        cfg->state = Forecast_Cfg::ForecastState::FAILED;
                        cfg->wait  = Forecast_Cfg::refreshDisabled;
                        return;
                    }

                    if (returnCode == 422) {
                        Log.error(DebugPrint::Function::Forecast, "loop(): cfg: %d - %d Request payload: %s", cfg->id,
                                  returnCode, payload.c_str());
                        cfg->state = Forecast_Cfg::ForecastState::SLEEP;
                        //                        cfg->wait = Forecast_Cfg::refreshDisabled;
                        // TODO: Fehlerhandling ungültige Daten
                        cfg->wait = cfg->refresh * 4;
                        return;
                    }

                    if (returnCode == 429) {
                        Log.error(DebugPrint::Function::Forecast, "loop(): cfg: %d - %d Request payload: %s", cfg->id,
                                  returnCode, payload.c_str());
                        cfg->state = Forecast_Cfg::ForecastState::SLEEP;
                        //                        cfg->wait = Forecast_Cfg::refreshDisabled;
                        // TODO: Fehlerhandling Unzureichendes Kontingent
                        cfg->wait = cfg->refresh * 4;
                        return;
                    }

                    if (returnCode != this->HttpCodeOk) {
                        Log.error(DebugPrint::Function::Forecast,
                                  "loop(): cfg: %d - %d Request %d received error - payload: %s", cfg->id, queueId,
                                  returnCode, payload.c_str());
                        cfg->state = Forecast_Cfg::ForecastState::FAILED;
                        cfg->wait  = Forecast_Cfg::refreshDisabled;
                        return;
                    }

                    if (payload.length() == 0) {
                        Log.error(DebugPrint::Function::Forecast, "loop(): cfg: %d - Request received empty payload",
                                  cfg->id);
                        cfg->state = Forecast_Cfg::ForecastState::FAILED;
                        cfg->wait  = Forecast_Cfg::refreshDisabled;
                        return;
                    }

                    // Log.info(DebugPrint::Function::Forecast, "loop(): cfg: %d - Request payload: %s", cfg->id,
                    // payload.c_str());

                    // ArduinoJson 6:
                    // Parse from the first JSON object without creating an additional std::string via
                    // payload.substr(...).
                    size_t start = payload.find('{');
                    if (start == std::string::npos) {
                        Log.error(DebugPrint::Function::Forecast,
                                  "loop(): cfg: %d - Request payload contains no JSON object", cfg->id);
                        cfg->state = Forecast_Cfg::ForecastState::FAILED;
                        cfg->wait  = Forecast_Cfg::refreshDisabled;
                        return;
                    }

                    const char* jsonPayload = payload.c_str() + start;
                    size_t jsonLen          = payload.length() - start;

                    // Forecast.solar response is a flat object with timestamp keys.
                    // Keep the previous safety margin, but allocate scoped and check overflow explicitly.
                    JsonDocument doc;
                    DeserializationError error = deserializeJson(doc, jsonPayload, jsonLen);
                    if (error || doc.overflowed()) {
                        Log.error(DebugPrint::Function::Forecast,
                                  "loop(): cfg: %d error: request deserializeJson: %s overflow=%u jsonSize=%u", cfg->id,
                                  error.c_str(), doc.overflowed(), measureJson(doc));
                        cfg->state = Forecast_Cfg::ForecastState::FAILED;
                        cfg->wait  = Forecast_Cfg::refreshDisabled;
                        return;
                    }

                    time_t tspNow = Timer.getTimestamp();
                    time_t from   = 0;
                    time_t to     = 0;
                    float toEarn  = 0;
                    float sum     = 0;

                    JsonObject result = doc["result"].as<JsonObject>();
                    if (!result.isNull()) {
                        char currentDocDate[11] = {0};
                        float lastValue         = 0;
                        int targetHour          = 0;

                        for (JsonPair kv : result) {
                            const char* timestamp = kv.key().c_str();
                            float value           = kv.value().as<float>();

                            struct tm tm = {};
                            sscanf(timestamp, "%d-%d-%d %d:%d:%d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour,
                                   &tm.tm_min, &tm.tm_sec);
                            tm.tm_year -= 1900;
                            tm.tm_mon -= 1;
                            time_t tsp = mktime(&tm);

                            Log.debug(DebugPrint::Function::Forecast, "cfg: %d - Zeit: %s, Wert: %.2f Wh", cfg->id,
                                      timestamp, value);

                            char jsonDate[11] = {0};
                            memcpy(jsonDate, timestamp, 10);
                            jsonDate[10] = '\0';
                            int jsonHour = tm.tm_hour;

                            if (strcmp(jsonDate, currentDocDate) != 0) {
                                if (currentDocDate[0] == '\0') {
                                    // set all hours to '0' before the first JSON (-hour)
                                    for (; targetHour < jsonHour; targetHour++) {
                                        Data.setForecastData(targetHour, static_cast<uint8_t>(ForecastField::Hourly), 0,
                                                             1);
                                    }
                                } else {
                                    break;
                                }

                                memcpy(currentDocDate, jsonDate, sizeof(currentDocDate));
                            }

                            if ((to == 0) && (value == 0))
                                from = tsp;
                            if ((to < tsp) && (value > 0))
                                to = tsp;
                            if ((tspNow >= from) && (tspNow <= to))
                                toEarn = value;
                            if (sum < value)
                                sum = value;
                            Data.setForecastData(jsonHour, static_cast<uint8_t>(ForecastField::Hourly),
                                                 (value - lastValue), 1); // store diff
                            lastValue  = value;
                            targetHour = jsonHour + 1;
                        }

                        // fill rest of the day with '0'
                        for (; targetHour <= 23; targetHour++) {
                            Data.setForecastData(targetHour, static_cast<uint8_t>(ForecastField::Hourly), 0, 1);
                        }
                    } else {
                        Log.error(DebugPrint::Function::Forecast, "cfg: %d - 'result' nicht gefunden in Payload",
                                  cfg->id);
                    }

                    doc.clear();

                    cfg->from   = from;
                    cfg->to     = to;
                    cfg->toEarn = toEarn;
                    cfg->sum    = sum;

                    this->newData = true;

                    //                 #if defined(ENABLE_MQTT)
                    //                     this->sendData(cfg);
                    //                 #endif /*ENABLE_MQTT*/

                    cfg->state = Forecast_Cfg::ForecastState::OK;
                    cfg->wait  = Forecast_Cfg::refreshDisabled;
                });
            Log.debug(DebugPrint::Function::Forecast, "fc: loop: cfg: %d state: %d -> %d", cfg.id, cfg.state,
                      Forecast_Cfg::ForecastState::WAIT);
            cfg.state = Forecast_Cfg::ForecastState::WAIT;
            cfg.wait  = Forecast_Cfg::waitTimeout;
            break;

        case Forecast_Cfg::ForecastState::ENABLED:
            cfg.url = "http://api.forecast.solar";
            if (!cfg.apiKey.empty()) {
                cfg.url += "/" + cfg.apiKey;
            }
            cfg.url += "/estimate/watthours";
            cfg.url += "/" + std::to_string(cfg.lat) + "/" + std::to_string(cfg.lon);
            cfg.url += "/" + std::to_string(cfg.ele);
            cfg.url += "/" + std::to_string(cfg.azi);
            cfg.url += "/" + std::to_string(cfg.kwp);
            cfg.url += "?limit=2";
            cfg.url += "&resolution=60";
            Log.verbose(DebugPrint::Function::Forecast, "fc: loop: cfg: %d - URL: %s", cfg.id, cfg.url.c_str());
            Log.debug(DebugPrint::Function::Forecast, "fc: loop: cfg: %d state: %d -> %d", cfg.id, cfg.state,
                      Forecast_Cfg::ForecastState::REQUEST);
            cfg.state = Forecast_Cfg::ForecastState::REQUEST;
            cfg.wait  = Forecast_Cfg::refreshDisabled;
            break;

        case Forecast_Cfg::ForecastState::SLEEP:
            if (cfg.refresh == 0) {
                Log.error(DebugPrint::Function::Forecast, "loop: cfg: %d refresh is 0", cfg.id);
                cfg.state = Forecast_Cfg::ForecastState::ERROR;
                cfg.wait  = Forecast_Cfg::refreshInit;
            } else {
                uint32_t espTime = Timer.getTimestamp();
                uint32_t next    = ((espTime / cfg.refresh) * cfg.refresh) + cfg.refresh;
                Log.verbose(DebugPrint::Function::Forecast, "fc: loop: cfg: %d espTime: %d next: %d", cfg.id, espTime,
                            next);
                Log.debug(DebugPrint::Function::Forecast, "fc: loop: cfg: %d state: %d -> %d", cfg.id, cfg.state,
                          Forecast_Cfg::ForecastState::ENABLED);
                cfg.state = Forecast_Cfg::ForecastState::ENABLED;
                cfg.wait  = next - espTime;
            }
            break;

        case Forecast_Cfg::ForecastState::NONE:
        default:
            if (cfg.enabled == true) {
                Log.debug(DebugPrint::Function::Forecast, "fc: loop: cfg: %d - start - state: %d -> %d", cfg.id,
                          cfg.state, Forecast_Cfg::ForecastState::ENABLED);
                cfg.state = Forecast_Cfg::ForecastState::ENABLED;
                cfg.wait  = Forecast_Cfg::refreshInit;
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

void Forecast::onNetworkConnectionChanged(bool connected) { this->networkConnected = connected; }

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
                JsonDocument doc;
                DeserializationError err = deserializeJson(doc, payload);
                if (err) {
                    Log.error(DebugPrint::Function::Forecast, "payload deserializeJson failed: %s", err.c_str());
                } else {
                    doc.shrinkToFit();

                    // time_t parseTimestamp(const char* datetime, struct tm* outTm = nullptr) {
                    //     struct tm tm = {};

                    //     sscanf(datetime, "%d-%d-%d %d:%d:%d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour,
                    //     &tm.tm_min, &tm.tm_sec); tm.tm_year -= 1900; tm.tm_mon  -= 1;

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
                //             Log.debug(DebugPrint::Function::Battery, "bat: onMqttMessage(): cfg: %d SoC no change
                //             %.2f %", cfg.id, cfg.SoC);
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
