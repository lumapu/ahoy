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

        if (this->cfg->debug)
            Log.info("pm: %s %d", F("loop: "), cfg->id);



//        return true;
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

void powermeter::loopThroughCfgs(std::function<void(powermeterCfg* cfg)> cb) {
    for(auto&& cfg : this->cfgs) {
//        if(!cb(cfg.get()))
//            break;
        cb(cfg.get());
}
}

#endif /* #if defined(PLUGIN_POWERMETER) */