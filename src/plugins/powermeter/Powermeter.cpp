//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_POWERMETER)

    #include "plugins/powermeter/Powermeter.hpp"

    #include "plugins/JsonHelper.hpp"
using namespace jsonHelper;

    #include "utils/psram.h"

namespace {
// as<std::string>() returns "null" for a missing key and the JSON text for numbers ("1").
// Missing keys become an empty string, numbers keep their text (node_id is stored as number).
std::string cfgStr(JsonVariantConst v) { return v.isNull() ? std::string() : v.as<std::string>(); }
} // namespace

    #if defined(ENABLE_MQTT)
        #include "utils/mqttHelper.h"
    #endif /*ENABLE_MQTT*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER_HTTP)
        #include <sml.h>
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER_HTTP*/

Powermeter::Powermeter(IApp* app, HmSystem* sys, std::shared_ptr<HttpClientQueue> httpQueue, NewDataCb newDataCb)
    : Component(Type::Powermeter)
    , app {app}
    , sys {sys}

    , cfg {nullptr}

    #if defined(ENABLE_MQTT)
    , mqttTopic {}
    , mqttSendDataAsJSON {false}
    , mqtt {nullptr}
    #endif /*ENABLE_MQTT*/

    , isInitialized {false}

    , httpQueue {httpQueue}

    , newData {false}
    , newDataCb {newDataCb}

    , state {state_t::NONE}
    , oldState {state_t::NONE}

    , val {}
    , txTopic {}
    , txPayload {}

    , networkConnected {false} {
}

    #if defined(ENABLE_MQTT)
void Powermeter::setup(SettingPowermeter* cfg, const std::string mqttBaseTopic, bool mqttSendDataAsJSON,
                       PubMqtt* mqtt) {
    setup(cfg);

    this->mqttTopic          = mqttBaseTopic;
    this->mqttSendDataAsJSON = mqttSendDataAsJSON;
    this->mqtt               = mqtt;
}
    #endif /*ENABLE_MQTT*/

void Powermeter::setup(SettingPowermeter* cfg) {
    Log.info(DebugPrint::Function::Powermeter, "setup:");

    this->cfg = cfg;

    this->isInitialized = true;

    Log.info(DebugPrint::Function::Powermeter, "setup: done");
}

