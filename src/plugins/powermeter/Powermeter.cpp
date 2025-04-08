//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_POWERMETER)

#include "Powermeter.hpp"

Powermeter::Powermeter(IApp *app, HmSystem *sys, uint32_t *timestamp, HttpClientHelper* httpHelper, NewDataCb newDataCb)
    : app {app}
    , sys {sys}
    , timestamp {timestamp}

    , cfg {nullptr}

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

void Powermeter::setup(SettingPowermeter *cfg, const char mqttTopic[], PubMqtt *mqtt) {
    this->cfg = cfg;

    snprintf(this->mqttTopic, SettingMqtt::MqttMaxTopicLength, "%s", mqttTopic);
    this->mqtt = mqtt;

    if(mqtt->isConnected())
        onMqttConnect();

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
        Log.debug("pm: loop");

    loopThroughCfgs([this](PowermeterCfg* cfg) {
        if (!cfg->enabled)
            return true; // skip cfg

        if ((millis() - cfg->previousTsp) < ((uint32_t)cfg->refresh * 1000))
            return true; // skip cfg
        cfg->previousTsp = millis();

        if (this->cfg->debug)
            Log.info("pm: loop: cfg: %d", cfg->id);
//        {
//            Log.info("pm: %s", cfg->cred);
//        }

        switch(cfg->type) {
            #if defined(PM_TYPE_SHELLY)
            case PowermeterCfg::PowermeterType::Shelly:
                httpHelper->add(String(cfg->url), "", [this, cfg](int returnCode, String payload) {
                    if (returnCode == HTTP_CODE_OK) {
                        int16_t powerSum = 0;
                        int16_t powerL1 = 0;
                        int16_t powerL2 = 0;
                        int16_t powerL3 = 0;
// TODO: deserializeJson liefert NoMemory
// TODO: 2048 vergrößert auf 3072 weil beim Shelly ab und an NoMemory kam
//                        DynamicJsonDocument doc(payload.length() + 256);
                        DynamicJsonDocument doc(3072);
                        DeserializationError error = deserializeJson(doc, payload);

                        if (error) {
                            (cfg->error <= 250) ? cfg->error += 2 : cfg->error = 250;
// TODO: Errorhandling
                            Log.error("pm: loop: cfg: %d error: deserializeJson: %s", cfg->id, error.c_str());
                        } else {
                            (cfg->error > 0) ? cfg->error-- : cfg->error = 0;
// TODO: Errorhandling
                            powerSum = evaluateJsonExpression(doc, cfg->jsonPathPowerSum);
                            powerL1 = evaluateJsonExpression(doc, cfg->jsonPathPowerL1);
                            powerL2 = evaluateJsonExpression(doc, cfg->jsonPathPowerL2);
                            powerL3 = evaluateJsonExpression(doc, cfg->jsonPathPowerL3);
                            cfg->consum = evaluateJsonExpression(doc, cfg->jsonPathConsum);
                            cfg->deliver = evaluateJsonExpression(doc, cfg->jsonPathDeliver);
// TODO: write into table
//                            bufferWrite(grp, power);
// TODO: write into values
                            cfg->powerSum = powerSum;
                            cfg->powerL1 = powerL1;
                            cfg->powerL2 = powerL2;
                            cfg->powerL3 = powerL3;
                            cfg->setPower(powerSum, PowermeterCfg::TargetType::Sum);
                            cfg->setPower(powerL1, PowermeterCfg::TargetType::L1);
                            cfg->setPower(powerL2, PowermeterCfg::TargetType::L2);
                            cfg->setPower(powerL3, PowermeterCfg::TargetType::L3);
                            this->newData = true;
// TODO: send over MQTT
                        }
                    } else {
                        (cfg->error <= 250) ? cfg->error += 2 : cfg->error = 250;
// TODO: Errorhandling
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

    if(this->newData && this->newDataCb) {
        this->newData = false;
        (this->newDataCb)();
    }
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

void Powermeter::onMqttConnect(void) {
    if (!this->isInitialized)
        return;

    this->mqtt->subscribe("pm/ctrl/#", PubMqtt::QOS_2);

    if (!this->cfg->enabled)
        return;

//    // "topic":"userdefined battSoCTopic" oder "userdefinedUTopic"
    loopThroughCfgs([this](PowermeterCfg* cfg) {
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

bool Powermeter::onMqttMessage(const char* topic, const uint8_t* payload, size_t len) {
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

#endif /* #if defined(PLUGIN_POWERMETER) */