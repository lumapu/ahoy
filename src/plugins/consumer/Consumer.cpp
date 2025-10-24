//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_CONSUMER) && defined(ENABLE_MQTT)

#include "Consumer.hpp"

Consumer::Consumer(IApp *app, HmSystem *sys, HttpClientHelper* httpHelper, NewDataCb newDataCb)
    : Component("Consumer")
    , app {app}
    , sys {sys}

    , cfg {nullptr}

    , mqttTopic {}
    , mqtt {nullptr}

    , isInitialized {false}

    , previousTsp {millis()}

    , httpHelper {httpHelper}

    , newData {false}
    , newDataCb {newDataCb}

    , pm {nullptr}
{}

void Consumer::setup(SettingConsumer *cfg, Powermeter *pm, const std::string mqttTopic, PubMqtt *mqtt) {
    this->cfg = cfg;

    this->pm = pm;

    this->mqttTopic = mqttTopic;
    this->mqtt = mqtt;

    if(this->mqtt->isConnected())
        this->onMqttConnect();

    this->isInitialized = true;
}

void Consumer::loop() {
    this->cleanDeferredCfgDeletes();

    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip when not initialized or not enabled

    uint32_t Tsp = millis();
    if ((Tsp - this->previousTsp) <= 1000)
        return;  // skip when it is to fast
    this->previousTsp = Tsp;

    if (this->cfg->debug)
        Log.info("con: %s", F("loop:"));

    this->loopThroughCfgs([this, Tsp](ConsumerCfg* cfg) {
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
        //uint16_t powerSolar, powerForecast, powerValid = 0;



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
                default:
                    [[fallthrough]];
                case ConsumerCfg::consumerType::None:
                    break;

                #if defined(CON_TYPE_SHELLY)
                case ConsumerCfg::consumerType::Shelly:
                    if (this->cfg->debug)
                        Log.info("http request");

                    httpHelper->add(cfg->urlState, "", [this, cfg](int returnCode, std::string payload) {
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
                                    Log.info("ison: %s %d", parseJsonString(doc, cfg->jsonPathState.c_str()), parseJsonBool(doc, cfg->jsonPathState));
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
                    default:
                        [[fallthrough]];
                    case ConsumerCfg::consumerType::None:
                        break;

                    #if defined(CON_TYPE_SHELLY)
                    case ConsumerCfg::consumerType::Shelly:
                        std::string url = cfg->urlSet + "?" + cfg->varState;
                        if(cfg->sollwertValue == 0)
                            url += "=off";
                        else
                            url += "=on&" + cfg->varPercent + "=" + std::to_string(cfg->sollwertValue);

                        if (this->cfg->debug)
                            Log.info("http request");

                        httpHelper->add(url, "", [this, cfg](int returnCode, std::string payload) {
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

void Consumer::cleanDeferredCfgDeletes() {
    uint32_t now = millis();

    while (!deferredCfgDeletes.empty()) {
        auto& front = deferredCfgDeletes.front();

        if ((int32_t)(now - front.second) >= 0) {  // correct even with millis() overflow
            Log.debug(DebugPrint::Function::Consumer, "pm: cleanDeferredCfgDeletes: delete cfg: %d, gen: %d", front.first->id, static_cast<uint8_t>(front.first->generation));
            deferredCfgDeletes.pop();
        } else
            break;
    }
}

uint8_t Consumer::getNumberOfCfgs() {
    return this->cfgs.size();
}

uint8_t Consumer::getNextId() {
    uint8_t id = 0;

    // check for gaps
    for(;id < this->cfgs.size(); id++) {
        if(nullptr == findCfgById(id))
            return id;
    }

    return id + 1; // next id must be size of cfgs + 1
}

ConsumerCfg* Consumer::addCfg(std::unique_ptr<ConsumerCfg> cfg) {
    ConsumerCfg* retval = nullptr;

    Log.debug(DebugPrint::Function::Consumer, "con: addCfg: id: %d", cfg->id);

    this->cfgs.push_back(std::move(cfg));
    retval = this->cfgs.back().get();

    return retval;
}

bool Consumer::replaceCfg(std::unique_ptr<ConsumerCfg> newCfg) {
    bool retval = false;
    auto it = std::find_if(cfgs.begin(), cfgs.end(), [&newCfg](const auto& cit) { return cit->id == newCfg->id; });

    if(it != cfgs.end()) {
        newCfg->generation = it->get()->generation + 1;

        ConsumerCfg* old = it->release();

        *it = std::move(newCfg);
        retval = true;

        this->deferredCfgDeletes.emplace(std::move(old), millis() + DeferedDeleteTimeout);
    }

    return retval;
}

bool Consumer::removeCfg(ConsumerCfg* cfg) {
    bool retval = false;
    auto it = std::find_if(cfgs.begin(), cfgs.end(), [cfg](const auto& cit) { return cit->id == cfg->id; });

    if(it != cfgs.end()) {
        ConsumerCfg* old = it->release();

        it = this->cfgs.erase(it);
        retval = true;

        this->deferredCfgDeletes.emplace(std::move(old), millis() + DeferedDeleteTimeout);
    }

    return retval;
}

ConsumerCfg* Consumer::findCfgById(uint8_t id) {
    auto it = std::find_if(cfgs.begin(), cfgs.end(), [id](const auto& cit) { return cit->id == id; });
    return (it != cfgs.end()) ? it->get() : nullptr;
}

void Consumer::loopThroughCfgs(std::function<bool(ConsumerCfg* cfg)> cb) {
    for(auto&& cfg : this->cfgs) {
        if(!cb(cfg.get()))
            break;
    }
}

bool Consumer::parseJsonBool(DynamicJsonDocument& jsonDoc, const std::string& jsonPath) {
    if (jsonPath.length() == 0) return false;

    JsonVariantConst value = jsonDoc;

    // Speicherfreundliche Kopie des JSON-Pfads
    char pathCopy[jsonPath.length() + 1];
    strcpy(pathCopy, jsonPath.c_str());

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

int Consumer::parseJsonInt(DynamicJsonDocument& jsonDoc, const std::string& jsonPath) {
    if (jsonPath.length() == 0) return 0;

    JsonVariantConst value = jsonDoc;

    char pathCopy[jsonPath.length() + 1];
    strcpy(pathCopy, jsonPath.c_str());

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

float Consumer::parseJsonFloat(DynamicJsonDocument& jsonDoc, const std::string& jsonPath) {
    if (jsonPath.length() == 0) return 0.0;

    JsonVariantConst value = jsonDoc;

    char pathCopy[jsonPath.length() + 1];
    strcpy(pathCopy, jsonPath.c_str());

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

std::string Consumer::parseJsonString(DynamicJsonDocument& jsonDoc, const std::string& jsonPath) {
    if (jsonPath.length() == 0) return "";

    JsonVariantConst value = jsonDoc;

    // Speicherfreundliche Kopie des JSON-Pfads
    char pathCopy[jsonPath.length() + 1];
    strcpy(pathCopy, jsonPath.c_str());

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

    #warning subscribe nur noch einmal machen, während intialer configuration, aber nicht bei jedem reconnct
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

#endif /*#if defined(PLUGIN_CONSUMER)*/