uint32_t Powermeter::loop() {
    if ((!this->isInitialized) || (!this->cfg->enabled)) {
        return 10000; // skip when not initialized or not enabled
    }

    uint32_t Tsp = millis();

    if (this->cfg->debug) {
        Log.verbose(DebugPrint::Function::Powermeter, "loop: tsp: %d", Tsp);
    }

    this->cleanDeferredCfgDeletes();

    this->forEachCfg([this, Tsp](PowermeterCfg& pmCfg) {
        if ((Tsp - pmCfg.startTsp) < pmCfg.nextExec)
            return true;

        if (this->cfg->debug) {
            Log.debug(DebugPrint::Function::Powermeter, "loop: cfg: %d state: %d", pmCfg.id,
                      static_cast<uint8_t>(pmCfg.state));
        }

        uint8_t pmCfgId         = pmCfg.id;
        uint8_t pmCfgGeneration = pmCfg.generation;

        switch (pmCfg.state) {

            case Powermeter_State::ERROR: {
                Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d - TEST state error ...", pmCfg.id);
                // TODO: Errorhandling implementieren
                if (pmCfg.errorState >= MaxErrorNum) {
                    // error
                    // Statusseite Powermeter blinkt mit gelbem Ausrufezeichen
                    // Status über MQTT melden
                }

                pmCfg.nextState = Powermeter_State::SEND_REQUEST;
                pmCfg.nextExec  = MinWaitTime;
                break;
            }

            case Powermeter_State::FAILED: {
                if (pmCfg.errorState < 255) {
                    pmCfg.errorState++;
                }

                Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d - Request failed, retrying ...", pmCfg.id);
                pmCfg.nextState = Powermeter_State::ERROR;

                const uint32_t refresh = std::max(static_cast<uint32_t>(1000 * pmCfg.refresh), MinWaitTime / 2);
                const auto elapsed     = (Tsp > pmCfg.startTsp) ? (Tsp - pmCfg.startTsp) : 0;
                pmCfg.nextExec         = (refresh > elapsed) ? (refresh - elapsed) : 0;
                break;
            }

            case Powermeter_State::OK: {
                if (pmCfg.errorState > 0) {
                    pmCfg.errorState--;
                }

                Log.info(DebugPrint::Function::Powermeter,
                         "loop: cfg: %d power: P: %.1f W, P1: %.1f W, P2: %.1f W, P3: %.1f W", pmCfg.id, pmCfg.powerSum,
                         pmCfg.powerL1, pmCfg.powerL2, pmCfg.powerL3);

                Log.debug(DebugPrint::Function::Powermeter, "loop: cfg: %d - Request successful - state: %d", pmCfg.id,
                          pmCfg.errorState);
                pmCfg.nextState = Powermeter_State::SEND_REQUEST;

                const uint32_t refresh = std::max(static_cast<uint32_t>(1000 * pmCfg.refresh), MinWaitTime / 2);
                const auto elapsed     = (Tsp > pmCfg.startTsp) ? (Tsp - pmCfg.startTsp) : 0;
                pmCfg.nextExec         = (refresh > elapsed) ? (refresh - elapsed) : 0;
                break;
            }

            case Powermeter_State::WAIT_FOR_RESPONSE: {
                Log.error(DebugPrint::Function::Powermeter, "loop: cfg: %d - Request timeout", pmCfg.id);
                if (0 != pmCfg.httpRequestId) {
                    httpQueue->cancel(pmCfg.httpRequestId);
                    pmCfg.httpRequestId = 0;
                }
                pmCfg.nextState = Powermeter_State::FAILED;
                pmCfg.nextExec  = NoWaitTime;
                break;
            }

            case Powermeter_State::SEND_REQUEST: {
                if (this->cfg->debug) {
                    Log.debug(DebugPrint::Function::Powermeter, "loop: cfg: %d - url %s", pmCfg.id, pmCfg.url.c_str());
                }

                if (!this->isConnected()) {
                    if ((Tsp - pmCfg.startTsp) < ((uint32_t)pmCfg.refresh * 1000)) {
                        pmCfg.nextState = Powermeter_State::FAILED;
                        pmCfg.nextExec  = NoWaitTime;
                        break;
                    } else {
                        pmCfg.nextExec = MinWaitTime;
                        break;
                    }
                }

                pmCfg.startTsp = Tsp;

                pmCfg.httpRequestId = httpQueue->add(
                    pmCfg.url, "", HttpClientQueue::AcceptType::All,
                    [this, pmCfgId, pmCfgGeneration](uint32_t queueId, int returnCode, const std::string& payload) {
                        PowermeterCfg* pmCfg = findCfgById(pmCfgId);

                        if (!pmCfg) {
                            Log.error(DebugPrint::Function::Powermeter,
                                      "httpCallback: cfg: %d - Request pmCfg not found", pmCfgId);
                            return;
                        }

                        if (pmCfg->generation != pmCfgGeneration) {
                            Log.debug(DebugPrint::Function::Powermeter,
                                      "httpCallback: cfg: %d - Request pmCfgGeneration not found", pmCfgId);
                            pmCfg->nextState = Powermeter_State::FAILED;
                            pmCfg->nextExec  = NoWaitTime;
                            this->triggerImmediateRun();
                            return;
                        }

                        if (static_cast<int>(HttpClientQueue::Result::Cancelled) == returnCode) {
                            Log.debug(DebugPrint::Function::Powermeter, "httpCallback: cfg: %d - request %u cancelled",
                                      pmCfgId, static_cast<unsigned>(queueId));
                            pmCfg->nextState = Powermeter_State::FAILED;
                            pmCfg->nextExec  = NoWaitTime;
                            this->triggerImmediateRun();
                            return;
                        }

                        if (pmCfg->httpRequestId != queueId) {
                            Log.debug(DebugPrint::Function::Powermeter,
                                      "httpCallback: cfg: %d - ignoring stale request %u (current: %u)", pmCfgId,
                                      static_cast<unsigned>(queueId), static_cast<unsigned>(pmCfg->httpRequestId));
                            pmCfg->nextState = Powermeter_State::FAILED;
                            pmCfg->nextExec  = NoWaitTime;
                            this->triggerImmediateRun();
                            return;
                        }
                        pmCfg->httpRequestId = 0;

                        if (returnCode != this->HttpCodeOk) {
                            Log.error(DebugPrint::Function::Powermeter,
                                      "httpCallback: cfg: %d - Request %d received error: %d", pmCfg->id, queueId,
                                      returnCode);
                            pmCfg->nextState = Powermeter_State::FAILED;
                            pmCfg->nextExec  = NoWaitTime;
                            this->triggerImmediateRun();
                            return;
                        }

                        if (payload.length() == 0) {
                            Log.error(DebugPrint::Function::Powermeter,
                                      "httpCallback: cfg: %d - Request received empty payload", pmCfg->id);
                            pmCfg->nextState = Powermeter_State::FAILED;
                            pmCfg->nextExec  = NoWaitTime;
                            this->triggerImmediateRun();
                            return;
                        }

                        if (!parseResult(*pmCfg, "", payload)) {
                            Log.debug(DebugPrint::Function::Powermeter, "httpCallback: cfg: %d parse result false",
                                      pmCfg->id);

                            pmCfg->nextState = Powermeter_State::FAILED;
                            pmCfg->nextExec  = NoWaitTime;
                            return;
                        }

                        pmCfg->nextState = Powermeter_State::OK;
                        pmCfg->nextExec  = NoWaitTime;

                        if (this->cfg->debug) {
                            Log.debug(DebugPrint::Function::Powermeter,
                                      "httpCallback: cfg: %d state: %d->%d nextExec: %d", pmCfg->id,
                                      static_cast<uint8_t>(pmCfg->state), static_cast<uint8_t>(pmCfg->nextState),
                                      pmCfg->nextExec);
                        }
                        pmCfg->state = pmCfg->nextState;
                        this->triggerImmediateRun();
                    });

                if (pmCfg.httpRequestId > 0) {
                    pmCfg.nextState = Powermeter_State::WAIT_FOR_RESPONSE;
                    pmCfg.nextExec  = pmCfg.refresh * 1000;
                } else {
                    pmCfg.nextState = Powermeter_State::FAILED;
                    pmCfg.nextExec  = MinWaitTime;
                }
                break;
            }

            case Powermeter_State::INIT: {
                switch (pmCfg.type) {

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_HTTP)
                    case Powermeter_Type::Shelly_3EM_http: {
                        pmCfg.url       = "http://" + cfgStr(pmCfg.config["fqdn"]) + "/status";
                        pmCfg.nextState = Powermeter_State::SEND_REQUEST;
                        pmCfg.nextExec  = NoWaitTime;
                        break;
                    }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_HTTP*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_MQTT) && defined(ENABLE_MQTT)
                    case Powermeter_Type::Shelly_3EM_mqtt: {
                        std::string topic = cfgStr(pmCfg.config["topic"]);
                        if (!topic.empty()) {
                            pmCfg.url = topic;
                            this->mqtt->subscribeExtern(topic + "/emeter/+/power", PubMqtt::QOS_2);
                            this->mqtt->subscribeExtern(topic + "/emeter/+/total", PubMqtt::QOS_2);
                            this->mqtt->subscribeExtern(topic + "/emeter/+/total_returned", PubMqtt::QOS_2);
                        }
                        pmCfg.nextState = Powermeter_State::DO_NOTHING;
                        pmCfg.nextExec  = MaxWaitTime;
                        break;
                    }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_MQTT*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_HTTP)
                    case Powermeter_Type::Shelly_Pro_3EM_http: {
                        pmCfg.url       = "http://" + cfgStr(pmCfg.config["fqdn"]) + "/rpc/Shelly.GetStatus?id=0";
                        pmCfg.nextState = Powermeter_State::SEND_REQUEST;
                        pmCfg.nextExec  = NoWaitTime;
                        break;
                    }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_HTTP*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_MQTT) && defined(ENABLE_MQTT)
                    case Powermeter_Type::Shelly_Pro_3EM_mqtt: {
                        std::string topic = cfgStr(pmCfg.config["topic"]);
                        if (!topic.empty()) {
                            pmCfg.url = topic;
                            this->mqtt->subscribeExtern(topic + "/status/em:0", PubMqtt::QOS_2);
                            this->mqtt->subscribeExtern(topic + "/status/emdata:0", PubMqtt::QOS_2);
                        }
                        pmCfg.nextState = Powermeter_State::DO_NOTHING;
                        pmCfg.nextExec  = MaxWaitTime;
                        break;
                    }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_MQTT*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_AHOYSCRIPT_HTTP)
                    case Powermeter_Type::Shelly_Pro_3EM_ahoyscript_http: {
                        pmCfg.url       = "http://" + cfgStr(pmCfg.config["fqdn"]) + "/script/" +
                                          cfgStr(pmCfg.config["script_id"]) + "/ahoy";
                        pmCfg.nextState = Powermeter_State::SEND_REQUEST;
                        pmCfg.nextExec  = NoWaitTime;
                        break;
                    }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_AHOYSCRIPT_HTTP*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_AHOYSCRIPT_MQTT) && defined(ENABLE_MQTT)
                    case Powermeter_Type::Shelly_Pro_3EM_ahoyscript_mqtt: {
                        std::string topic = cfgStr(pmCfg.config["topic"]);
                        if (!topic.empty()) {
                            pmCfg.url = topic;
                            this->mqtt->subscribeExtern(topic + "/ahoy", PubMqtt::QOS_2);
                        }
                        pmCfg.nextState = Powermeter_State::DO_NOTHING;
                        pmCfg.nextExec  = MaxWaitTime;
                        break;
                    }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_AHOYSCRIPT_MQTT*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_HTTP)
                    case Powermeter_Type::Tasmota_http: {
                        pmCfg.url       = "http://" + cfgStr(pmCfg.config["fqdn"]) + "/cm?cmnd=status%2010";
                        pmCfg.nextState = Powermeter_State::SEND_REQUEST;
                        pmCfg.nextExec  = NoWaitTime;
                        break;
                    }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_HTTP*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_MQTT) && defined(ENABLE_MQTT)
                    case Powermeter_Type::Tasmota_mqtt: {
                        std::string topic = cfgStr(pmCfg.config["topic"]);
                        if (!topic.empty()) {
                            pmCfg.url = topic;
                            this->mqtt->subscribeExtern(topic + "/SENSOR", PubMqtt::QOS_2);
                        }
                        pmCfg.nextState = Powermeter_State::DO_NOTHING;
                        pmCfg.nextExec  = MaxWaitTime;
                        break;
                    }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_MQTT*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TAS_HTTP)
                    case Powermeter_Type::Tasmota_Ottelo_Tas_http: {
        #warning ("TODO: Tasmota_Ottelo_Tas_http ... untested")
        #warning ("TODO: Tasmota_Ottelo_Tas_http ... check fqdn")
        #warning ("TODO: Tasmota_Ottelo_Tas_http ... fqdn -> values")
                        pmCfg.url       = "http://" + cfgStr(pmCfg.config["fqdn"]) +
                                          "/cm?cmnd=script?sml[1];sml[2];sml[3];sml[4];sml[5];sml[6]";
                        pmCfg.nextState = Powermeter_State::SEND_REQUEST;
                        pmCfg.nextExec  = NoWaitTime;
                        break;
                    }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TAS_HTTP*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TAS_MQTT) && defined(ENABLE_MQTT)
                    case Powermeter_Type::Tasmota_Ottelo_Tas_mqtt: {
        #warning ("TODO: Tasmota_Ottelo_Tas_mqtt ... untested")
        #warning ("TODO: Tasmota_Ottelo_Tas_mqtt ... check topic")
        #warning ("TODO: Tasmota_Ottelo_Tas_mqtt ... topic -> values")
                        pmCfg.nextExec = MaxWaitTime;
                        break;
                    }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TAS_MQTT*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TC_HTTP)
                    case Powermeter_Type::Tasmota_Ottelo_Tc_http: {
        #warning ("TODO: Tasmota_Ottelo_Tc_http ... untested")
        #warning ("TODO: Tasmota_Ottelo_Tc_http ... check fqdn")
        #warning ("TODO: Tasmota_Ottelo_Tc_http ... fqdn -> values")
                        pmCfg.url       = "http://" + cfgStr(pmCfg.config["fqdn"]) + "/pwr";
                        pmCfg.nextState = Powermeter_State::SEND_REQUEST;
                        pmCfg.nextExec  = NoWaitTime;
                        break;
                    }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TC_HTTP*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TC_MQTT) && defined(ENABLE_MQTT)
                    case Powermeter_Type::Tasmota_Ottelo_Tc_mqtt: {
        #warning ("TODO: Tasmota_Ottelo_Tc_mqtt ... untested")
        #warning ("TODO: Tasmota_Ottelo_Tc_mqtt ... check topic")
        #warning ("TODO: Tasmota_Ottelo_Tc_mqtt ... topic -> values")
                        std::string topic = cfgStr(pmCfg.config["topic"]);
                        if (!topic.empty()) {
                            pmCfg.url = topic;
                            this->mqtt->subscribeExtern(topic + "/SENSOR", PubMqtt::QOS_2);
                        }
                        pmCfg.nextState = Powermeter_State::DO_NOTHING;
                        pmCfg.nextExec  = MaxWaitTime;
                        break;
                    }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TC_MQTT*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER_HTTP)
                    case Powermeter_Type::Tibber_http: {
                        std::string fqdn   = cfgStr(pmCfg.config["fqdn"]);
                        std::string nodeId = cfgStr(pmCfg.config["node_id"]);
                        std::string user   = cfgStr(pmCfg.config["user"]);
                        std::string pass   = cfgStr(pmCfg.config["pass"]);
                        pmCfg.url = "http://" + user + ":" + pass + "@" + fqdn + "/node_data.json?node_id=" + nodeId;
                        pmCfg.nextState = Powermeter_State::SEND_REQUEST;
                        pmCfg.nextExec  = NoWaitTime;
                        break;
                    }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER_HTTP*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHRDZM_HTTP)
                    case Powermeter_Type::Shrdzm_http: {
        #warning ("TODO: Shrdzm_http ... untested")
        #warning ("TODO: Shrdzm_http ... check fqdn, user, pass")
        #warning ("TODO: Shrdzm_http ... fqdn, user, pass -> values")
                        std::string fqdn = cfgStr(pmCfg.config["fqdn"]);
                        std::string user = cfgStr(pmCfg.config["user"]);
                        std::string pass = cfgStr(pmCfg.config["pass"]);
                        pmCfg.url        = "http://" + fqdn + "/getLastData?user=" + user + "&password=" + pass;
                        pmCfg.nextState  = Powermeter_State::SEND_REQUEST;
                        pmCfg.nextExec   = NoWaitTime;
                        break;
                    }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHRDZM_HTTP*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_ECOTRACKER_HTTP)
                    case Powermeter_Type::Ecotracker_http: {
                        pmCfg.url       = "http://" + cfgStr(pmCfg.config["fqdn"]) + "/v1/json";
                        pmCfg.nextState = Powermeter_State::SEND_REQUEST;
                        pmCfg.nextExec  = NoWaitTime;
                        break;
                    }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_ECOTRACKER_HTTP*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_MQTT) && defined(ENABLE_MQTT)
                    case Powermeter_Type::Userdefined_mqtt: {
        #warning ("TODO: Userdefined_mqtt ... untested")
        #warning ("TODO: Userdefined_mqtt ... check topic")
        #warning ("TODO: Userdefined_mqtt ... topic -> values")
                        //     url = "";
                        pmCfg.nextExec = MaxWaitTime;
                        break;
                    }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_MQTT*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_JSON_HTTP)
                    case Powermeter_Type::Userdefined_Json_http: {
        #warning ("TODO: Userdefined_Json_http ... untested")
        #warning ("TODO: Userdefined_Json_http ... check url")
        #warning ("TODO: Userdefined_Json_http ... url -> values")
                        pmCfg.url       = "http://" + cfgStr(pmCfg.config["fqdn"]);
                        pmCfg.nextState = Powermeter_State::SEND_REQUEST;
                        pmCfg.nextExec  = NoWaitTime;
                        //     url = "";
                        break;
                    }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_JSON_HTTP*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_JSON_MQTT) && defined(ENABLE_MQTT)
                    case Powermeter_Type::Userdefined_Json_mqtt: {
        #warning ("TODO: Userdefined_Json_mqtt ... untested")
        #warning ("TODO: Userdefined_Json_mqtt ... check topic")
        #warning ("TODO: Userdefined_Json_mqtt ... topic -> values")
                        //     url = "";
                        pmCfg.nextExec = MaxWaitTime;
                        break;
                    }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_JSON_MQTT*/

                    default: {
                        pmCfg.nextState = Powermeter_State::ERROR;
                        pmCfg.nextExec  = MaxWaitTime;
                        break;
                    }
                }
                break;
            }

            case Powermeter_State::DO_NOTHING:
                pmCfg.startTsp = Tsp;
                pmCfg.nextExec = MaxWaitTime;
                break;

            case Powermeter_State::NONE:
            default: {
                if (pmCfg.enabled) {
                    pmCfg.startTsp  = Tsp;
                    pmCfg.nextExec  = NoWaitTime;
                    pmCfg.nextState = Powermeter_State::INIT;
                } else {
                    pmCfg.nextExec = MaxWaitTime;
                }
                break;
            }

        } // end switch (pmCfg.state)

        if (this->cfg->debug) {
            Log.debug(DebugPrint::Function::Powermeter, "loop: cfg: %d state: %d->%d nextExec: %d", pmCfg.id,
                      static_cast<uint8_t>(pmCfg.state), static_cast<uint8_t>(pmCfg.nextState), pmCfg.nextExec);
        }
        pmCfg.state = pmCfg.nextState;

        return true; // continue forEachCfg
    });

    if (this->newData && this->newDataCb) {
        this->newData = false;
        (this->newDataCb)();
    }

    uint32_t nextExec = MaxWaitTime;
    this->forEachCfg([this, &nextExec](PowermeterCfg& pmCfg) {
        if (nextExec > pmCfg.nextExec)
            nextExec = pmCfg.nextExec;
        return true; // continue forEachCfg
    });

    if (this->cfg->debug) {
        Log.debug(DebugPrint::Function::Powermeter, "loop: nextExec: %d", nextExec);
    }

    return nextExec;
}

bool Powermeter::payloadIsJson(const std::string& payload) {
    const auto first = payload.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return false;
    }
    const auto last  = payload.find_last_not_of(" \t\r\n");
    const char open  = payload[first];
    const char close = payload[last];

    return (open == '{' && close == '}') || (open == '[' && close == ']');
}

// TODO: Move function toHex() to utils?
std::string Powermeter::toHex(const std::string& s, size_t maxBytes) {
    static const char* digits = "0123456789ABCDEF";
    std::string out;
    for (size_t i = 0; i < s.size() && i < maxBytes; ++i) {
        uint8_t b = static_cast<uint8_t>(s[i]);
        out += digits[b >> 4];
        out += digits[b & 0x0F];
        out += ' ';
    }

    return out;
}

bool Powermeter::payloadIsSml(const std::string& payload) {
    static const uint8_t startSequence[8] = {0x1B, 0x1B, 0x1B, 0x1B, 0x01, 0x01, 0x01, 0x01};

    if (payload.size() < sizeof(startSequence)) {
        return false;
    }

    return std::memcmp(payload.data(), startSequence, sizeof(startSequence)) == 0;
}

void Powermeter::onNetworkConnectionChanged(bool connected) { this->networkConnected = connected; }

bool Powermeter::isConnected() { return this->networkConnected; }

