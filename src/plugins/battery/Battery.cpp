//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_BATTERY)

#include "Battery.hpp"

Battery::Battery(IApp *app, HmSystem *sys, uint32_t *timestamp, HttpClientHelper* httpHelper, NewDataCb newDataCb)
: app {app}
, sys {sys}
, timestamp {timestamp}

, cfg {nullptr}

, mqttTopic {}
, mqtt {nullptr}

, isInitialized {false}

, previousTsp {millis()}

, newData {false}
, newDataCb {newDataCb}
{}

void Battery::setup(SettingBattery *cfg, const char mqttTopic[], PubMqtt *mqtt) {
    this->cfg = cfg;

    snprintf(this->mqttTopic, SettingMqtt::MqttMaxTopicLength, "%s", mqttTopic);
    this->mqtt = mqtt;

    if(this->mqtt->isConnected())
        this->onMqttConnect();

    this->isInitialized = true;
}

void Battery::loop() {
    this->cleanDeferredCfgDeletes();

    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip when not initialized and not enabled

    if ((millis() - this->previousTsp) <= 1000)
        return;  // skip when it is to fast
    this->previousTsp = millis();

    if (this->cfg->debug)
        Log.debug("bat: loop");

    this->loopThroughCfgs([this](BatteryCfg* cfg) {
        if (!cfg->enabled)
            return true; // skip cfg







        return true;
    });

    if(this->newData && this->newDataCb) {
        this->newData = false;
        (this->newDataCb)();
    }
}

void Battery::cleanDeferredCfgDeletes() {
    uint32_t now = millis();

    while (!deferredCfgDeletes.empty()) {
        auto& front = deferredCfgDeletes.front();

        if ((int32_t)(now - front.second) >= 0) {  // correct even with millis() overflow
            Log.debug("bat: cleanDeferredCfgDeletes: delete cfg: %d, gen: %d", front.first->id, front.first->generation);
            deferredCfgDeletes.pop();
        } else
            break;
    }
}

uint8_t Battery::getNumberOfCfgs() {
    return this->cfgs.size();
}

BatteryCfg* Battery::addCfg(uint8_t id) {
    BatteryCfg* retval = nullptr;

    std::unique_ptr<BatteryCfg> cfg {new BatteryCfg(id)};
    retval = this->cfgs.emplace_back(std::move(cfg)).get();

    return retval;
}

bool Battery::removeCfg(BatteryCfg* cfg) {
    bool retval = false;

    uint8_t index = cfg->id;
    if (index < (uint8_t)this->cfgs.size() && this->cfgs[index].get() == cfg) {
        auto it = this->cfgs.begin();
        std::advance(it, index);
        it = this->cfgs.erase(it);
    }

    return retval;
}

BatteryCfg* Battery::findCfgById(uint8_t id) {
    BatteryCfg* retval = nullptr;
    if (auto lookup = std::find_if(this->cfgs.begin(), this->cfgs.end(), [id](const std::unique_ptr<BatteryCfg> &cfg) { return cfg->id == id; }); lookup != this->cfgs.end())
        retval = lookup->get();
    return retval;
}

void Battery::loopThroughCfgs(std::function<bool(BatteryCfg* cfg)> cb) {
    for(auto&& cfg : this->cfgs) {
        if(!cb(cfg.get()))
            break;
    }
}

void Battery::onMqttConnect(void) {
}

bool Battery::onMqttMessage(const char* topic, const uint8_t* payload, size_t len) {
    return false;
}

#endif