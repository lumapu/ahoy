//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_CONSUMER)

#include "Consumer.hpp"

Consumer::Consumer(IApp *app, HmSystem *sys, uint32_t *timestamp)
    : app {app}
    , sys {sys}
    , timestamp {timestamp}

    , cfg {nullptr}

    , isInitialized {false}
    , previousTsp {millis()}

//    , mqttTopic {}

//    , queue {}
//    , queueIdxWrite {0}
//    , queueIdxRead {0}

//    , lastRun {0}

//    , mqtt {nullptr}

//    , _log {}
{}

void Consumer::setup(SettingConsumer *cfg, const char mqttTopic[], PubMqtt *mqtt) {
    this->cfg = cfg;

//    snprintf(this->mqttTopic, SettingMqtt::MqttMaxTopicLength, "%s", mqttTopic);
//    mMqtt = mqtt;

//    if(mqtt->isConnected())
//        onMqttConnect();

//    this->httpHelper.setup(cfg->debug);

    this->isInitialized = true;
}

void Consumer::loop() {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip when not initialized and not enabled

    if ((millis() - this->previousTsp) <= 1000)
        return;  // skip when it is to fast
    this->previousTsp = millis();

    if (this->cfg->debug)
        Log.info("con: %s", F("loop:"));

    loopThroughCfgs([this](ConsumerCfg* cfg) {
        if (!cfg->enabled)
            return true; // skip cfg

//        if ((millis() - cfg->previousTsp) < ((uint32_t)cfg->refresh * 1000))
//            return true; // skip cfg
//        cfg->previousTsp = millis();

        if (this->cfg->debug)
        Log.info("con: loop: cfg: %d", cfg->id);

String text;
cfg->refresh = 5;
text = "172.16.18.65/status";
strcpy(cfg->url, text.c_str());
cfg->type = ConsumerCfg::consumerType::Shelly;
text = "lights[0].ison";
strcpy(cfg->jsonPathState, text.c_str());
text = "lights[0].brightness";
strcpy(cfg->jsonPathPercent, text.c_str());

        // Aktualisiere Istwert
        if((millis() - cfg->istwertTsp) >= ((uint32_t)cfg->refresh * 1000)) {
            switch(cfg->type) {
                #if defined(CON_TYPE_SHELLY)
                case ConsumerCfg::consumerType::Shelly:
                    httpHelper.add(String(cfg->url), "", [this, cfg](int returnCode, String payload) {
                        if (returnCode == HTTP_CODE_OK) {
                            DynamicJsonDocument doc(2048);
                            DeserializationError error = deserializeJson(doc, payload);

                            if (error) {
                                Log.error("pm: loop: cfg: %d error: deserializeJson: %s", cfg->id, error.c_str());
                                //retval = false;
                            } else {
                                bool ison = parseJson(doc, cfg->jsonPathState);
                                uint8_t brightness = parseJson(doc, cfg->jsonPathPercent);
                                if(ison == true) {
                                    cfg->istwertValue = brightness;
                                } else {
                                    cfg->istwertValue = 0;
                                }
                                cfg->istwertTsp = millis();
                            }

                            Log.info("con: loop: cfg: %d istwert: %d ", cfg->id, cfg->istwertValue);

                        }
                    });
                    break;
                #endif /*CON_TYPE_SHELLY*/
            }
        }




//        if(cfg->istwertTsp > cfg->sollwertTsp) {
//            cfg->error++;
//            switch(cfg->type) {
//                #if defined(CON_TYPE_SHELLY)
//                case consumerCfg::consumerType::Shelly:
// TODO: get istwert
//                    cfg->istwertValue = 0-100%;
//                    cfg->istwertTsp = millis();


//                    break;
//                #endif /*CON_TYPE_SHELLY*/
//            }

//        }

//        if(cfg->istwertValue != cfg->sollwertValue) {
//            cfg->error++;
//            if(cfg->error > MAX_ERRORS) {
//                // send Error
// TODO:
//                return true;
//            }
//            // send sollwert to consumer
// TODO:
//        } else {
//            cfg->error = -1;
//        }



//        switch(cfg->type) {
//            #if defined(CON_TYPE_SHELLY)
//            case consumerCfg::consumerType::Shelly:
//                httpHelper.add(String(cfg->url), "", [this, cfg](int returnCode, String payload) {
//                    if (returnCode == HTTP_CODE_OK) {
//                        bool retval = true;
//                        float power = 0.0;

//                        DynamicJsonDocument doc(2048);
//                        DeserializationError error = deserializeJson(doc, payload);
//                        if (error) {
        //                    Log.error("deserJson: %s", error.c_str());
//                            retval = false;
//                        } else {



//                        }

//                        if(retval) {
//                            bufferWrite(grp, power);
//                            cfg->power = power;
//                            cfg->bezug = 0.0;
//                            cfg->deliver = 0.0;
//                        }
//                    }
//                });
//                break;
//            #endif
//            #if defined(CON_TYPE_TASMOTA)
//            case consumerCfg::consumerType::Tasmota:



//                break;
//            #endif
//            #if defined(CON_TYPE_MQTT)
//            case consumerCfg::consumerType::Mqtt:



//                break;
//            #endif
//        }

//        if (this->cfg->debug)
//            Log.info("con: %s %d power %f", F("loop: "), cfg->id, cfg->power);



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

}

uint8_t Consumer::getNumberOfCfgs() {
    return this->cfgs.size();
}

ConsumerCfg* Consumer::addCfg(uint8_t id) {
    ConsumerCfg* retval = nullptr;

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

float Consumer::parseJson(DynamicJsonDocument& jsonDoc, const char* jsonPath) {
    JsonVariant value = jsonDoc.as<JsonVariant>();

    // JSON-Pfad aufteilen (mit "." als Trennzeichen)
    char pathCopy[strlen(jsonPath) + 1];
    strcpy(pathCopy, jsonPath); // Kopie des Pfads erstellen, da strtok den Originalstring verändert

    char* token = strtok(pathCopy, "."); // Pfad in Abschnitte splitten
    while (token != nullptr) {
        // Prüfen, ob der aktuelle Token auf ein Array hinweist (z. B. "data[0]")
        char* arrayStart = strchr(token, '[');
        if (arrayStart != nullptr) {
            *arrayStart = '\0'; // Schlüssel vom Array-Index trennen
            int index = atoi(arrayStart + 1); // Array-Index extrahieren

            value = value[token]; // Zum Schlüssel navigieren
            if (!value.is<JsonArray>() || value.isNull()) return NAN;

            value = value[index]; // Zum Array-Index navigieren
        } else {
            value = value[token]; // Zum nächsten Schlüssel navigieren
        }

        if (value.isNull()) return NAN; // Fehler, wenn Schlüssel/Index nicht existiert
        token = strtok(nullptr, ".");  // Nächster Abschnitt des Pfads
    }

    // Wert als Float zurückgeben, egal ob es ursprünglich ein `int` oder `float` ist
    if (value.is<int>() || value.is<float>()) {
        return value.as<float>();
    }

    return NAN; // Fehler, falls der Typ nicht passt
}

#endif /*#if defined(PLUGIN_CONSUMER)*/