bool Powermeter::parseResultJson(PowermeterCfg& pmCfg, JsonDocument& doc) {
    #if defined(ENABLE_PLUGIN_POWERMETER_DIAGNOSTICS)
    if (this->cfg->debug) {
        const size_t jsonLen = measureJson(doc) + 1;
        char* jsonStr        = nullptr;
        bool usedPsram       = false;
        const bool hasPsram  = psramFound();
        if (hasPsram) {
            jsonStr   = static_cast<char*>(PSRAM::instance().allocatePSRAM(jsonLen));
            usedPsram = (jsonStr != nullptr);
        }
        if (!jsonStr) {
            jsonStr = static_cast<char*>(malloc(jsonLen));
            if (jsonStr) {
                if (hasPsram) {
                    Log.debug(DebugPrint::Function::Powermeter,
                              "loop: cfg: %d parseDoc: PSRAM alloc failed, fallback to HEAP", pmCfg.id);
                } else {
                    Log.debug(DebugPrint::Function::Powermeter,
                              "loop: cfg: %d parseDoc: PSRAM not available, using HEAP", pmCfg.id);
                }
            }
        }
        if (jsonStr) {
            serializeJson(doc, jsonStr, jsonLen);
            Log.debug(DebugPrint::Function::Powermeter, "loop: cfg: %d parseDoc payload (%s): %s", pmCfg.id,
                      usedPsram ? "PSRAM" : "HEAP", jsonStr);

            if (usedPsram) {
                PSRAM::instance().freePSRAM(jsonStr);
            } else {
                free(jsonStr);
            }
        } else {
            Log.error(DebugPrint::Function::Powermeter, "loop: cfg: %d parseDoc payload allocation failed (len: %u)",
                      pmCfg.id, static_cast<unsigned int>(jsonLen));
        }
    }
    #endif /*ENABLE_PLUGIN_POWERMETER_DIAGNOSTICS*/

    uint8_t updated = 0;

    switch (pmCfg.type) {

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_HTTP)
        case Powermeter_Type::Shelly_3EM_http: {
            float value;
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "total_power", value)) {
                pmCfg.powerSum = value;
                updated |= fieldBit(Powermeter_DataField::PowerSum);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "emeters[0].power", value)) {
                pmCfg.powerL1 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL1);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "emeters[1].power", value)) {
                pmCfg.powerL2 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL2);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "emeters[2].power", value)) {
                pmCfg.powerL3 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL3);
            }

            float total0 = 0, total1 = 0, total2 = 0;
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "emeters[0].total", total0) &&
                evaluateJsonExpression(static_cast<JsonDocument&>(doc), "emeters[1].total", total1) &&
                evaluateJsonExpression(static_cast<JsonDocument&>(doc), "emeters[2].total", total2)) {
                pmCfg.consum = (total0 + total1 + total2) / 1000.0f;
                updated |= fieldBit(Powermeter_DataField::EnergyImport);
            }

            float ret0 = 0, ret1 = 0, ret2 = 0;
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "emeters[0].total_returned", ret0) &&
                evaluateJsonExpression(static_cast<JsonDocument&>(doc), "emeters[1].total_returned", ret1) &&
                evaluateJsonExpression(static_cast<JsonDocument&>(doc), "emeters[2].total_returned", ret2)) {
                pmCfg.deliver = (ret0 + ret1 + ret2) / 1000.0f;
                updated |= fieldBit(Powermeter_DataField::EnergyExport);
            }
            break;
        }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_HTTP*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_HTTP)
        case Powermeter_Type::Shelly_Pro_3EM_http: {
            float value;
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "em:0.total_act_power", value)) {
                pmCfg.powerSum = value;
                updated |= fieldBit(Powermeter_DataField::PowerSum);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "em:0.a_act_power", value)) {
                pmCfg.powerL1 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL1);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "em:0.b_act_power", value)) {
                pmCfg.powerL2 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL2);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "em:0.c_act_power", value)) {
                pmCfg.powerL3 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL3);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "emdata:0.total_act", value)) {
                pmCfg.consum = value / 1000;
                updated |= fieldBit(Powermeter_DataField::EnergyImport);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "emdata:0.total_act_ret", value)) {
                pmCfg.deliver = value / 1000;
                updated |= fieldBit(Powermeter_DataField::EnergyExport);
            }
            break;
        }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_HTTP*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_MQTT) && defined(ENABLE_MQTT)
        case Powermeter_Type::Shelly_Pro_3EM_mqtt: {
            float value;
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "total_act_power", value) &&
                std::isfinite(value)) {
                pmCfg.powerSum = value;
                updated |= fieldBit(Powermeter_DataField::PowerSum);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "a_act_power", value) && std::isfinite(value)) {
                pmCfg.powerL1 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL1);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "b_act_power", value) && std::isfinite(value)) {
                pmCfg.powerL2 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL2);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "c_act_power", value) && std::isfinite(value)) {
                pmCfg.powerL3 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL3);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "total_act", value) && std::isfinite(value)) {
                pmCfg.consum = value / 1000;
                updated |= fieldBit(Powermeter_DataField::EnergyImport);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "total_act_ret", value) &&
                std::isfinite(value)) {
                pmCfg.deliver = value / 1000;
                updated |= fieldBit(Powermeter_DataField::EnergyExport);
            }
            break;
        }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_MQTT*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_AHOYSCRIPT_HTTP)
        case Powermeter_Type::Shelly_Pro_3EM_ahoyscript_http: {
            float value;
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "total_act_power", value) &&
                std::isfinite(value)) {
                pmCfg.powerSum = value;
                updated |= fieldBit(Powermeter_DataField::PowerSum);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "a_act_power", value) && std::isfinite(value)) {
                pmCfg.powerL1 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL1);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "b_act_power", value) && std::isfinite(value)) {
                pmCfg.powerL2 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL2);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "c_act_power", value) && std::isfinite(value)) {
                pmCfg.powerL3 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL3);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "consumed_energy", value) &&
                std::isfinite(value)) {
                pmCfg.consum = value;
                updated |= fieldBit(Powermeter_DataField::EnergyImport);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "returned_energy", value) &&
                std::isfinite(value)) {
                pmCfg.deliver = value;
                updated |= fieldBit(Powermeter_DataField::EnergyExport);
            }
            break;
        }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_AHOYSCRIPT_HTTP*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_AHOYSCRIPT_MQTT) && defined(ENABLE_MQTT)
        case Powermeter_Type::Shelly_Pro_3EM_ahoyscript_mqtt: {
            float value;
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "total_act_power", value) &&
                std::isfinite(value)) {
                pmCfg.powerSum = value;
                updated |= fieldBit(Powermeter_DataField::PowerSum);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "a_act_power", value) && std::isfinite(value)) {
                pmCfg.powerL1 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL1);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "b_act_power", value) && std::isfinite(value)) {
                pmCfg.powerL2 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL2);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "c_act_power", value) && std::isfinite(value)) {
                pmCfg.powerL3 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL3);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "consumed_energy", value) &&
                std::isfinite(value)) {
                pmCfg.consum = value;
                updated |= fieldBit(Powermeter_DataField::EnergyImport);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "returned_energy", value) &&
                std::isfinite(value)) {
                pmCfg.deliver = value;
                updated |= fieldBit(Powermeter_DataField::EnergyExport);
            }
            break;
        }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_AHOYSCRIPT_MQTT*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_HTTP)
        case Powermeter_Type::Tasmota_http: {
            float value;
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "StatusSNS.ENERGY.Power", value) &&
                std::isfinite(value)) {
                pmCfg.powerSum = value;
                updated |= fieldBit(Powermeter_DataField::PowerSum);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "StatusSNS.ENERGY.Voltage", value)) {
                pmCfg.values["U1"] = value;
                auto u             = pmCfg.getValue<float>("U1");
                auto i             = pmCfg.getValue<float>("I1");
                auto c             = pmCfg.getValue<float>("c1");
                if (u && i && c) {
                    constexpr float DegToRad = 0.01745329252f;
                    pmCfg.powerL1            = *u * *i * std::cos(*c * DegToRad);
                    updated |= fieldBit(Powermeter_DataField::PowerL1);
                }
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "StatusSNS.ENERGY.Current", value)) {
                pmCfg.values["I1"] = value;
                auto u             = pmCfg.getValue<float>("U1");
                auto i             = pmCfg.getValue<float>("I1");
                auto c             = pmCfg.getValue<float>("c1");
                if (u && i && c) {
                    constexpr float DegToRad = 0.01745329252f;
                    pmCfg.powerL1            = *u * *i * std::cos(*c * DegToRad);
                    updated |= fieldBit(Powermeter_DataField::PowerL1);
                }
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "StatusSNS.ENERGY.phase_angle_L1", value)) {
                pmCfg.values["c1"] = value;
                auto u             = pmCfg.getValue<float>("U1");
                auto i             = pmCfg.getValue<float>("I1");
                auto c             = pmCfg.getValue<float>("c1");
                if (u && i && c) {
                    constexpr float DegToRad = 0.01745329252f;
                    pmCfg.powerL1            = *u * *i * std::cos(*c * DegToRad);
                    updated |= fieldBit(Powermeter_DataField::PowerL1);
                }
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "StatusSNS.ENERGY.Voltage_L2", value)) {
                pmCfg.values["U2"] = value;
                auto u             = pmCfg.getValue<float>("U2");
                auto i             = pmCfg.getValue<float>("I2");
                auto c             = pmCfg.getValue<float>("c2");
                if (u && i && c) {
                    constexpr float DegToRad = 0.01745329252f;
                    pmCfg.powerL2            = *u * *i * std::cos(*c * DegToRad);
                    updated |= fieldBit(Powermeter_DataField::PowerL2);
                }
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "StatusSNS.ENERGY.Current_L2", value)) {
                pmCfg.values["I2"] = value;
                auto u             = pmCfg.getValue<float>("U2");
                auto i             = pmCfg.getValue<float>("I2");
                auto c             = pmCfg.getValue<float>("c2");
                if (u && i && c) {
                    constexpr float DegToRad = 0.01745329252f;
                    pmCfg.powerL2            = *u * *i * std::cos(*c * DegToRad);
                    updated |= fieldBit(Powermeter_DataField::PowerL2);
                }
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "StatusSNS.ENERGY.phase_angle_L2", value)) {
                pmCfg.values["c2"] = value;
                auto u             = pmCfg.getValue<float>("U2");
                auto i             = pmCfg.getValue<float>("I2");
                auto c             = pmCfg.getValue<float>("c2");
                if (u && i && c) {
                    constexpr float DegToRad = 0.01745329252f;
                    pmCfg.powerL2            = *u * *i * std::cos(*c * DegToRad);
                    updated |= fieldBit(Powermeter_DataField::PowerL2);
                }
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "StatusSNS.ENERGY.Voltage_L3", value)) {
                pmCfg.values["U3"] = value;
                auto u             = pmCfg.getValue<float>("U3");
                auto i             = pmCfg.getValue<float>("I3");
                auto c             = pmCfg.getValue<float>("c3");
                if (u && i && c) {
                    constexpr float DegToRad = 0.01745329252f;
                    pmCfg.powerL3            = *u * *i * std::cos(*c * DegToRad);
                    updated |= fieldBit(Powermeter_DataField::PowerL3);
                }
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "StatusSNS.ENERGY.Current_L3", value)) {
                pmCfg.values["I3"] = value;
                auto u             = pmCfg.getValue<float>("U3");
                auto i             = pmCfg.getValue<float>("I3");
                auto c             = pmCfg.getValue<float>("c3");
                if (u && i && c) {
                    constexpr float DegToRad = 0.01745329252f;
                    pmCfg.powerL3            = *u * *i * std::cos(*c * DegToRad);
                    updated |= fieldBit(Powermeter_DataField::PowerL3);
                }
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "StatusSNS.ENERGY.phase_angle_L3", value)) {
                pmCfg.values["c3"] = value;
                auto u             = pmCfg.getValue<float>("U3");
                auto i             = pmCfg.getValue<float>("I3");
                auto c             = pmCfg.getValue<float>("c3");
                if (u && i && c) {
                    constexpr float DegToRad = 0.01745329252f;
                    pmCfg.powerL3            = *u * *i * std::cos(*c * DegToRad);
                    updated |= fieldBit(Powermeter_DataField::PowerL3);
                }
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "StatusSNS.ENERGY.Total", value) &&
                std::isfinite(value)) {
                pmCfg.consum = value;
                updated |= fieldBit(Powermeter_DataField::EnergyImport);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "StatusSNS.ENERGY.Supply", value) &&
                std::isfinite(value)) {
                pmCfg.deliver = value;
                updated |= fieldBit(Powermeter_DataField::EnergyExport);
            }
            break;
        }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_HTTP*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_MQTT) && defined(ENABLE_MQTT)
        case Powermeter_Type::Tasmota_mqtt: {
        #warning "TODO: Tasmota_mqtt - untested"
        #warning "TODO: Tasmota_mqtt - parsen"
            float value;
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "+.Power", value) && std::isfinite(value)) {
                pmCfg.powerSum = value;
                updated |= fieldBit(Powermeter_DataField::PowerSum);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "+.Voltage", value)) {
                pmCfg.values["U1"] = value;
                auto u             = pmCfg.getValue<float>("U1");
                auto i             = pmCfg.getValue<float>("I1");
                auto c             = pmCfg.getValue<float>("c1");
                if (u && i && c) {
                    constexpr float DegToRad = 0.01745329252f;
                    pmCfg.powerL1            = *u * *i * std::cos(*c * DegToRad);
                    updated |= fieldBit(Powermeter_DataField::PowerL1);
                }
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "+.Current", value)) {
                pmCfg.values["I1"] = value;
                auto u             = pmCfg.getValue<float>("U1");
                auto i             = pmCfg.getValue<float>("I1");
                auto c             = pmCfg.getValue<float>("c1");
                if (u && i && c) {
                    constexpr float DegToRad = 0.01745329252f;
                    pmCfg.powerL1            = *u * *i * std::cos(*c * DegToRad);
                    updated |= fieldBit(Powermeter_DataField::PowerL1);
                }
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "+.Phaseangle_L1", value)) {
                pmCfg.values["c1"] = value;
                auto u             = pmCfg.getValue<float>("U1");
                auto i             = pmCfg.getValue<float>("I1");
                auto c             = pmCfg.getValue<float>("c1");
                if (u && i && c) {
                    constexpr float DegToRad = 0.01745329252f;
                    pmCfg.powerL1            = *u * *i * std::cos(*c * DegToRad);
                    updated |= fieldBit(Powermeter_DataField::PowerL1);
                }
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "+.Voltage_L2", value)) {
                pmCfg.values["U2"] = value;
                auto u             = pmCfg.getValue<float>("U2");
                auto i             = pmCfg.getValue<float>("I2");
                auto c             = pmCfg.getValue<float>("c2");
                if (u && i && c) {
                    constexpr float DegToRad = 0.01745329252f;
                    pmCfg.powerL2            = *u * *i * std::cos(*c * DegToRad);
                    updated |= fieldBit(Powermeter_DataField::PowerL2);
                }
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "+.Current_L2", value)) {
                pmCfg.values["I2"] = value;
                auto u             = pmCfg.getValue<float>("U2");
                auto i             = pmCfg.getValue<float>("I2");
                auto c             = pmCfg.getValue<float>("c2");
                if (u && i && c) {
                    constexpr float DegToRad = 0.01745329252f;
                    pmCfg.powerL2            = *u * *i * std::cos(*c * DegToRad);
                    updated |= fieldBit(Powermeter_DataField::PowerL2);
                }
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "+.Phaseangle_L2", value)) {
                pmCfg.values["c2"] = value;
                auto u             = pmCfg.getValue<float>("U2");
                auto i             = pmCfg.getValue<float>("I2");
                auto c             = pmCfg.getValue<float>("c2");
                if (u && i && c) {
                    constexpr float DegToRad = 0.01745329252f;
                    pmCfg.powerL2            = *u * *i * std::cos(*c * DegToRad);
                    updated |= fieldBit(Powermeter_DataField::PowerL2);
                }
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "+.Voltage_L3", value)) {
                pmCfg.values["U3"] = value;
                auto u             = pmCfg.getValue<float>("U3");
                auto i             = pmCfg.getValue<float>("I3");
                auto c             = pmCfg.getValue<float>("c3");
                if (u && i && c) {
                    constexpr float DegToRad = 0.01745329252f;
                    pmCfg.powerL3            = *u * *i * std::cos(*c * DegToRad);
                    updated |= fieldBit(Powermeter_DataField::PowerL3);
                }
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "+.Current_L3", value)) {
                pmCfg.values["I3"] = value;
                auto u             = pmCfg.getValue<float>("U3");
                auto i             = pmCfg.getValue<float>("I3");
                auto c             = pmCfg.getValue<float>("c3");
                if (u && i && c) {
                    constexpr float DegToRad = 0.01745329252f;
                    pmCfg.powerL3            = *u * *i * std::cos(*c * DegToRad);
                    updated |= fieldBit(Powermeter_DataField::PowerL3);
                }
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "+.Phaseangle_L3", value)) {
                pmCfg.values["c3"] = value;
                auto u             = pmCfg.getValue<float>("U3");
                auto i             = pmCfg.getValue<float>("I3");
                auto c             = pmCfg.getValue<float>("c3");
                if (u && i && c) {
                    constexpr float DegToRad = 0.01745329252f;
                    pmCfg.powerL3            = *u * *i * std::cos(*c * DegToRad);
                    updated |= fieldBit(Powermeter_DataField::PowerL3);
                }
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "+.Total", value) && std::isfinite(value)) {
                pmCfg.consum = value;
                updated |= fieldBit(Powermeter_DataField::EnergyImport);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "+.Supply", value) && std::isfinite(value)) {
                pmCfg.deliver = value;
                updated |= fieldBit(Powermeter_DataField::EnergyExport);
            }
            break;
        }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_MQTT*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TAS_HTTP)
        case Powermeter_Type::Tasmota_Ottelo_Tas_http: {
        #warning "TODO: Tasmota_Ottelo_Tas_http - untested"
        #warning "TODO: Tasmota_Ottelo_Tas_http - parsen"
            float value;
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "script.sml[1]", value) &&
                std::isfinite(value)) {
                pmCfg.powerSum = value;
                updated |= fieldBit(Powermeter_DataField::PowerSum);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "script.sml[4]", value) &&
                std::isfinite(value)) {
                pmCfg.powerL1 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL1);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "script.sml[5]", value) &&
                std::isfinite(value)) {
                pmCfg.powerL2 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL2);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "script.sml[6]", value) &&
                std::isfinite(value)) {
                pmCfg.powerL3 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL3);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "script.sml[2]", value) &&
                std::isfinite(value)) {
                pmCfg.consum = value;
                updated |= fieldBit(Powermeter_DataField::EnergyImport);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "script.sml[3]", value) &&
                std::isfinite(value)) {
                pmCfg.deliver = value;
                updated |= fieldBit(Powermeter_DataField::EnergyExport);
            }
            break;
        }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TAS_HTTP*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TAS_MQTT) && defined(ENABLE_MQTT)
        case Powermeter_Type::Tasmota_Ottelo_Tas_mqtt: {
        #warning "TODO: Tasmota_Ottelo_Tas_mqtt - untested"
        #warning "TODO: Tasmota_Ottelo_Tas_mqtt - parsen"
            float value;
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "script.sml[1]", value) &&
                std::isfinite(value)) {
                pmCfg.powerSum = value;
                updated |= fieldBit(Powermeter_DataField::PowerSum);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "script.sml[4]", value) &&
                std::isfinite(value)) {
                pmCfg.powerL1 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL1);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "script.sml[5]", value) &&
                std::isfinite(value)) {
                pmCfg.powerL2 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL2);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "script.sml[6]", value) &&
                std::isfinite(value)) {
                pmCfg.powerL3 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL3);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "script.sml[2]", value) &&
                std::isfinite(value)) {
                pmCfg.consum = value;
                updated |= fieldBit(Powermeter_DataField::EnergyImport);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "script.sml[3]", value) &&
                std::isfinite(value)) {
                pmCfg.deliver = value;
                updated |= fieldBit(Powermeter_DataField::EnergyExport);
            }
            break;
        }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TAS_MQTT*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TC_HTTP)
        case Powermeter_Type::Tasmota_Ottelo_Tc_http: {
        #warning "TODO: Tasmota_Ottelo_Tc_http - untested"
        #warning "TODO: Tasmota_Ottelo_Tc_http - parsen"
            float value;
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "sml1", value) && std::isfinite(value)) {
                pmCfg.powerSum = value;
                updated |= fieldBit(Powermeter_DataField::PowerSum);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "sml4", value) && std::isfinite(value)) {
                pmCfg.powerL1 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL1);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "sml5", value) && std::isfinite(value)) {
                pmCfg.powerL2 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL2);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "sml6", value) && std::isfinite(value)) {
                pmCfg.powerL3 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL3);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "sml2", value) && std::isfinite(value)) {
                pmCfg.consum = value;
                updated |= fieldBit(Powermeter_DataField::EnergyImport);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "sml3", value) && std::isfinite(value)) {
                pmCfg.deliver = value;
                updated |= fieldBit(Powermeter_DataField::EnergyExport);
            }
            break;
        }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TC_HTTP*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TC_MQTT) && defined(ENABLE_MQTT)
        case Powermeter_Type::Tasmota_Ottelo_Tc_mqtt: {
        #warning "TODO: Tasmota_Ottelo_Tc_mqtt - untested"
        #warning "TODO: Tasmota_Ottelo_Tc_mqtt - parsen"
            float value;
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "+.Power", value) && std::isfinite(value)) {
                pmCfg.values["P"] = value;
                pmCfg.powerSum    = value;
                updated |= fieldBit(Powermeter_DataField::PowerSum);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "+.power_L1", value) && std::isfinite(value)) {
                pmCfg.values["P1"] = value;
                pmCfg.powerL1      = value;
                updated |= fieldBit(Powermeter_DataField::PowerL1);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "+.power_L2", value) && std::isfinite(value)) {
                pmCfg.values["P2"] = value;
                pmCfg.powerL2      = value;
                updated |= fieldBit(Powermeter_DataField::PowerL2);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "+.power_L3", value) && std::isfinite(value)) {
                pmCfg.values["P3"] = value;
                pmCfg.powerL3      = value;
                updated |= fieldBit(Powermeter_DataField::PowerL3);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "+.ImportActive", value) &&
                std::isfinite(value)) {
                pmCfg.values["Wc"] = value;
                pmCfg.consum       = value;
                updated |= fieldBit(Powermeter_DataField::EnergyImport);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "+.ExportActive", value) &&
                std::isfinite(value)) {
                pmCfg.values["Wd"] = value;
                pmCfg.deliver      = value;
                updated |= fieldBit(Powermeter_DataField::EnergyExport);
            }
            break;
        }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TC_MQTT*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHRDZM_HTTP)
        case Powermeter_Type::Shrdzm_http: {
        #warning "TODO: Shrdzm_http - untested"
        #warning "TODO: Shrdzm_http - parsen"
            float value;
            // U = Spannung, I = Strom, P = Leistung, S = Scheinleistung, Q = Blindleistung, W = Arbeit, c = consum, d =
            // deliver 1.7.0 = +P 2.7.0 = -P 1.8.0 = WPc kWh Bezug 2.8.0 = WPd kWh Einspeisung 3.8.0 = WQc kVAr Bezug
            // 4.8.0 = WQd kVAr Einspeisung
            // P = 16.7.0
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "16.7.0", value)) {
                pmCfg.values["P"] = value;
            }
            // U1 = 32.7.0
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "32.7.0", value)) {
                pmCfg.values["U1"] = value;
            }
            // I1 = 31.7.0
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "31.7.0", value)) {
                pmCfg.values["I1"] = value;
            }
            // S1 = U1 * I1
            if ((pmCfg.getValue<float>("U1").value_or(0.0f) != 0.0f) &&
                (pmCfg.getValue<float>("I1").value_or(0.0f) != 0.0f)) {
                pmCfg.values["S1"] =
                    pmCfg.getValue<float>("U1").value_or(0.0f) * pmCfg.getValue<float>("I1").value_or(0.0f);
            }
            // U2 = 52.7.0
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "52.7.0", value)) {
                pmCfg.values["U2"] = value;
            }
            // I2 = 51.7.0
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "51.7.0", value)) {
                pmCfg.values["I2"] = value;
            }
            // S2 = U2 * I2
            if ((pmCfg.getValue<float>("U2").value_or(0.0f) != 0.0f) &&
                (pmCfg.getValue<float>("I2").value_or(0.0f) != 0.0f)) {
                pmCfg.values["S2"] =
                    pmCfg.getValue<float>("U2").value_or(0.0f) * pmCfg.getValue<float>("I2").value_or(0.0f);
            }
            // U3 = 72.7.0
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "72.7.0", value)) {
                pmCfg.values["U3"] = value;
            }
            // I3 = 71.7.0
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "71.7.0", value)) {
                pmCfg.values["I3"] = value;
            }
            // S3 = U3 * I3
            if ((pmCfg.getValue<float>("U3").value_or(0.0f) != 0.0f) &&
                (pmCfg.getValue<float>("I3").value_or(0.0f) != 0.0f)) {
                pmCfg.values["S3"] =
                    pmCfg.getValue<float>("U3").value_or(0.0f) * pmCfg.getValue<float>("I3").value_or(0.0f);
            }
            // S = S1 + S2 + S3
            pmCfg.values["S"] = pmCfg.getValue<float>("S1").value_or(0.0f) +
                                pmCfg.getValue<float>("S2").value_or(0.0f) + pmCfg.getValue<float>("S3").value_or(0.0f);
            // cosPhi = P / S
            // if (pmCfg.getValue<float>("S").value_or(0.0f) != 0) {
            //     pmCfg.values["cosPhi"] =
            //         pmCfg.getValue<float>("P").value_or(0.0f) / pmCfg.getValue<float>("S").value_or(0.0f);
            // } else {
            //     if (pmCfg.getValue<float>("P").value_or(0.0f) < 0) {
            //         pmCfg.values["cosPhi"] = -1.0f;
            //     }
            //     if (pmCfg.getValue<float>("P").value_or(0.0f) < 0) {
            //         pmCfg.values["cosPhi"] = 0.0f;
            //     }
            //     if (pmCfg.getValue<float>("P").value_or(0.0f) > 0) {
            //         pmCfg.values["cosPhi"] = 1.0f;
            //     }
            // }
            // // P1
            // pmCfg.values["P1"] = pmCfg.getValue<float>("U1").value_or(0.0f) *
            //                      pmCfg.getValue<float>("I1").value_or(0.0f) *
            //                      pmCfg.getValue<float>("cosPhi1").value_or(0.0f);
            // // P1
            // pmCfg.values["P2"] = pmCfg.getValue<float>("U2").value_or(0.0f) *
            //                      pmCfg.getValue<float>("I2").value_or(0.0f) *
            //                      pmCfg.getValue<float>("cosPhi2").value_or(0.0f);
            // // P3
            // pmCfg.values["P3"] = pmCfg.getValue<float>("U3").value_or(0.0f) *
            //                      pmCfg.getValue<float>("I3").value_or(0.0f) *
            //                      pmCfg.getValue<float>("cosPhi3").value_or(0.0f);

            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "16.7.0", value) && std::isfinite(value)) {
                pmCfg.values["P"] = value;
                pmCfg.powerSum    = value;
                updated |= fieldBit(Powermeter_DataField::PowerSum);
            }
            // pmCfg.powerSum = evaluateJsonExpression(static_cast<JsonDocument&>(doc), "16.7.0");
            // if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "16.7.0", value)) {
            //     pmCfg.powerL1 = value;
            // }
            // pmCfg.powerL1 = evaluateJsonExpression(static_cast<JsonDocument&>(doc), "L1");
            // pmCfg.powerL2 = evaluateJsonExpression(static_cast<JsonDocument&>(doc), "L2");
            // pmCfg.powerL3 = evaluateJsonExpression(static_cast<JsonDocument&>(doc), "L3");
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "1.8.0", value) && std::isfinite(value)) {
                pmCfg.values["WPc"] = value;
                pmCfg.consum        = value;
                updated |= fieldBit(Powermeter_DataField::EnergyImport);
            }
            // pmCfg.consum = evaluateJsonExpression(static_cast<JsonDocument&>(doc), "1.8.0");
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "2.8.0", value) && std::isfinite(value)) {
                pmCfg.values["WPd"] = value;
                pmCfg.deliver       = value;
                updated |= fieldBit(Powermeter_DataField::EnergyExport);
            }
            // pmCfg.deliver = evaluateJsonExpression(static_cast<JsonDocument&>(doc), "2.8.0");

            if (pmCfg.getValue<float>("P1").value_or(0.0f) == 0) {
                //     P1 = P × S1 / (S1 + S2 + S3)
            }
            if (pmCfg.getValue<float>("P2").value_or(0.0f) == 0) {
                //     P2 = P × S2 / (S1 + S2 + S3)
            }
            if (pmCfg.getValue<float>("P3").value_or(0.0f) == 0) {
                //     P3 = P × S3 / (S1 + S2 + S3)
            }
            break;
        }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHRDZM_HTTP*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_ECOTRACKER_HTTP)
        case Powermeter_Type::Ecotracker_http: {
            float value;
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "power", value) && std::isfinite(value)) {
                pmCfg.powerSum = value;
                updated |= fieldBit(Powermeter_DataField::PowerSum);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "powerPhase1", value) && std::isfinite(value)) {
                pmCfg.powerL1 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL1);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "powerPhase2", value) && std::isfinite(value)) {
                pmCfg.powerL2 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL2);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "powerPhase3", value) && std::isfinite(value)) {
                pmCfg.powerL3 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL3);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "energyCounterIn", value) &&
                std::isfinite(value)) {
                pmCfg.consum = value / 1000.0f;
                updated |= fieldBit(Powermeter_DataField::EnergyImport);
            }
            if (evaluateJsonExpression(static_cast<JsonDocument&>(doc), "energyCounterOut", value) &&
                std::isfinite(value)) {
                pmCfg.deliver = value / 1000.0f;
                updated |= fieldBit(Powermeter_DataField::EnergyExport);
            }
            break;
        }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_ECOTRACKER_HTTP*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_JSON_HTTP)
        case Powermeter_Type::Userdefined_Json_http: {
        #warning "TODO: Userdefined_Json_http - untested"
        #warning "TODO: Userdefined_Json_http - parsen"
            //                                         // pmCfg.powerSum =
            //                                         evaluateJsonExpression(static_cast<JsonDocument&>(doc),
            //                                         "StatusSNS.ENERGY.Power");
            //                                         // // pmCfg.powerL1 =
            //                                         evaluateJsonExpression(static_cast<JsonDocument&>(doc),
            //                                         pmCfg.jsonPathPowerL1);
            //                                         // // pmCfg.powerL2 =
            //                                         evaluateJsonExpression(static_cast<JsonDocument&>(doc),
            //                                         pmCfg.jsonPathPowerL2);
            //                                         // // pmCfg.powerL3 =
            //                                         evaluateJsonExpression(static_cast<JsonDocument&>(doc),
            //                                         pmCfg.jsonPathPowerL3);
            //                                         // pmCfg.consum =
            //                                         evaluateJsonExpression(static_cast<JsonDocument&>(doc),
            //                                         "StatusSNS.ENERGY.Total");
            //                                         // pmCfg.deliver =
            //                                         evaluateJsonExpression(static_cast<JsonDocument&>(doc),
            //                                         "StatusSNS.ENERGY.Supply");
            break;
        }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_JSON_HTTP*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_JSON_MQTT) && defined(ENABLE_MQTT)
        case Powermeter_Type::Userdefined_Json_mqtt: {
        #warning "TODO: Userdefined_Json_mqtt - untested"
        #warning "TODO: Userdefined_Json_mqtt - parsen"
            //                                         // pmCfg.powerSum =
            //                                         evaluateJsonExpression(static_cast<JsonDocument&>(doc),
            //                                         "StatusSNS.ENERGY.Power");
            //                                         // // pmCfg.powerL1 =
            //                                         evaluateJsonExpression(static_cast<JsonDocument&>(doc),
            //                                         pmCfg.jsonPathPowerL1);
            //                                         // // pmCfg.powerL2 =
            //                                         evaluateJsonExpression(static_cast<JsonDocument&>(doc),
            //                                         pmCfg.jsonPathPowerL2);
            //                                         // // pmCfg.powerL3 =
            //                                         evaluateJsonExpression(static_cast<JsonDocument&>(doc),
            //                                         pmCfg.jsonPathPowerL3);
            //                                         // pmCfg.consum =
            //                                         evaluateJsonExpression(static_cast<JsonDocument&>(doc),
            //                                         "StatusSNS.ENERGY.Total");
            //                                         // pmCfg.deliver =
            //                                         evaluateJsonExpression(static_cast<JsonDocument&>(doc),
            //                                         "StatusSNS.ENERGY.Supply");
            break;
        }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_JSON_MQTT*/

        case Powermeter_Type::NONE:
        default: {
            pmCfg.powerSum = 0.6f;
            pmCfg.powerL1  = 0.1f;
            pmCfg.powerL2  = 0.2f;
            pmCfg.powerL3  = 0.3f;
            pmCfg.consum   = 1.0f;
            pmCfg.deliver  = 11.0f;
            break;
        }
    }

    if (0 != updated) {
        this->acceptResult(pmCfg, updated);
        return true;
    }

    return false;
}

