//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_POWERMETER)

#include "powermeter.hpp"

powermeter::powermeter(IApp *app, HmSystem *sys, uint32_t *timestamp)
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

void powermeter::setup(SettingPowermeter *cfg, const char mqttTopic[], PubMqtt *mqtt) {
    this->cfg = cfg;

//    snprintf(this->mqttTopic, SettingMqtt::MqttMaxTopicLength, "%s", mqttTopic);
//    mMqtt = mqtt;

//    if(mqtt->isConnected())
//        onMqttConnect();

//    this->httpHelper.setup(cfg->debug);

    this->isInitialized = true;
}

void powermeter::loop() {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return;

    if ((millis() - this->previousTsp) <= 1000)
        return;  // skip when it is to fast
    this->previousTsp = millis();

    if (this->cfg->debug)
        Log.info("pm: %s", F("loop:"));

    loopThroughCfgs([this](powermeterCfg* cfg) {
        if (!cfg->enabled)
            return true; // skip cfg

        if ((millis() - cfg->previousTsp) < ((uint32_t)cfg->refresh * 1000))
            return true; // skip cfg
        cfg->previousTsp = millis();

        if (this->cfg->debug)
            Log.info("pm: %s %d", F("loop: "), cfg->id);

        switch(cfg->type) {
            #if defined(PM_TYPE_SHELLY)
            case powermeterType::Shelly:
//                getPowermeterWattsShelly(grp);
                httpHelper.add(String(cfg->url), "", [this, cfg](int returnCode, String payload) {
                    if (returnCode == HTTP_CODE_OK) {
                        bool retval = true;
                        float power = 0.0;

                        DynamicJsonDocument doc(2048);
                        DeserializationError error = deserializeJson(doc, payload);
                        if (error) {
        //                    Log.error("deserJson: %s", error.c_str());
                            retval = false;
                        } else {



                        }

                        if(retval) {
//                            bufferWrite(grp, power);
//                            cfg->power = power;
//                            cfg->bezug = 0.0;
//                            cfg->deliver = 0.0;
                        }
                    }
                });
                break;
            #endif
            #if defined(PM_TYPE_TASMOTA)
            case powermeterType::Tasmota:
//                getPowermeterWattsTasmota(grp);
                break;
            #endif
            #if defined(PM_TYPE_HICHI)
            case powermeterType::Hichi:
//                result = getPowermeterWattsHichi(*mLog, group, &power);
                break;
            #endif
            #if defined(PM_TYPE_TIBBER)
            /*  Anscheinend nutzt bei mir Tibber auch diese Freq.
                862.75 MHz - keine Verbindung
                863.00 MHz - geht (standard) jedoch hat Tibber dann Probleme... => 4 & 5 Balken
                863.25 MHz - geht (ohne Tibber Probleme) => 3 & 4 Balken
            */
            case powermeterType::Tibber:
//                if (grp->pm_refresh < 3) grp->pm_refresh = 3;
//                getPowermeterWattsTibber(grp);
                break;
            #endif
            #if defined(PM_TYPE_SHRDZM)
            case powermeterType::Shrdzm:
//                getPowermeterWattsShrdzm(grp);
                break;
            #endif
        }




        return true;
    });



}

uint8_t powermeter::getNumberOfCfgs() {
    return this->cfgs.size();
}

powermeterCfg* powermeter::addCfg(uint8_t id) {
    powermeterCfg* retval = nullptr;

    std::unique_ptr<powermeterCfg> cfg {new powermeterCfg(id)};
    retval = this->cfgs.emplace_back(std::move(cfg)).get();

    return retval;
}

bool powermeter::removeCfg(powermeterCfg* cfg) {
    bool retval = false;

    uint8_t index = cfg->id;
    if (index < (uint8_t)this->cfgs.size() && this->cfgs[index].get() == cfg) {
        auto it = this->cfgs.begin();
        std::advance(it, index);
        it = this->cfgs.erase(it);
    }

    return retval;
}

powermeterCfg* powermeter::findCfgById(uint8_t id) {
    powermeterCfg* retval = nullptr;
    if (auto lookup = std::find_if(this->cfgs.begin(), this->cfgs.end(), [id](const std::unique_ptr<powermeterCfg> &cfg) { return cfg->id == id; }); lookup != this->cfgs.end())
        retval = lookup->get();
    return retval;
}

void powermeter::loopThroughCfgs(std::function<bool(powermeterCfg* cfg)> cb) {
    for(auto&& cfg : this->cfgs) {
        if(!cb(cfg.get()))
            break;
        cb(cfg.get());
    }
}

#endif /* #if defined(PLUGIN_POWERMETER) */