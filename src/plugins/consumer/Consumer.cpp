//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)

    #include "plugins/consumer/Consumer.hpp"

Consumer::Consumer(IApp* app, HmSystem* sys, std::shared_ptr<HttpClientQueue> httpQueue, NewDataCb newDataCb)
    : Component(Type::Consumer)
    , app {app}
    , sys {sys}

    , cfg {nullptr}

    , mqttTopic {}
    , mqtt {nullptr}

    , isInitialized {false}

    , previousTsp {0}

    , httpQueue {httpQueue}

    , newData {false}
    , newDataCb {newDataCb}

    , pm {nullptr}

    , networkConnected {false} {}

void Consumer::setup(SettingConsumer* cfg, Powermeter* pm, const std::string mqttTopic, PubMqtt* mqtt) {
    this->cfg = cfg;

    this->pm = pm;

    this->mqttTopic = mqttTopic;
    this->mqtt      = mqtt;

    if (cfg->enabled)
        this->mqtt->subscribe("con/ctrl/#", PubMqtt::QOS_2);

    this->isInitialized = true;
}

uint32_t Consumer::loop() {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return 0; // skip when not initialized or not enabled

    this->cleanDeferredCfgDeletes();

    if (millis() < this->previousTsp)
        return 0; // skip when it is to fast

    uint32_t Tsp      = millis();
    this->previousTsp = Tsp + 1000;

    if (this->cfg->debug)
        Log.info(DebugPrint::Function::Consumer, "%s", F("loop:"));

    if (!this->networkConnected)
        return 0; // skip when no network connection

    this->forEachCfg([this, Tsp](ConsumerCfg& cfg) {
        if (!cfg.enabled)
            return true; // skip cfg

        if (this->cfg->debug)
            Log.info(DebugPrint::Function::Consumer, "loop: cfg: %d", cfg.id);

        // get PowermeterCfg (Zugriff auf Daten)
        PowermeterCfg* pmCfg = this->pm->findCfgById(cfg.pmId);
        if (pmCfg->enabled != true) {
            // TODO: Errorhandling
            Log.error(DebugPrint::Function::Consumer, "loop: cfg: %d pm: %d disabled ", cfg.id, pmCfg->id);
            return true; // skip cfg
        }
        Log.info(DebugPrint::Function::Consumer, "loop: cfg: %d pm: %f ", cfg.id, pmCfg->powerSum);

        // get Price
        cfg.costEnabled = false;
        cfg.costMin     = 0.00;
        cfg.costMax     = 0.20;
        float costPrice = 0.00;
        bool costOpt    = false;

        // get Forecast
        // uint16_t powerSolar, powerForecast, powerValid = 0;

        // Calculate target value
        if (cfg.costEnabled == true) {
            // switch on
            if ((costOpt == true) && (costPrice > cfg.costMin) && (costPrice < cfg.costMax)) {
                cfg.sollwertValue = 100;
                cfg.sollwertTsp   = Tsp;
                // TODO: Action
            }
            // switch off
            if ((costOpt == true) && ((costPrice < cfg.costMin) || (costPrice > cfg.costMax))) {
                cfg.sollwertValue = 0;
                cfg.sollwertTsp   = Tsp;
                // TODO: Action
            }
        } else {
            //            switch (cfg->powerTarget) {
            //                case powerTargetType::Sum:
            if (pmCfg->powerSum) {
            }
            //                    break;
            //                case powerTargetType::L1:
            //                    if (pmCfg->powerL1) {
            //
            //                    }
            //                    break;
            //                case powerTargetType::L2:
            //                    if (pmCfg->powerL2) {
            //
            //                    }
            //                    break;
            //                case powerTargetType::L3:
            //                    if (pmCfg->powerL3) {
            //
            //                    }
            //                    break;
            //                default:
            //                    cfg->sollwertValue = 0;
            //                    cfg->sollwertTsp = Tsp;
            // TODO: Action
            //                    break;
            //            }
        }

        // powerConsumption
        // powerYield
        // powerReserve

        // Aktualisiere Istwert
        if ((Tsp - cfg.istwertTsp) >= ((uint32_t)cfg.refresh * 1000)) {
            uint8_t cfgId         = cfg.id;
            uint8_t cfgGeneration = cfg.generation;
            switch (cfg.type) {
                default:
                    [[fallthrough]];
                case ConsumerCfg::consumerType::None:
                    break;

    #if defined(ENABLE_PLUGIN_CONSUMER_TYPE_SHELLY)
                case ConsumerCfg::consumerType::Shelly:
                    if (this->cfg->debug)
                        Log.info(DebugPrint::Function::Consumer, "http request");

                    httpQueue->add(
                        cfg.urlState, "", HttpClientQueue::AcceptType::All,
                        [this, cfgId, cfgGeneration](uint32_t queueId, int returnCode, const std::string& payload) {
                            ConsumerCfg* cfg = findCfgById(cfgId);
                            if (this->cfg->debug)
                                Log.info(DebugPrint::Function::Consumer, "http result %d", returnCode);

                            if (returnCode == HttpCodeOk) {
                                if (this->cfg->debug)
                                    Log.info(DebugPrint::Function::Consumer, "http ok");

                                JsonDocument doc;
                                DeserializationError error = deserializeJson(doc, payload);

                                if (error) {
                                    Log.error(DebugPrint::Function::Consumer,
                                              "pm: loop: cfg: %d error: deserializeJson: %s", cfg->id, error.c_str());
                                    // retval = false;
                                } else {
                                    if (this->cfg->debug) {
                                        Log.info(DebugPrint::Function::Consumer, "ison: %s %d",
                                                 parseJsonString(doc, cfg->jsonPathState.c_str()),
                                                 parseJsonBool(doc, cfg->jsonPathState));
                                        Log.info(DebugPrint::Function::Consumer, "brightness %s %i",
                                                 parseJsonString(doc, cfg->jsonPathPercent),
                                                 parseJsonInt(doc, cfg->jsonPathPercent));
                                    }

                                    if (parseJsonBool(doc, cfg->jsonPathState) == false)
                                        cfg->istwertValue = 0;
                                    else
                                        cfg->istwertValue = parseJsonInt(doc, cfg->jsonPathPercent);

                                    cfg->power      = parseJsonFloat(doc, cfg->jsonPathPower);
                                    cfg->istwertTsp = millis();
                                    this->newData   = true;
                                }

                                Log.info(DebugPrint::Function::Consumer, "loop: cfg: %d istwert: %d ", cfg->id,
                                         cfg->istwertValue);

                            } else {
                                cfg->error++;
                                if (cfg->error >= 10) {
                                    cfg->enabled = false;
                                }
                            }
                        });
                    break;
    #endif /*ENABLE_PLUGIN_CONSUMER_TYPE_SHELLY*/
            }
            return true;
        }

        // Sende sollwert
        if ((millis() - cfg.sollwertTsp) >= ((uint32_t)cfg.refresh * 1000)) {
            if (cfg.istwertValue != cfg.sollwertValue) {
                //            cfg.error++;
                //            if(cfg.error > MAX_ERRORS) {
                //                // send Error
                // TODO:
                //                return true;
                //            }
                //            // send sollwert to consumer
                uint8_t cfgId         = cfg.id;
                uint8_t cfgGeneration = cfg.generation;
                switch (cfg.type) {
                    default:
                        [[fallthrough]];
                    case ConsumerCfg::consumerType::None:
                        break;

    #if defined(ENABLE_PLUGIN_CONSUMER_TYPE_SHELLY)
                    case ConsumerCfg::consumerType::Shelly:
                        std::string url = cfg.urlSet + "?" + cfg.varState;
                        if (cfg.sollwertValue == 0)
                            url += "=off";
                        else
                            url += "=on&" + cfg.varPercent + "=" + std::to_string(cfg.sollwertValue);

                        if (this->cfg->debug)
                            Log.info(DebugPrint::Function::Consumer, "http request");

                        httpQueue->add(
                            url, "", HttpClientQueue::AcceptType::All,
                            [this, cfgId, cfgGeneration](uint32_t queueId, int returnCode, const std::string& payload) {
                                ConsumerCfg* cfg = findCfgById(cfgId);
                                if (this->cfg->debug)
                                    Log.info(DebugPrint::Function::Consumer, "http result %d", returnCode);

                                if (returnCode == HttpCodeOk) {
                                    if (this->cfg->debug)
                                        Log.info(DebugPrint::Function::Consumer, "http ok");
                                    this->newData = true;
                                } else {
                                    cfg->error++;
                                    if (cfg->error >= 10) {
                                        cfg->enabled = false;
                                    }
                                }
                            });
                        break;
    #endif /*ENABLE_PLUGIN_CONSUMER_TYPE_SHELLY*/
                }

                // TODO:
                //        } else {
                //            cfg.error = -1;
            }
            cfg.sollwertTsp = millis();
            return true;
        }

        // TODO: http
        // Überwachung Consumer
        // -> Notprogramm wenn wichtig (Consumer aufgeteilt in 3 Prioritätsstufen)
        // -> Verbraucher schaltet automatisch ab, wenn kein neuer Befehl gesendet wird
        // Überwachung Sollwert/Istwert
        // -> Sollwert senden (Fehlerzähler) -> Notprogramm (Consumer aufgeteilt in 3 Prioritätsstufen)
        // -> Verbraucher schaltet automatisch ab, wenn kein neuer Befehl gesendet wird

        // TODO: mqtt
        // Überwachung Broker
        // -> Notprogramm
        // Überwachung Consumer
        // -> Notprogramm wenn wichtig (Consumer aufgeteilt in 3 Prioritätsstufen)
        // -> Verbraucher schaltet automatisch ab, wenn kein neuer Befehl gesendet wird
        // Überwachung Sollwert/Istwert
        // -> Sollwert senden (Fehlerzähler) -> Notprogramm (Consumer aufgeteilt in 3 Prioritätsstufen)
        // -> Verbraucher schaltet automatisch ab, wenn kein neuer Befehl gesendet wird

        // TODO: Notprogramm
        // -> Übergabe an Zeroexport
        // -> Je nach Prioritätsstufe ... Reboot, Notlauf, Shutdown

        return true;
    });

    if (this->newData && this->newDataCb) {
        this->newData = false;
        (this->newDataCb)();
    }

    return 0;
}