bool Powermeter::parseResultSml(PowermeterCfg& pmCfg, const std::string& payload) {
    uint8_t updated = 0;

    switch (pmCfg.type) {

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER_HTTP)
        case Powermeter_Type::Tibber_http: {
            float _powerMeterTotal  = NAN;
            float _powerMeter1Power = NAN;
            float _powerMeter2Power = NAN;
            float _powerMeter3Power = NAN;
            float _powerMeterImport = NAN;
            float _powerMeterExport = NAN;

            const std::list<OBISHandler> smlHandlerList {
                {{0x01, 0x00, 0x10, 0x07, 0x00, 0xff},
                 &smlOBISW,
                 &_powerMeterTotal}, // OBIS-Kennzahl für momentane Wirkleistung Gesamt
                {{0x01, 0x00, 0x24, 0x07, 0x00, 0xff},
                 &smlOBISW,
                 &_powerMeter1Power}, // OBIS-Kennzahl für momentane Wirkleistung in Phase L1
                {{0x01, 0x00, 0x38, 0x07, 0x00, 0xff},
                 &smlOBISW,
                 &_powerMeter2Power}, // OBIS-Kennzahl für momentane Wirkleistung in Phase L2
                {{0x01, 0x00, 0x4c, 0x07, 0x00, 0xff},
                 &smlOBISW,
                 &_powerMeter3Power}, // OBIS-Kennzahl für momentane Wirkleistung in Phase L3
                {{0x01, 0x00, 0x01, 0x08, 0x00, 0xff}, &smlOBISWh, &_powerMeterImport},
                {{0x01, 0x00, 0x02, 0x08, 0x00, 0xff}, &smlOBISWh, &_powerMeterExport}};

            double readVal = 0;
            unsigned char c;

            for (int i = 0; i < payload.length(); ++i) {
                c                            = payload[i];
                sml_states_t smlCurrentState = smlState(c);

                switch (smlCurrentState) {
                    case SML_LISTEND:
                        for (auto& handler : smlHandlerList) {
                            if (smlOBISCheck(handler.OBIS)) {
                                handler.Fn(readVal);
                                *handler.Arg = readVal;
                            }
                        }
                        break;
                    case SML_FINAL:
                        if (std::isfinite(_powerMeterTotal)) {
                            pmCfg.powerSum = _powerMeterTotal;
                            updated |= fieldBit(Powermeter_DataField::PowerSum);
                        }
                        if (std::isfinite(_powerMeter1Power)) {
                            pmCfg.powerL1 = _powerMeter1Power;
                            updated |= fieldBit(Powermeter_DataField::PowerL1);
                        }
                        if (std::isfinite(_powerMeter2Power)) {
                            pmCfg.powerL2 = _powerMeter2Power;
                            updated |= fieldBit(Powermeter_DataField::PowerL2);
                        }
                        if (std::isfinite(_powerMeter3Power)) {
                            pmCfg.powerL3 = _powerMeter3Power;
                            updated |= fieldBit(Powermeter_DataField::PowerL3);
                        }
                        if (std::isfinite(_powerMeterImport)) {
                            pmCfg.consum = _powerMeterImport / 1000.0f; // Wh -> kWh
                            updated |= fieldBit(Powermeter_DataField::EnergyImport);
                        }
                        if (std::isfinite(_powerMeterExport)) {
                            pmCfg.deliver = _powerMeterExport / 1000.0f; // Wh -> kWh
                            updated |= fieldBit(Powermeter_DataField::EnergyExport);
                        }
                        break;
                    default:
                        break;
                }
            }
            break;
        }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER_HTTP*/

        case Powermeter_Type::NONE:
        default: {
            pmCfg.powerSum = 0.6f;
            pmCfg.powerL1  = 0.1f;
            pmCfg.powerL2  = 0.2f;
            pmCfg.powerL3  = 0.3f;
            pmCfg.consum   = 1.0f;
            pmCfg.deliver  = 22.0f;
            break;
        }
    }

    if (0 != updated) {
        this->acceptResult(pmCfg, updated);
        return true;
    }

    return false;
}

