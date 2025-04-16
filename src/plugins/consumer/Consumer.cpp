//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_CONSUMER)

#include "Consumer.hpp"

Consumer::Consumer(IApp *app, HmSystem *sys, uint32_t *timestamp, HttpClientHelper* httpHelper, NewDataCb newDataCb)
    : app {app}
    , sys {sys}
    , timestamp {timestamp}

    , cfg {nullptr}

    , pm {nullptr}

    , mqttTopic {}
    , mqtt {nullptr}

    , isInitialized {false}

    , previousTsp {millis()}
    , httpHelper {httpHelper}
    , newData {false}
    , newDataCb {newDataCb}

//    , queue {}
//    , queueIdxWrite {0}
//    , queueIdxRead {0}

//    , lastRun {0}


//    , _log {}
{}

void Consumer::setup(SettingConsumer *cfg, Powermeter *pm, const char mqttTopic[], PubMqtt *mqtt) {
    this->cfg = cfg;

    this->pm = pm;

    snprintf(this->mqttTopic, SettingMqtt::MqttMaxTopicLength, "%s", mqttTopic);
    this->mqtt = mqtt;

    if(this->mqtt->isConnected())
        this->onMqttConnect();

    this->isInitialized = true;
}

void Consumer::loop() {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip when not initialized or not enabled

    uint32_t Tsp = millis();
    if ((Tsp - this->previousTsp) <= 1000)
        return;  // skip when it is to fast
    this->previousTsp = Tsp;

    if (this->cfg->debug)
        Log.info("con: %s", F("loop:"));

    loopThroughCfgs([this, Tsp](ConsumerCfg* cfg) {
        if (!cfg->enabled)
            return true; // skip cfg

        if (this->cfg->debug)
            Log.info("con: loop: cfg: %d", cfg->id);

        // get PowermeterCfg (Zugriff auf Daten)
        PowermeterCfg *pmCfg = this->pm->findCfgById(cfg->pmId);
        if(pmCfg->enabled != true) {
            // TODO: Errorhandling
            Log.error("con: loop: cfg: %d pm: %d disabled ", cfg->id, pmCfg->id);
            return true; // skip cfg
        }
        Log.info("con: loop: cfg: %d pm: %f ", cfg->id, pmCfg->powerSum);

        // get Price
cfg->costEnabled = false;
cfg->costMin = 0.00;
cfg->costMax = 0.20;
        float costPrice = 0.00;
        bool costOpt = false;

        // get Forecast
        uint16_t powerSolar, powerForecast, powerValid = 0;



        // Calculate target value
        if (cfg->costEnabled == true) {
            // switch on
            if ((costOpt == true) && (costPrice > cfg->costMin) && (costPrice < cfg->costMax)) {
                cfg->sollwertValue = 100;
                cfg->sollwertTsp = Tsp;
// TODO: Action
            }
            // switch off
            if ((costOpt == true) && ((costPrice < cfg->costMin) || (costPrice > cfg->costMax))) {
                cfg->sollwertValue = 0;
                cfg->sollwertTsp = Tsp;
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
        if((Tsp - cfg->istwertTsp) >= ((uint32_t)cfg->refresh * 1000)) {
            switch(cfg->type) {
                #if defined(CON_TYPE_SHELLY)
                case ConsumerCfg::consumerType::Shelly:
                    if (this->cfg->debug)
                        Log.info("http request");

                    httpHelper->add(String(cfg->urlState), "", [this, cfg](int returnCode, String payload) {
                        if (this->cfg->debug)
                            Log.info("http result %d", returnCode);

                        if (returnCode == HTTP_CODE_OK) {
                            if (this->cfg->debug)
                                Log.info("http ok");

                            DynamicJsonDocument doc(2048);
                            DeserializationError error = deserializeJson(doc, payload);

                            if (error) {
                                Log.error("pm: loop: cfg: %d error: deserializeJson: %s", cfg->id, error.c_str());
                                //retval = false;
                            } else {
                                if (this->cfg->debug) {
                                    Log.info("ison: %s %d", parseJsonString(doc, cfg->jsonPathState), parseJsonBool(doc, cfg->jsonPathState));
                                    Log.info("brightness %s %i", parseJsonString(doc, cfg->jsonPathPercent), parseJsonInt(doc, cfg->jsonPathPercent));
                                }

                                if(parseJsonBool(doc, cfg->jsonPathState) == false)
                                    cfg->istwertValue = 0;
                                else
                                    cfg->istwertValue = parseJsonInt(doc, cfg->jsonPathPercent);

                                cfg->power = parseJsonFloat(doc, cfg->jsonPathPower);
                                cfg->istwertTsp = millis();
                                this->newData = true;
                            }

                            Log.info("con: loop: cfg: %d istwert: %d ", cfg->id, cfg->istwertValue);

                        } else {
                            cfg->error++;
                            if(cfg->error >= 10) {
                                cfg->enabled = false;
                            }
                        }
                    });
                    break;
                #endif /*CON_TYPE_SHELLY*/
            }
            return true;
        }

        // Sende sollwert
        if((millis() - cfg->sollwertTsp) >= ((uint32_t)cfg->refresh * 1000)) {
            if(cfg->istwertValue != cfg->sollwertValue) {
//            cfg->error++;
//            if(cfg->error > MAX_ERRORS) {
//                // send Error
// TODO:
//                return true;
//            }
//            // send sollwert to consumer
                switch(cfg->type) {
                    #if defined(CON_TYPE_SHELLY)
                    case ConsumerCfg::consumerType::Shelly:
                        String url = "";
                        if(cfg->sollwertValue == 0)
                            url = String(cfg->urlSet) + "?" + String(cfg->varState) + "=off";
                        else
                            url = String(cfg->urlSet) + "?" + String(cfg->varState) + "=on&" + String(cfg->varPercent) + "=" + String(cfg->sollwertValue);

                        if (this->cfg->debug)
                            Log.info("http request");

                        httpHelper->add(String(url), "", [this, cfg](int returnCode, String payload) {
                            if (this->cfg->debug)
                                Log.info("http result %d", returnCode);

                            if (returnCode == HTTP_CODE_OK) {
                                if (this->cfg->debug)
                                    Log.info("http ok");
                                this->newData = true;
                            } else {
                                cfg->error++;
                                if(cfg->error >= 10) {
                                    cfg->enabled = false;
                                }
                            }
                        });
                        break;
                    #endif /*CON_TYPE_SHELLY*/
                }

// TODO:
//        } else {
//            cfg->error = -1;
            }
            cfg->sollwertTsp = millis();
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

    if(this->newData && this->newDataCb) {
        this->newData = false;
        (this->newDataCb)();
    }
}

uint8_t Consumer::getNumberOfCfgs() {
    return this->cfgs.size();
}

ConsumerCfg* Consumer::addCfg(uint8_t id) {
    ConsumerCfg* retval = nullptr;

    Log.debug("con: addCfg: id: %d", id);

    std::unique_ptr<ConsumerCfg> cfg {new ConsumerCfg(id)};
    retval = this->cfgs.emplace_back(std::move(cfg)).get();

    return retval;
}

bool Consumer::removeCfg(ConsumerCfg* cfg) {
    bool retval = false;

    uint8_t index = cfg->id;
    if (index < (uint8_t)this->cfgs.size() && this->cfgs[index].get() == cfg) {
        auto it = this->cfgs.begin();
        std::advance(it, index);
        it = this->cfgs.erase(it);
    }

    return retval;
}

ConsumerCfg* Consumer::findCfgById(uint8_t id) {
    ConsumerCfg* retval = nullptr;
    if (auto lookup = std::find_if(this->cfgs.begin(), this->cfgs.end(), [id](const std::unique_ptr<ConsumerCfg> &cfg) { return cfg->id == id; }); lookup != this->cfgs.end())
        retval = lookup->get();
    return retval;
}

void Consumer::loopThroughCfgs(std::function<bool(ConsumerCfg* cfg)> cb) {
    for(auto&& cfg : this->cfgs) {
        if(!cb(cfg.get()))
            break;
    }
}

bool Consumer::parseJsonBool(DynamicJsonDocument& jsonDoc, const char* jsonPath) {
    if (strlen(jsonPath) == 0) return false;

    JsonVariantConst value = jsonDoc;

    // Speicherfreundliche Kopie des JSON-Pfads
    char pathCopy[strlen(jsonPath) + 1];
    strcpy(pathCopy, jsonPath);

    char* savePtr = nullptr;
    char* token = strtok_r(pathCopy, ".", &savePtr);

    while (token != nullptr) {
        char* arrayStart = strchr(token, '[');
        if (arrayStart) {
            *arrayStart = '\0';
            int index = strtol(arrayStart + 1, nullptr, 10);

            JsonVariantConst nextValue = value[token];
            if (nextValue.isNull() || !nextValue.is<JsonArrayConst>()) return false;

            JsonArrayConst array = nextValue.as<JsonArrayConst>();
            if (index < 0 || index >= array.size()) return false;

            value = array[index];
        } else {
            value = value[token];
        }

        if (value.isNull()) return false;
        token = strtok_r(nullptr, ".", &savePtr);
    }

    if (value.is<bool>()) return value.as<bool>();

    if (value.is<const char*>()) {
        const char* strValue = value.as<const char*>();
        if (strcmp(strValue, "true") == 0) return true;
        if (strcmp(strValue, "false") == 0) return false;
    }

    return false;
}

int Consumer::parseJsonInt(DynamicJsonDocument& jsonDoc, const char* jsonPath) {
    if (strlen(jsonPath) == 0) return 0;

    JsonVariantConst value = jsonDoc;

    char pathCopy[strlen(jsonPath) + 1];
    strcpy(pathCopy, jsonPath);

    char* savePtr = nullptr;
    char* token = strtok_r(pathCopy, ".", &savePtr);

    while (token != nullptr) {
        char* arrayStart = strchr(token, '[');
        if (arrayStart) {
            *arrayStart = '\0';
            int index = strtol(arrayStart + 1, nullptr, 10);

            JsonVariantConst nextValue = value[token];
            if (nextValue.isNull() || !nextValue.is<JsonArrayConst>()) return 0;

            JsonArrayConst array = nextValue.as<JsonArrayConst>();
            if (index < 0 || index >= array.size()) return 0;

            value = array[index];
        } else {
            value = value[token];
        }

        if (value.isNull()) return 0;
        token = strtok_r(nullptr, ".", &savePtr);
    }

    return value.is<int>() ? value.as<int>() : 0;
}

float Consumer::parseJsonFloat(DynamicJsonDocument& jsonDoc, const char* jsonPath) {
    if (strlen(jsonPath) == 0) return 0.0;

    JsonVariantConst value = jsonDoc;

    char pathCopy[strlen(jsonPath) + 1];
    strcpy(pathCopy, jsonPath);

    char* savePtr = nullptr;
    char* token = strtok_r(pathCopy, ".", &savePtr);

    while (token != nullptr) {
        char* arrayStart = strchr(token, '[');
        if (arrayStart) {
            *arrayStart = '\0';
            int index = strtol(arrayStart + 1, nullptr, 10);

            JsonVariantConst nextValue = value[token];
            if (nextValue.isNull() || !nextValue.is<JsonArrayConst>()) return NAN;

            JsonArrayConst array = nextValue.as<JsonArrayConst>();
            if (index < 0 || index >= array.size()) return NAN;

            value = array[index];
        } else {
            value = value[token];
        }

        if (value.isNull()) return NAN;
        token = strtok_r(nullptr, ".", &savePtr);
    }

    return value.is<float>() ? value.as<float>() : NAN;
}

std::string Consumer::parseJsonString(DynamicJsonDocument& jsonDoc, const char* jsonPath) {
    if (strlen(jsonPath) == 0) return "";

    JsonVariantConst value = jsonDoc;

    // Speicherfreundliche Kopie des JSON-Pfads
    char pathCopy[strlen(jsonPath) + 1];
    strcpy(pathCopy, jsonPath);

    char* savePtr = nullptr;
    char* token = strtok_r(pathCopy, ".", &savePtr);

    while (token != nullptr) {
        char* arrayStart = strchr(token, '[');
        if (arrayStart) {
            *arrayStart = '\0';  // Trennt Schlüssel vom Index
            int index = strtol(arrayStart + 1, nullptr, 10);

            JsonVariantConst nextValue = value[token];
            if (nextValue.isNull() || !nextValue.is<JsonArrayConst>()) return "";

            JsonArrayConst array = nextValue.as<JsonArrayConst>();
            if (index < 0 || index >= array.size()) return "";

            value = array[index];
        } else {
            value = value[token];
        }

        if (value.isNull()) return "";
        token = strtok_r(nullptr, ".", &savePtr);
    }

    return value.is<const char*>() ? value.as<const char*>() : "";
}

void Consumer::onMqttConnect(void) {
    if (!this->isInitialized)
        return;

    this->mqtt->subscribe("con/ctrl/#", PubMqtt::QOS_2);

    if (!this->cfg->enabled)
        return;

//    // "topic":"userdefined battSoCTopic" oder "userdefinedUTopic"
    loopThroughCfgs([this](ConsumerCfg* cfg) {
        if (!cfg->enabled)
            return true;

//        if ((grp->battCfg != ZeroExportGroup::BatteryCfg::mqttU) && (grp->battCfg != ZeroExportGroup::BatteryCfg::mqttSoC))
//            return true;

//        if (!strcmp(grp->battTopic, ""))
//            return true;

//        this->mqtt->subscribeExtern(String(grp->battTopic).c_str(), PubMqtt::QOS_2);

        return true;
    });

    return;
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

#endif /*#if defined(PLUGIN_CONSUMER)*/