bool Consumer::parseJsonBool(JsonDocument& jsonDoc, const std::string& jsonPath) {
    if (jsonPath.length() == 0)
        return false;

    JsonVariantConst value = jsonDoc;

    // Speicherfreundliche Kopie des JSON-Pfads
    char pathCopy[jsonPath.length() + 1];
    strcpy(pathCopy, jsonPath.c_str());

    char* savePtr = nullptr;
    char* token   = strtok_r(pathCopy, ".", &savePtr);

    while (token != nullptr) {
        char* arrayStart = strchr(token, '[');
        if (arrayStart) {
            *arrayStart = '\0';
            int index   = strtol(arrayStart + 1, nullptr, 10);

            JsonVariantConst nextValue = value[token];
            if (nextValue.isNull() || !nextValue.is<JsonArrayConst>())
                return false;

            JsonArrayConst array = nextValue.as<JsonArrayConst>();
            if (index < 0 || index >= array.size())
                return false;

            value = array[index];
        } else {
            value = value[token];
        }

        if (value.isNull())
            return false;
        token = strtok_r(nullptr, ".", &savePtr);
    }

    if (value.is<bool>())
        return value.as<bool>();

    if (value.is<const char*>()) {
        const char* strValue = value.as<const char*>();
        if (strcmp(strValue, "true") == 0)
            return true;
        if (strcmp(strValue, "false") == 0)
            return false;
    }

    return false;
}