bool Powermeter::parseStringToFloat(const std::string& strIn, float& floatOut) {
    const char* begin = strIn.c_str();
    char* endPtr      = nullptr;

    errno             = 0;
    const float value = std::strtof(begin, &endPtr);

    if (endPtr == begin) // nichts konvertiert
        return false;
    if (errno == ERANGE) // Überlauf/Unterlauf
        return false;
    if (!std::isfinite(value)) // inf/nan
        return false;

    // Nur Whitespace am Ende erlauben (z. B. "12.5\n"), sonst Müll -> ablehnen
    while (*endPtr != '\0') {
        if (!std::isspace(static_cast<unsigned char>(*endPtr)))
            return false;
        ++endPtr;
    }

    floatOut = value;
    return true;
}

bool Powermeter::parsePayloadToFloat(const PowermeterCfg& pmCfg, const std::string& topic, const std::string& payload,
                                     float& out) {
    if (this->parseStringToFloat(payload, out))
        return true;
    if (this->cfg->debug)
        Log.info(DebugPrint::Function::Powermeter, "cfg %u: topic %s ignored, payload: %s invalid or out of range",
                 pmCfg.id, topic.c_str(), payload.c_str());
    return false;
}

bool Powermeter::parseResultValue(PowermeterCfg& pmCfg, const std::string& topic, const std::string& payload) {
    float value     = 0.0f;
    uint8_t updated = 0;

    switch (pmCfg.type) {

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_MQTT) && defined(ENABLE_MQTT)
        case Powermeter_Type::Shelly_3EM_mqtt: {
            Log.error(DebugPrint::Function::Powermeter, "XXXXXXX %d", pmCfg.id);
            if (mqttHelper::matchTopic(pmCfg.url + "/emeter/0/power", topic.c_str())) {
                if (!parsePayloadToFloat(pmCfg, topic, payload, value))
                    return false;
                pmCfg.powerL1 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL1);
                pmCfg.powerSum = pmCfg.powerL1 + pmCfg.powerL2 + pmCfg.powerL3;
                if (std::isfinite(pmCfg.powerSum))
                    updated |= fieldBit(Powermeter_DataField::PowerSum);
            }
            if (mqttHelper::matchTopic(pmCfg.url + "/emeter/1/power", topic.c_str())) {
                if (!parsePayloadToFloat(pmCfg, topic, payload, value))
                    return false;
                pmCfg.powerL2 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL2);
                pmCfg.powerSum = pmCfg.powerL1 + pmCfg.powerL2 + pmCfg.powerL3;
                if (std::isfinite(pmCfg.powerSum))
                    updated |= fieldBit(Powermeter_DataField::PowerSum);
            }
            if (mqttHelper::matchTopic(pmCfg.url + "/emeter/2/power", topic.c_str())) {
                if (!parsePayloadToFloat(pmCfg, topic, payload, value))
                    return false;
                pmCfg.powerL3 = value;
                updated |= fieldBit(Powermeter_DataField::PowerL3);
                pmCfg.powerSum = pmCfg.powerL1 + pmCfg.powerL2 + pmCfg.powerL3;
                if (std::isfinite(pmCfg.powerSum))
                    updated |= fieldBit(Powermeter_DataField::PowerSum);
            }
            if (mqttHelper::matchTopic(pmCfg.url + "/emeter/0/total", topic.c_str())) {
                if (!parsePayloadToFloat(pmCfg, topic, payload, value))
                    return false;
                pmCfg.values["W1c"] = value;
                const auto w1c      = pmCfg.getValue<float>("W1c");
                const auto w2c      = pmCfg.getValue<float>("W2c");
                const auto w3c      = pmCfg.getValue<float>("W3c");
                if (w1c && w2c && w3c) {
                    const float wc = *w1c + *w2c + *w3c;
                    pmCfg.consum   = wc / 1000.0f;
                    if (std::isfinite(pmCfg.consum))
                        updated |= fieldBit(Powermeter_DataField::EnergyImport);
                }
            }
            if (mqttHelper::matchTopic(pmCfg.url + "/emeter/0/total_returned", topic.c_str())) {
                if (!parsePayloadToFloat(pmCfg, topic, payload, value))
                    return false;
                pmCfg.values["W1d"] = value;
                const auto w1d      = pmCfg.getValue<float>("W1d");
                const auto w2d      = pmCfg.getValue<float>("W2d");
                const auto w3d      = pmCfg.getValue<float>("W3d");
                if (w1d && w2d && w3d) {
                    const float wd = *w1d + *w2d + *w3d;
                    pmCfg.deliver  = wd / 1000.0f;
                    if (std::isfinite(pmCfg.deliver))
                        updated |= fieldBit(Powermeter_DataField::EnergyExport);
                }
            }
            if (mqttHelper::matchTopic(pmCfg.url + "/emeter/1/total", topic.c_str())) {
                if (!parsePayloadToFloat(pmCfg, topic, payload, value))
                    return false;
                pmCfg.values["W2c"] = value;
                const auto w1c      = pmCfg.getValue<float>("W1c");
                const auto w2c      = pmCfg.getValue<float>("W2c");
                const auto w3c      = pmCfg.getValue<float>("W3c");
                if (w1c && w2c && w3c) {
                    const float wc = *w1c + *w2c + *w3c;
                    pmCfg.consum   = wc / 1000.0f;
                    if (std::isfinite(pmCfg.consum))
                        updated |= fieldBit(Powermeter_DataField::EnergyImport);
                }
            }
            if (mqttHelper::matchTopic(pmCfg.url + "/emeter/1/total_returned", topic.c_str())) {
                if (!parsePayloadToFloat(pmCfg, topic, payload, value))
                    return false;
                pmCfg.values["W2d"] = value;
                const auto w1d      = pmCfg.getValue<float>("W1d");
                const auto w2d      = pmCfg.getValue<float>("W2d");
                const auto w3d      = pmCfg.getValue<float>("W3d");
                if (w1d && w2d && w3d) {
                    const float wd = *w1d + *w2d + *w3d;
                    pmCfg.deliver  = wd / 1000.0f;
                    if (std::isfinite(pmCfg.deliver))
                        updated |= fieldBit(Powermeter_DataField::EnergyExport);
                }
            }
            if (mqttHelper::matchTopic(pmCfg.url + "/emeter/2/total", topic.c_str())) {
                if (!parsePayloadToFloat(pmCfg, topic, payload, value))
                    return false;
                pmCfg.values["W3c"] = value;
                const auto w1c      = pmCfg.getValue<float>("W1c");
                const auto w2c      = pmCfg.getValue<float>("W2c");
                const auto w3c      = pmCfg.getValue<float>("W3c");
                if (w1c && w2c && w3c) {
                    const float wc = *w1c + *w2c + *w3c;
                    pmCfg.consum   = wc / 1000.0f;
                    if (std::isfinite(pmCfg.consum))
                        updated |= fieldBit(Powermeter_DataField::EnergyImport);
                }
            }
            if (mqttHelper::matchTopic(pmCfg.url + "/emeter/2/total_returned", topic.c_str())) {
                if (!parsePayloadToFloat(pmCfg, topic, payload, value))
                    return false;
                pmCfg.values["W3d"] = value;
                const auto w1d      = pmCfg.getValue<float>("W1d");
                const auto w2d      = pmCfg.getValue<float>("W2d");
                const auto w3d      = pmCfg.getValue<float>("W3d");
                if (w1d && w2d && w3d) {
                    const float wd = *w1d + *w2d + *w3d;
                    pmCfg.deliver  = wd / 1000.0f;
                    if (std::isfinite(pmCfg.deliver))
                        updated |= fieldBit(Powermeter_DataField::EnergyExport);
                }
            }
            break;
        }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_MQTT*/

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_MQTT) && defined(ENABLE_MQTT)
        case Powermeter_Type::Userdefined_mqtt: {
        #warning "TODO: Userdefined_mqtt - untested"
        #warning "TODO: Userdefined_mqtt - parsen"
            // if (mqttHelper::matchTopic(pmCfg.getValue("topicSum"), topic.c_str())) {
            //     pmCfg.powerSum = std::stof(payload);
            // }
            // if (mqttHelper::matchTopic(pmCfg.getValue("topicL1"), topic.c_str())) {
            //     pmCfg.powerL1 = std::stof(payload);
            // }
            // if (mqttHelper::matchTopic(pmCfg.getValue("topicL2"), topic.c_str())) {
            //     pmCfg.powerL2 = std::stof(payload);
            // }
            // if (mqttHelper::matchTopic(pmCfg.getValue("topicL3"), topic.c_str())) {
            //     pmCfg.powerL3 = std::stof(payload);
            // }
            // if (mqttHelper::matchTopic(pmCfg.getValue("topicEc"), topic.c_str())) {
            //     pmCfg.consum = std::stof(payload);
            // }
            // if (mqttHelper::matchTopic(pmCfg.getValue("topicEd"), topic.c_str())) {
            //     pmCfg.deliver = std::stof(payload);
            // }
            break;
        }
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_USERDEFINED_MQTT*/

        case Powermeter_Type::NONE:
        default: {
            pmCfg.powerSum = 0.6f;
            pmCfg.powerL1  = 0.1f;
            pmCfg.powerL2  = 0.2f;
            pmCfg.powerL3  = 0.3f;
            pmCfg.consum   = 1.0f;
            pmCfg.deliver  = 33.0f;
            break;
        }
    }

    if (updated != 0) {
        this->acceptResult(pmCfg, updated);
        return true;
    }

    return false;
}

