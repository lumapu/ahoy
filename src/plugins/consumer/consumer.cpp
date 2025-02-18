//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_CONSUMER)

#include "consumer.hpp"

consumer::consumer(IApp *app, HmSystem *sys, uint32_t *timestamp)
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

void consumer::setup(SettingConsumer *cfg, const char mqttTopic[], PubMqtt *mqtt) {
    this->cfg = cfg;

//    snprintf(this->mqttTopic, SettingMqtt::MqttMaxTopicLength, "%s", mqttTopic);
//    mMqtt = mqtt;

//    if(mqtt->isConnected())
//        onMqttConnect();

//    this->httpHelper.setup(cfg->debug);

    this->isInitialized = true;
}

void consumer::loop() {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip when not initialized and not enabled

    if ((millis() - this->previousTsp) <= 1000)
        return;  // skip when it is to fast
    this->previousTsp = millis();

    if (this->cfg->debug)
        Log.info("con: %s", F("loop:"));

    loopThroughCfgs([this](consumerCfg* cfg) {
        if (!cfg->enabled)
            return true; // skip cfg

        if ((millis() - cfg->previousTsp) < ((uint32_t)cfg->refresh * 1000))
            return true; // skip cfg
        cfg->previousTsp = millis();

        if (this->cfg->debug)
            Log.info("con: %s %d", F("loop: "), cfg->id);

        switch(cfg->type) {
            #if defined(CON_TYPE_SHELLY)
            case consumerCfg::consumerType::Shelly:
                httpHelper.add(String(cfg->url), "", [this, cfg](int returnCode, String payload) {
                    if (returnCode == HTTP_CODE_OK) {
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
                    }
                });
                break;
            #endif
            #if defined(CON_TYPE_TASMOTA)
            case consumerCfg::consumerType::Tasmota:



                break;
            #endif
            #if defined(CON_TYPE_MQTT)
            case consumerCfg::consumerType::Mqtt:



                break;
            #endif
        }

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

uint8_t consumer::getNumberOfCfgs() {
    return this->cfgs.size();
}

consumerCfg* consumer::addCfg(uint8_t id) {
    consumerCfg* retval = nullptr;

    std::unique_ptr<consumerCfg> cfg {new consumerCfg(id)};
    retval = this->cfgs.emplace_back(std::move(cfg)).get();

    return retval;
}

bool consumer::removeCfg(consumerCfg* cfg) {
    bool retval = false;

    uint8_t index = cfg->id;
    if (index < (uint8_t)this->cfgs.size() && this->cfgs[index].get() == cfg) {
        auto it = this->cfgs.begin();
        std::advance(it, index);
        it = this->cfgs.erase(it);
    }

    return retval;
}

consumerCfg* consumer::findCfgById(uint8_t id) {
    consumerCfg* retval = nullptr;
    if (auto lookup = std::find_if(this->cfgs.begin(), this->cfgs.end(), [id](const std::unique_ptr<consumerCfg> &cfg) { return cfg->id == id; }); lookup != this->cfgs.end())
        retval = lookup->get();
    return retval;
}

void consumer::loopThroughCfgs(std::function<bool(consumerCfg* cfg)> cb) {
    for(auto&& cfg : this->cfgs) {
        if(!cb(cfg.get()))
            break;
    }
}

#endif /*#if defined(PLUGIN_CONSUMER)*/