int Consumer::parseJsonInt(JsonDocument& jsonDoc, const std::string& jsonPath) {
    if (jsonPath.length() == 0)
        return 0;

    JsonVariantConst value = jsonDoc;

    char pathCopy[jsonPath.length() + 1];
    strcpy(pathCopy, jsonPath.c_str());

    char* savePtr = nullptr;
    char* token   = strtok_r(pathCopy, ".", &savePtr);

    while (token != nullptr) {
        char* arrayStart = strchr(token, '[');
        if (arrayStart) {
            *arrayStart = '\0';
            int index   = strtol(arrayStart + 1, nullptr, 10);

            JsonVariantConst nextValue = value[token];
            if (nextValue.isNull() || !nextValue.is<JsonArrayConst>())
                return 0;

            JsonArrayConst array = nextValue.as<JsonArrayConst>();
            if (index < 0 || index >= array.size())
                return 0;

            value = array[index];
        } else {
            value = value[token];
        }

        if (value.isNull())
            return 0;
        token = strtok_r(nullptr, ".", &savePtr);
    }

    return value.is<int>() ? value.as<int>() : 0;
}

float Consumer::parseJsonFloat(JsonDocument& jsonDoc, const std::string& jsonPath) {
    if (jsonPath.length() == 0)
        return 0.0;

    JsonVariantConst value = jsonDoc;

    char pathCopy[jsonPath.length() + 1];
    strcpy(pathCopy, jsonPath.c_str());

    char* savePtr = nullptr;
    char* token   = strtok_r(pathCopy, ".", &savePtr);

    while (token != nullptr) {
        char* arrayStart = strchr(token, '[');
        if (arrayStart) {
            *arrayStart = '\0';
            int index   = strtol(arrayStart + 1, nullptr, 10);

            JsonVariantConst nextValue = value[token];
            if (nextValue.isNull() || !nextValue.is<JsonArrayConst>())
                return NAN;

            JsonArrayConst array = nextValue.as<JsonArrayConst>();
            if (index < 0 || index >= array.size())
                return NAN;

            value = array[index];
        } else {
            value = value[token];
        }

        if (value.isNull())
            return NAN;
        token = strtok_r(nullptr, ".", &savePtr);
    }

    return value.is<float>() ? value.as<float>() : NAN;
}