bool Powermeter::parseResult(PowermeterCfg& pmCfg, const std::string& topic, const std::string& payload) {
    if (this->cfg->debug) {
        Log.debug(DebugPrint::Function::Powermeter, this->toHex(payload, 16).c_str());
    }

    #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_MQTT) && defined(ENABLE_MQTT)
    if (!topic.empty() && pmCfg.type == Powermeter_Type::Shelly_3EM_mqtt)
        return parseResultValue(pmCfg, topic, payload);
    #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_MQTT*/

    // Json
    if (payloadIsJson(payload)) {
        size_t neededMemory = payload.length() * 2;
        DeserializationError error;
        if (psramFound()) {
            // PSRAM-Pfad
            if (ESP.getFreePsram() >= neededMemory) {
                PSRAMAllocator allocator;
                std::unique_ptr<JsonDocument> doc = std::make_unique<JsonDocument>(&allocator);
                error                             = deserializeJson(*doc, payload);
                if (error) {
                    Log.error(DebugPrint::Function::Powermeter, "loop: cfg: %d error: request deserializeJson: %s",
                              pmCfg.id, error.c_str());
                    // Request -> Timeout
                    return false;
                }
    #if defined(ENABLE_PLUGIN_POWERMETER_DIAGNOSTICS)
                if (this->cfg->debug) {
                    Log.debug(DebugPrint::Function::Powermeter, "loop: cfg: %d PSRAM payload: %s", pmCfg.id,
                              payload.c_str());
                }
    #endif /*ENABLE_PLUGIN_POWERMETER_DIAGNOSTICS*/
                return parseResultJson(pmCfg, *doc);
            } else {
                Log.error(DebugPrint::Function::Powermeter, "loop: cfg: %d - No PSRAM memory: required: %d", pmCfg.id,
                          neededMemory);
                // Request -> Timeout
                return false;
            }
        } else {
            // Fallback: normaler Heap
            if (ESP.getMaxAllocHeap() >= neededMemory) {
                std::unique_ptr<JsonDocument> doc = std::make_unique<JsonDocument>();
                error                             = deserializeJson(*doc, payload);
                if (error) {
                    Log.error(DebugPrint::Function::Powermeter, "loop: cfg: %d error: request deserializeJson: %s (%s)",
                              pmCfg.id, error.c_str(), payload.c_str());
                    // Request -> Timeout
                    return false;
                }
    #if defined(ENABLE_PLUGIN_POWERMETER_DIAGNOSTICS)
                if (this->cfg->debug) {
                    Log.debug(DebugPrint::Function::Powermeter, "loop: cfg: %d HEAP payload: %s", pmCfg.id,
                              payload.c_str());
                }
    #endif /*ENABLE_PLUGIN_POWERMETER_DIAGNOSTICS*/
                return parseResultJson(pmCfg, *doc);
            } else {
                Log.error(DebugPrint::Function::Powermeter, "loop: cfg: %d - No HEAP memory: required: %d", pmCfg.id,
                          neededMemory);
                // Request -> Timeout
                return false;
            }
        }
        return false;
    }

    // The remaining implemented MQTT parsers expect JSON.
    if (!topic.empty())
        return false;

    // Sml
    if (payloadIsSml(payload)) {
        return parseResultSml(pmCfg, payload);
    }

    // value
    return parseResultValue(pmCfg, topic, payload);
}

    // xxxxx
    #if defined(ENABLE_MQTT)
