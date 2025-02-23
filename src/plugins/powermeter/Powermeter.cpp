//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_POWERMETER)

#include "Powermeter.hpp"

Powermeter::Powermeter(IApp *app, HmSystem *sys, uint32_t *timestamp, HttpClientHelper* httpHelper)
    : app {app}
    , sys {sys}
    , timestamp {timestamp}

    , cfg {nullptr}

    , isInitialized {false}
    , previousTsp {millis()}
    , httpHelper {httpHelper}

//    , mqttTopic {}

//    , queue {}
//    , queueIdxWrite {0}
//    , queueIdxRead {0}

//    , lastRun {0}

//    , mqtt {nullptr}

//    , _log {}
{}

void Powermeter::setup(SettingPowermeter *cfg, const char mqttTopic[], PubMqtt *mqtt) {
    this->cfg = cfg;

//    snprintf(this->mqttTopic, SettingMqtt::MqttMaxTopicLength, "%s", mqttTopic);
//    mMqtt = mqtt;

//    if(mqtt->isConnected())
//        onMqttConnect();

//    this->httpHelper.setup(cfg->debug);

    this->isInitialized = true;
}

void Powermeter::loop() {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip when not initialized and not enabled

    if ((millis() - this->previousTsp) <= 1000)
        return;  // skip when it is to fast
    this->previousTsp = millis();

    if (this->cfg->debug)
        Log.info("pm: loop");

    loopThroughCfgs([this](PowermeterCfg* cfg) {
        if (!cfg->enabled)
            return true; // skip cfg

        if ((millis() - cfg->previousTsp) < ((uint32_t)cfg->refresh * 1000))
            return true; // skip cfg
        cfg->previousTsp = millis();

        if (this->cfg->debug)
          Log.info("pm: loop: cfg: %d", cfg->id);

        switch(cfg->type) {
            #if defined(PM_TYPE_SHELLY)
            case PowermeterCfg::PowermeterType::Shelly:
                httpHelper->add(String(cfg->url), "", [this, cfg](int returnCode, String payload) {
                    if (returnCode == HTTP_CODE_OK) {
                        bool retval = true;
                        float powerSum = 0.0;
                        float powerL1 = 0.0;
                        float powerL2 = 0.0;
                        float powerL3 = 0.0;
// TODO: deserializeJson liefert NoMemory
// TODO: 2048 vergrößert auf 3072 weil beim Shelly ab und an NoMemory kam
//                        DynamicJsonDocument doc(payload.length() + 256);
                        DynamicJsonDocument doc(3072);
                        DeserializationError error = deserializeJson(doc, payload);

                        if (error) {
                            Log.error("pm: loop: cfg: %d error: deserializeJson: %s", cfg->id, error.c_str());
                            retval = false;
                        } else {
                                powerSum = parseJson(doc, cfg->jsonPathPowerSum);
                                powerL1 = parseJson(doc, cfg->jsonPathPowerL1);
                                powerL2 = parseJson(doc, cfg->jsonPathPowerL2);
                                powerL3 = parseJson(doc, cfg->jsonPathPowerL3);
                                cfg->consum = evaluateJsonExpression(doc, cfg->jsonPathConsum);
                                cfg->deliver = evaluateJsonExpression(doc, cfg->jsonPathDeliver);
                        }
                        if(retval) {
// TODO: write into table
//                            bufferWrite(grp, power);
// TODO: write into values
                            cfg->powerSum = powerSum;
                            cfg->powerL1 = powerL1;
                            cfg->powerL2 = powerL2;
                            cfg->powerL3 = powerL3;
//                            cfg->bezug = 0.0;
//                            cfg->deliver = 0.0;
// TODO: send over MQTT
                        }
                    } else {
                        Log.error("pm: loop: cfg: %d error: HTTPrequest: %d", cfg->id, returnCode);
                    }
                });
                break;
            #endif
            #if defined(PM_TYPE_TASMOTA)
            case powermeterCfg::powermeterType::Tasmota:
                break;
            #endif
            #if defined(PM_TYPE_HICHI)
            case powermeterCfg::powermeterType::Hichi:
                break;
            #endif
            #if defined(PM_TYPE_TIBBER)
            /*  Anscheinend nutzt bei mir Tibber auch diese Freq.
                862.75 MHz - keine Verbindung
                863.00 MHz - geht (standard) jedoch hat Tibber dann Probleme... => 4 & 5 Balken
                863.25 MHz - geht (ohne Tibber Probleme) => 3 & 4 Balken
            */
            case powermeterCfg::powermeterType::Tibber:
                if (cfg->refresh < 3) cfg->refresh = 3;
//
                break;
            #endif
            #if defined(PM_TYPE_SHRDZM)
            case powermeterCfg::powermeterType::Shrdzm:
//
                break;
            #endif
        }

        if (this->cfg->debug)
            Log.info("pm: loop: cfg: %d power: P: %f W, P1: %f W, P2: %f W, P3: %f W", cfg->id, cfg->powerSum, cfg->powerL1, cfg->powerL2, cfg->powerL3);

        return true;
    });

}

uint8_t Powermeter::getNumberOfCfgs() {
    return this->cfgs.size();
}

PowermeterCfg* Powermeter::addCfg(uint8_t id) {
    PowermeterCfg* retval = nullptr;

    std::unique_ptr<PowermeterCfg> cfg {new PowermeterCfg(id)};
    retval = this->cfgs.emplace_back(std::move(cfg)).get();

    return retval;
}

bool Powermeter::removeCfg(PowermeterCfg* cfg) {
    bool retval = false;

    uint8_t index = cfg->id;
    if (index < (uint8_t)this->cfgs.size() && this->cfgs[index].get() == cfg) {
        auto it = this->cfgs.begin();
        std::advance(it, index);
        it = this->cfgs.erase(it);
    }

    return retval;
}

PowermeterCfg* Powermeter::findCfgById(uint8_t id) {
    PowermeterCfg* retval = nullptr;
    if (auto lookup = std::find_if(this->cfgs.begin(), this->cfgs.end(), [id](const std::unique_ptr<PowermeterCfg> &cfg) { return cfg->id == id; }); lookup != this->cfgs.end())
        retval = lookup->get();
    return retval;
}

void Powermeter::loopThroughCfgs(std::function<bool(PowermeterCfg* cfg)> cb) {
    for(auto&& cfg : this->cfgs) {
        if(!cb(cfg.get()))
            break;
    }
}

float Powermeter::parseJson(DynamicJsonDocument& jsonDoc, const char* jsonPath) {
    if (strlen(jsonPath) == 0) return 0.0;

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

#endif /* #if defined(PLUGIN_POWERMETER) */