std::string Consumer::parseJsonString(JsonDocument& jsonDoc, const std::string& jsonPath) {
    if (jsonPath.length() == 0)
        return "";

    JsonVariantConst value = jsonDoc;

    // Speicherfreundliche Kopie des JSON-Pfads
    char pathCopy[jsonPath.length() + 1];
    strcpy(pathCopy, jsonPath.c_str());

    char* savePtr = nullptr;
    char* token   = strtok_r(pathCopy, ".", &savePtr);

    while (token != nullptr) {
        char* arrayStart = strchr(token, '[');
        if (arrayStart) {
            *arrayStart = '\0'; // Trennt Schlüssel vom Index
            int index   = strtol(arrayStart + 1, nullptr, 10);

            JsonVariantConst nextValue = value[token];
            if (nextValue.isNull() || !nextValue.is<JsonArrayConst>())
                return "";

            JsonArrayConst array = nextValue.as<JsonArrayConst>();
            if (index < 0 || index >= array.size())
                return "";

            value = array[index];
        } else {
            value = value[token];
        }

        if (value.isNull())
            return "";
        token = strtok_r(nullptr, ".", &savePtr);
    }

    return value.is<const char*>() ? value.as<const char*>() : "";
}

void Consumer::onNetworkConnectionChanged(bool connected) { this->networkConnected = connected; }

bool Consumer::onMqttMessage(const std::string& topic, const std::string& payload) {
    if (!this->isInitialized)
        return false;

    bool result = true;

    result = false;
    //    // FremdTopic "topic":"userdefined battSoCTopic" oder "userdefinedUTopic" ist für ZeroExport(Batterie)
    //    if (!onMqttMessageBattery(topic, payload, len)) {
    //        // LokalerTopic "topic": ???/zero ist für ZeroExport
    //        if (!onMqttMessageZeroExport(topic, payload, len))
    //            result = false;
    //    }

    //    sendLog();
    //    clearLog();

    return result;
}

bool Consumer::onMqttMessage(const char* topic, const uint8_t* payload, size_t len) {
    if (!this->isInitialized)
        return false;

    bool result = true;

    result = false;
    //    // FremdTopic "topic":"userdefined battSoCTopic" oder "userdefinedUTopic" ist für ZeroExport(Batterie)
    //    if (!onMqttMessageBattery(topic, payload, len)) {
    //        // LokalerTopic "topic": ???/zero ist für ZeroExport
    //        if (!onMqttMessageZeroExport(topic, payload, len))
    //            result = false;
    //    }

    //    sendLog();
    //    clearLog();

    return result;
}

#endif /*ENABLE_PLUGIN_CONSUMER*/