bool Powermeter::onMqttMessage(const std::string& topic, const std::string& payload) {
    if (!this->isInitialized || !this->cfg->enabled) {
        return false;
    }

    bool topicHasTargetReached = false;

    this->forEachCfg([this, topic, payload, &topicHasTargetReached](PowermeterCfg& cfg) {
        if (!cfg.enabled) {
            if (this->cfg->debug) {
                Log.verbose(DebugPrint::Function::Powermeter, "pm: cfg %u: topic %s ignored, cfg is disabled", cfg.id,
                            topic.c_str());
            }
            return true; // continue forEachCfg
        }

        if (cfg.url.empty()) {
            if (this->cfg->debug) {
                Log.verbose(DebugPrint::Function::Powermeter, "pm: cfg %u: topic %s ignored, url is empty", cfg.id,
                            topic.c_str());
            }
            return true; // continue forEachCfg
        }

        #ifdef ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_MQTT
        if (cfg.type == Powermeter_Type::Shelly_3EM_mqtt) {
            #if defined(ENABLE_PLUGIN_POWERMETER_DIAGNOSTICS)
            if (this->cfg->debug) {
                Log.verbose(DebugPrint::Function::Powermeter, "pm: cfg %u: topic %s cfg pm is (mqtt) Shelly 3EM",
                            cfg.id, topic.c_str());
            }

            if (cfg.url.empty()) {
                Log.error(DebugPrint::Function::Powermeter, "cfg %u: topic %s ignored, cfg url is empty", cfg.id,
                          topic.c_str());
                return true; // continue forEachCfg
            }
            #endif /*ENABLE_PLUGIN_POWERMETER_DIAGNOSTICS*/

            if (!mqttHelper::matchTopic(cfg.url + "/#", topic.c_str())) {
                return true; // continue forEachCfg
            }

            #if defined(ENABLE_PLUGIN_POWERMETER_DIAGNOSTICS)
            if (this->cfg->debug) {
                Log.debug(DebugPrint::Function::Powermeter, "pm: cfg %u: topic %s does match", cfg.id, topic.c_str());
            }
            if (this->cfg->debug) {
                Log.debug(DebugPrint::Function::Powermeter, "pm: cfg %u: topic %s accepted, try to decode payload: %s",
                          cfg.id, topic.c_str(), payload.c_str());
            }
            #endif /*ENABLE_PLUGIN_POWERMETER_DIAGNOSTICS*/

            if (payload.empty()) {
                if (this->cfg->debug) {
                    Log.error(DebugPrint::Function::Powermeter, "cfg %u: topic %s ignored, payload is empty", cfg.id,
                              topic.c_str());
                }
                return true; // continue forEachCfg
            }
            topicHasTargetReached = parseResult(cfg, topic, payload);
        }
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_MQTT*/

        #ifdef ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_MQTT
        if (cfg.type == Powermeter_Type::Shelly_Pro_3EM_mqtt) {
            if (this->cfg->debug) {
                Log.verbose(DebugPrint::Function::Powermeter, "pm: cfg %u: topic %s cfg pm is (mqtt) Shelly Pro 3EM",
                            cfg.id, topic.c_str());
            }

            if (!mqttHelper::matchTopic(cfg.url + "/status/em:0", topic) &&
                !mqttHelper::matchTopic(cfg.url + "/status/emdata:0", topic)) {
                return true; // continue forEachCfg
            }
            if (this->cfg->debug) {
                Log.debug(DebugPrint::Function::Powermeter, "pm: cfg %u: topic %s does match", cfg.id, topic.c_str());
            }

            if (payload.empty()) {
                if (this->cfg->debug) {
                    Log.error(DebugPrint::Function::Powermeter, "cfg %u: topic %s ignored, payload is empty", cfg.id,
                              topic.c_str());
                }
                return true; // continue forEachCfg
            }

            topicHasTargetReached = parseResult(cfg, topic, payload);
        }
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_MQTT*/

        #ifdef ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_AHOYSCRIPT_MQTT
        if (cfg.type == Powermeter_Type::Shelly_Pro_3EM_ahoyscript_mqtt) {
            if (this->cfg->debug) {
                Log.verbose(DebugPrint::Function::Powermeter,
                            "pm: cfg %u: topic %s cfg pm is (mqtt) Shelly Pro 3EM Ahoy-Script", cfg.id, topic.c_str());
            }

            if (!mqttHelper::matchTopic(cfg.url + "/ahoy", topic)) {
                return true; // continue forEachCfg
            }
            if (this->cfg->debug) {
                Log.debug(DebugPrint::Function::Powermeter, "pm: cfg %u: topic %s does match", cfg.id, topic.c_str());
            }

            if (payload.empty()) {
                if (this->cfg->debug) {
                    Log.error(DebugPrint::Function::Powermeter, "cfg %u: topic %s ignored, payload is empty", cfg.id,
                              topic.c_str());
                }
                return true; // continue forEachCfg
            }

            topicHasTargetReached = parseResult(cfg, topic, payload);
        }
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_AHOYSCRIPT_MQTT*/

        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TC_MQTT)
        if (cfg.type == Powermeter_Type::Tasmota_Ottelo_Tc_mqtt) {
            if (this->cfg->debug) {
                Log.verbose(DebugPrint::Function::Powermeter,
                            "pm: cfg %u: topic %s cfg pm is (mqtt) Tasmota Otello TinyC", cfg.id, topic.c_str());
            }

            if (
                // !mqttHelper::matchTopic(cfg.url + "/status/em:0", topic) &&
                !mqttHelper::matchTopic(cfg.url + "/SENSOR", topic)) {
                return true; // continue forEachCfg
            }
            if (this->cfg->debug) {
                Log.debug(DebugPrint::Function::Powermeter, "pm: cfg %u: topic %s does match", cfg.id, topic.c_str());
            }

            if (payload.empty()) {
                if (this->cfg->debug) {
                    Log.error(DebugPrint::Function::Powermeter, "cfg %u: topic %s ignored, payload is empty", cfg.id,
                              topic.c_str());
                }
                return true; // continue forEachCfg
            }

            topicHasTargetReached = parseResult(cfg, topic, payload);
        }
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TC_MQTT*/

        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_MQTT_USER)
        if (cfg.type == Powermeter_Type::mqtt_User) {
            if (this->cfg->debug) {
                Log.verbose(DebugPrint::Function::Powermeter, "pm: cfg %u: topic %s cfg pm is (mqtt) User", cfg.id,
                            topic.c_str());
            }

            if (!mqttHelper::matchTopic(cfg.url, topic)) {
                return true; // continue forEachCfg
            }
            if (this->cfg->debug) {
                Log.debug(DebugPrint::Function::Powermeter, "pm: cfg %u: topic %s does match", cfg.id, topic.c_str());
            }

            if (payload.empty()) {
                if (this->cfg->debug) {
                    Log.error(DebugPrint::Function::Powermeter, "cfg %u: topic %s ignored, payload is empty", cfg.id,
                              topic.c_str());
                }
                return true; // continue forEachCfg
            }

            topicHasTargetReached = parseResult(cfg, topic, payload);

            //// ->
            //             if ((payload.front() == '{' && payload.back() == '}') || (payload.front() == '[' &&
            //             payload.back() == ']')) {
            //                 JsonDocument doc;
            //                 DeserializationError error = deserializeJson(doc, payload);

            //                 if (capacity > freeHeapBlock) {
            //                     Log.error(DebugPrint::Function::Powermeter, "loop: cfg: %d - Request memory:
            //                     required: %d, max allocatable block: %d", cfg.id, capacity, freeHeapBlock); cfg.state
            //                     = Powermeter_State::FAILED; cfg.wait = 2; cfg.errorState++; return true; // continue
            //                     forEachCfg
            //                 }

            //                 std::unique_ptr<DynamicJsonDocument> doc =
            //                 std::make_unique<DynamicJsonDocument>(capacity); DeserializationError error =
            //                 deserializeJson(*doc, payload);

            //                 if (error) {
            //                     Log.error(DebugPrint::Function::Powermeter, "loop: cfg: %d error: request
            //                     deserializeJson: %s", cfg.id, error.c_str());
            // //                    cfg.state = Powermeter_State::FAILED;
            // //                    cfg.wait = 1;
            // //                    cfg.errorState++;
            //                     return true; // continue forEachCfg
            //                 }

            //                 cfg.powerSum = evaluateJsonExpression(doc, cfg.jsonPathPowerSum);
            //                 cfg.powerL1 = evaluateJsonExpression(doc, cfg.jsonPathPowerL1);
            //                 cfg.powerL2 = evaluateJsonExpression(doc, cfg.jsonPathPowerL2);
            //                 cfg.powerL3 = evaluateJsonExpression(doc, cfg.jsonPathPowerL3);
            //                 cfg.consum = evaluateJsonExpression(doc, cfg.jsonPathConsum);
            //                 cfg.deliver = evaluateJsonExpression(doc, cfg.jsonPathDeliver);

            //                 doc.clear();

            //                 Data.set(SubscriptionTopic::makePowermeter(cfg.id, Powermeter_DataField::PowerSum),
            //                 cfg.powerSum, DataRegistry::DefaultTtlPowermeter);
            //                 Data.set(SubscriptionTopic::makePowermeter(cfg.id, Powermeter_DataField::PowerL1),
            //                 cfg.powerL1, DataRegistry::DefaultTtlPowermeter);
            //                 Data.set(SubscriptionTopic::makePowermeter(cfg.id, Powermeter_DataField::PowerL2),
            //                 cfg.powerL2, DataRegistry::DefaultTtlPowermeter);
            //                 Data.set(SubscriptionTopic::makePowermeter(cfg.id, Powermeter_DataField::PowerL3),
            //                 cfg.powerL3, DataRegistry::DefaultTtlPowermeter);
            //                 Data.set(SubscriptionTopic::makePowermeter(cfg.id, Powermeter_DataField::EnergyImport),
            //                 cfg.consum, DataManagement::DataPoint::Infinity);
            //                 Data.set(SubscriptionTopic::makePowermeter(cfg.id, Powermeter_DataField::EnergyExport),
            //                 cfg.deliver, DataManagement::DataPoint::Infinity);

            //                 this->newData = true;

            //                 Log.debug(DebugPrint::Function::Powermeter, "pm: cfg %u: topic %s accepted, payload: %s
            //                 accepted, P=%.1fW, P1=%.1fW, P2=%.1fW, P3=%.1f, Wc=%.3fkWh, Wd=%.3fkWh", cfg.id,
            //                 topic.c_str(), payload.c_str(), cfg.powerSum, cfg.powerL1, cfg.powerL2, cfg.powerL3,
            //                 cfg.consum, cfg.deliver);

            //                 #if defined(ENABLE_MQTT)
            //                     this->sendData(&cfg);
            //                 #endif /*ENABLE_MQTT*/
            //             } else {
            //                 if (topic == cfg.jsonPathPowerSum)
            //                     handlePowerPayload(topic, payload, cfg, Phase::Sum);
            //                 if (topic == cfg.jsonPathPowerL1)
            //                     handlePowerPayload(topic, payload, cfg, Phase::L1);
            //                 if (topic == cfg.jsonPathPowerL2)
            //                     handlePowerPayload(topic, payload, cfg, Phase::L2);
            //                 if (topic == cfg.jsonPathPowerL3)
            //                     handlePowerPayload(topic, payload, cfg, Phase::L3);

            //                 handleEnergyTopic(topic, payload, cfg.jsonPathConsum, this->sumConsum, cfg.consum, "Wc",
            //                 cfg); handleEnergyTopic(topic, payload, cfg.jsonPathDeliver, this->sumDeliver,
            //                 cfg.deliver, "Wd", cfg);
            //            }

            //             topicHasTargetReached = true;
        }
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_MQTT_USER*/

        #ifdef ENABLE_PLUGIN_POWERMETER_TYPE_MQTT_USER_JSON
        if (cfg.type == Powermeter_Type::mqtt_User_Json) {
            if (this->cfg->debug) {
                Log.verbose(DebugPrint::Function::Powermeter, "pm: cfg %u: topic %s cfg pm is (mqtt) User Json", cfg.id,
                            topic.c_str());
            }

            if (!mqttHelper::matchTopic(cfg.jsonPathPowerSum, topic) &&
                !mqttHelper::matchTopic(cfg.jsonPathPowerL1, topic) &&
                !mqttHelper::matchTopic(cfg.jsonPathPowerL2, topic) &&
                !mqttHelper::matchTopic(cfg.jsonPathPowerL3, topic) &&
                !mqttHelper::matchTopic(cfg.jsonPathConsum, topic) &&
                !mqttHelper::matchTopic(cfg.jsonPathDeliver, topic)) {
                return true; // continue forEachCfg
            }
            if (this->cfg->debug) {
                Log.debug(DebugPrint::Function::Powermeter, "pm: cfg %u: topic %s does match", cfg.id, topic.c_str());
            }

            if (payload.empty()) {
                if (this->cfg->debug) {
                    Log.error(DebugPrint::Function::Powermeter, "cfg %u: topic %s ignored, payload is empty", cfg.id,
                              topic.c_str());
                }
                return true; // continue forEachCfg
            }

            topicHasTargetReached = parseResult(cfg, topic, payload);
        }
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_MQTT_USER_JSON*/

        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_MQTT)
        if (cfg.type == Powermeter_Type::Tasmota_mqtt) {
            if (this->cfg->debug) {
                Log.verbose(DebugPrint::Function::Powermeter, "pm: cfg %u: topic %s cfg pm is (mqtt) Tasmota Json",
                            cfg.id, topic.c_str());
            }

            if (!mqttHelper::matchTopic(cfg.url + "/SENSOR", topic.c_str())) {
                // if (!mqttHelper::matchTopic(cfg.url, topic)) {
                return true; // continue forEachCfg
            }
            if (this->cfg->debug) {
                Log.debug(DebugPrint::Function::Powermeter, "pm: cfg %u: topic %s does match", cfg.id, topic.c_str());
            }

            if (payload.empty()) {
                if (this->cfg->debug) {
                    Log.error(DebugPrint::Function::Powermeter, "cfg %u: topic %s ignored, payload is empty", cfg.id,
                              topic.c_str());
                }
                return true; // continue forEachCfg
            }

            topicHasTargetReached = parseResult(cfg, topic, payload);
        }
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_MQTT*/

        if (topicHasTargetReached)
            return false; // stop forEach

        return true; // continue forEachCfg
    });

    return topicHasTargetReached;
}
    #endif /*ENABLE_MQTT*/

