//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_CASHFLOW)

    #include "plugins/cashflow/Cashflow.h"

Cashflow::Cashflow(IApp* app, HmSystem* sys, std::shared_ptr<HttpClientQueue> httpQueue, NewDataCb newDataCb)
    : Component(Type::Cashflow)
    , app {app}
    , sys {sys}

    , cfg {nullptr}

    #if defined(ENABLE_MQTT)
    //    , mqttTopic {}
    //    , mqttSendData {false}
    //    , mqttSendDataAsJSON {false}
    , mqtt {nullptr}
    #endif /*ENABLE_MQTT*/

    , isInitialized {false}

    , previousTsp {millis()}

    //    , httpHelper {httpHelper}

    , newData {false}
    , newDataCb {newDataCb}

    //    , val {}
    //    , txTopic {}
    //    , txPayload {}

    , cfgs {}
    , deferredCfgDeletes {}

    , sumConsum {}
    , sumDeliver {}

    , networkConnected {false} {
}

    #if defined(ENABLE_MQTT)
void Cashflow::setup(SettingCashflow* cfg, const std::string mqttBaseTopic, bool mqttSendDataAsJSON, PubMqtt* mqtt) {
    this->cfg = cfg;
    //    this->mqttTopic = mqttBaseTopic;
    //    this->mqttSendDataAsJSON = mqttSendDataAsJSON;
    this->mqtt = mqtt;

    //    if(this->mqtt->isConnected())
    //        this->onMqttConnect();

    this->isInitialized = true;
}
    #else
void Cashflow::setup(SettingCashflow* cfg) {
    this->cfg = cfg;

    this->isInitialized = true;
}
    #endif /*ENABLE_MQTT*/

uint32_t Cashflow::loop() {
    if ((!this->isInitialized) || (!this->cfg->enabled)) {
        // skip when not initialized and not enabled
        return 0;
    }

    if ((millis() - this->previousTsp) <= 1000) {
        // skip when it is to fast
        return 0;
    }
    this->previousTsp = millis();

    //    if (this->cfg->debug) {
    //        Log.debug(DebugPrint::Function::Cashflow, "loop");
    //    }

    this->cleanDeferredCfgDeletes();

    this->forEachCfg([this](CashflowCfg& cfg) {
        //        if ((millis() - cfg.previousTsp) < ((uint32_t)cfg.refresh * 1000))
        //            return true; // skip cfg
        //        cfg.previousTsp = millis();

        //        if (this->cfg->debug) {
        //            Log.info(DebugPrint::Function::Cashflow, "loop: cfg: %d state: %d", cfg.id, cfg.state);
        //        }

        //        uint8_t cfgId = cfg->id;
        //        uint8_t cfgGeneration = cfg->generation;

        return true;
    });

    if (this->newData && this->newDataCb) {
        this->newData = false;
        (this->newDataCb)();
    }

    return 0;
}

void Cashflow::onNetworkConnectionChanged(bool connected) { this->networkConnected = connected; }

    #if defined(ENABLE_MQTT)
bool Cashflow::onMqttMessage(const std::string& topic, const std::string& payload) {
    if (!this->isInitialized)
        return false;

    bool topicHasTargetReached = false;

    // TODO:

    return topicHasTargetReached;
}
    #endif /*ENABLE_MQTT*/

#endif /*ENABLE_PLUGIN_CASHFLOW*/