void Powermeter::acceptResult(PowermeterCfg& pmCfg, uint8_t updated) {
    if (updated & fieldBit(Powermeter_DataField::PowerSum))
        Data.set(SubscriptionTopic::makePowermeter(pmCfg.id, Powermeter_DataField::PowerSum), pmCfg.powerSum,
                 DataRegistry::DefaultTtlPowermeter);

    #if defined(ENABLE_PLUGIN_POWERMETER_DIAGNOSTICS)
    Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d parseDoc powerSum: %.3f", pmCfg.id, pmCfg.powerSum);
    #endif /*ENABLE_PLUGIN_POWERMETER_DIAGNOSTICS*/

    if (updated & fieldBit(Powermeter_DataField::PowerL1))
        Data.set(SubscriptionTopic::makePowermeter(pmCfg.id, Powermeter_DataField::PowerL1), pmCfg.powerL1,
                 DataRegistry::DefaultTtlPowermeter);

    #if defined(ENABLE_PLUGIN_POWERMETER_DIAGNOSTICS)
    Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d parseDoc powerL1: %.3f", pmCfg.id, pmCfg.powerL1);
    #endif /*ENABLE_PLUGIN_POWERMETER_DIAGNOSTICS*/

    if (updated & fieldBit(Powermeter_DataField::PowerL2))
        Data.set(SubscriptionTopic::makePowermeter(pmCfg.id, Powermeter_DataField::PowerL2), pmCfg.powerL2,
                 DataRegistry::DefaultTtlPowermeter);

    #if defined(ENABLE_PLUGIN_POWERMETER_DIAGNOSTICS)
    Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d parseDoc powerL2: %.3f", pmCfg.id, pmCfg.powerL2);
    #endif /*ENABLE_PLUGIN_POWERMETER_DIAGNOSTICS*/

    if (updated & fieldBit(Powermeter_DataField::PowerL3))
        Data.set(SubscriptionTopic::makePowermeter(pmCfg.id, Powermeter_DataField::PowerL3), pmCfg.powerL3,
                 DataRegistry::DefaultTtlPowermeter);

    #if defined(ENABLE_PLUGIN_POWERMETER_DIAGNOSTICS)
    Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d parseDoc powerL3: %.3f", pmCfg.id, pmCfg.powerL3);
    #endif /*ENABLE_PLUGIN_POWERMETER_DIAGNOSTICS*/

    if (updated & fieldBit(Powermeter_DataField::EnergyImport))
        Data.set(SubscriptionTopic::makePowermeter(pmCfg.id, Powermeter_DataField::EnergyImport), pmCfg.consum,
                 DataManagement::DataPoint::Infinity);

    #if defined(ENABLE_PLUGIN_POWERMETER_DIAGNOSTICS)
    Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d parseDoc consum: %.3f", pmCfg.id, pmCfg.consum);
    #endif /*ENABLE_PLUGIN_POWERMETER_DIAGNOSTICS*/

    if (updated & fieldBit(Powermeter_DataField::EnergyExport))
        Data.set(SubscriptionTopic::makePowermeter(pmCfg.id, Powermeter_DataField::EnergyExport), pmCfg.deliver,
                 DataManagement::DataPoint::Infinity);

    #if defined(ENABLE_PLUGIN_POWERMETER_DIAGNOSTICS)
    Log.info(DebugPrint::Function::Powermeter, "loop: cfg: %d parseDoc deliver: %.3f", pmCfg.id, pmCfg.deliver);
    #endif /*ENABLE_PLUGIN_POWERMETER_DIAGNOSTICS*/

    this->newData = true;

    // Log.debug(DebugPrint::Function::Powermeter, "acceptResult(): cfg %u: topic %s accepted, payload: %s accepted,
    // P=%.1fW, P1=%.1fW, P2=%.1fW, P3=%.1f, Wc=%.3fkWh, Wd=%.3fkWh", pmCfg.id, topic.c_str(), payload.c_str(),
    // pmCfg.powerSum, pmCfg.powerL1, pmCfg.powerL2, pmCfg.powerL3, pmCfg.consum, pmCfg.deliver);

    #if defined(ENABLE_MQTT)
    this->sendData(&pmCfg);
    #endif /*ENABLE_MQTT*/

    if (pmCfg.state == Powermeter_State::DO_NOTHING || pmCfg.nextState == Powermeter_State::DO_NOTHING)
        return;
    pmCfg.nextState = Powermeter_State::OK;
    pmCfg.nextExec  = NoWaitTime;
}

    #if defined(ENABLE_MQTT)
void Powermeter::sendData(PowermeterCfg* pmCfg) {
    if (this->cfg->mqttSendData) {
        if (this->mqttSendDataAsJSON) {
            txTopic = "pm/" + std::to_string(pmCfg->id) + "/state";
            JsonDocument jsonDoc;
            jsonDoc["P"]            = ah::to_string_prec(pmCfg->powerSum, 1).c_str();
            jsonDoc["P1"]           = ah::to_string_prec(pmCfg->powerL1, 1).c_str();
            jsonDoc["P2"]           = ah::to_string_prec(pmCfg->powerL2, 1).c_str();
            jsonDoc["P3"]           = ah::to_string_prec(pmCfg->powerL3, 1).c_str();
            jsonDoc["Wc"]           = ah::to_string_prec(pmCfg->consum, 3).c_str();
            jsonDoc["Wd"]           = ah::to_string_prec(pmCfg->deliver, 3).c_str();
            char payloadBuffer[256] = {0};
            const size_t written    = serializeJson(jsonDoc, payloadBuffer, sizeof(payloadBuffer));
            txPayload.assign(payloadBuffer, written);
            this->mqtt->publish(txTopic.c_str(), txPayload.c_str(), false);

            Log.debug(DebugPrint::Function::Powermeter, "sendData(): cfg %u: state (json) sent.", pmCfg->id);
        } else {
            txTopic = "pm/" + std::to_string(pmCfg->id) + "/P";
            snprintf(this->val.data(), this->val.size(), "%.1f", pmCfg->powerSum);
            this->mqtt->publish(txTopic.c_str(), this->val.data(), false);

            txTopic = "pm/" + std::to_string(pmCfg->id) + "/P1";
            snprintf(this->val.data(), this->val.size(), "%.1f", pmCfg->powerL1);
            this->mqtt->publish(txTopic.c_str(), this->val.data(), false);

            txTopic = "pm/" + std::to_string(pmCfg->id) + "/P2";
            snprintf(this->val.data(), this->val.size(), "%.1f", pmCfg->powerL2);
            this->mqtt->publish(txTopic.c_str(), this->val.data(), false);

            txTopic = "pm/" + std::to_string(pmCfg->id) + "/P3";
            snprintf(this->val.data(), this->val.size(), "%.1f", pmCfg->powerL3);
            this->mqtt->publish(txTopic.c_str(), this->val.data(), false);

            txTopic = "pm/" + std::to_string(pmCfg->id) + "/Wc";
            snprintf(this->val.data(), this->val.size(), "%.3f", pmCfg->consum);
            this->mqtt->publish(txTopic.c_str(), this->val.data(), false);

            txTopic = "pm/" + std::to_string(pmCfg->id) + "/Wd";
            snprintf(this->val.data(), this->val.size(), "%.3f", pmCfg->deliver);
            this->mqtt->publish(txTopic.c_str(), this->val.data(), false);

            Log.debug(DebugPrint::Function::Powermeter, "sendData(): cfg %u: state sent.", pmCfg->id);
        }
    }
}
    #endif /*ENABLE_MQTT*/

#endif /*ENABLE_PLUGIN_POWERMETER*/
