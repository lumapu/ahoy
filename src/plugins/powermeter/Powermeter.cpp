//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_POWERMETER)

#include "Powermeter.hpp"

Powermeter::Powermeter(IApp *app, HmSystem *sys, HttpClientHelper* httpHelper, NewDataCb newDataCb)
    : Component("Powermeter")
    , app {app}
    , sys {sys}

    , cfg {nullptr}

    , mqttTopic {}
    , mqttSendData {true}
#warning("TODO: mqttSendData default = false wenn Settings programmiert");
    , mqttSendDataAsJSON {false}
    , mqtt {nullptr}

    , isInitialized {false}

    , previousTsp {millis()}

    , httpHelper {httpHelper}

    , newData {false}
    , newDataCb {newDataCb}
{}

void Powermeter::setup(SettingPowermeter *cfg, const std::string mqttBaseTopic, bool mqttSendDataAsJSON, PubMqtt *mqtt) {
    this->cfg = cfg;
    this->mqttTopic = mqttBaseTopic;
    this->mqttSendDataAsJSON = mqttSendDataAsJSON;
    this->mqtt = mqtt;

    if(this->mqtt->isConnected())
        this->onMqttConnect();

    this->isInitialized = true;
}

void Powermeter::loop() {
    this->cleanDeferredCfgDeletes();

    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip when not initialized and not enabled

    if ((millis() - this->previousTsp) <= 1000)
        return;  // skip when it is to fast
    this->previousTsp = millis();

    if (this->cfg->debug)
        Log.debug(DebugPrint::Function::Powermeter, "pm: loop");

    this->loopThroughCfgs([this](PowermeterCfg* cfg) {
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

        uint8_t cfgId = cfg->id;
        uint8_t cfgGeneration = cfg->generation;
        switch (cfg->type) {
            #if defined(PM_TYPE_SHELLY)
                case PowermeterCfg::PowermeterType::Shelly:
                    httpHelper->add(String(cfg->url), "", [this, cfgId, cfgGeneration](int returnCode, String payload) {
                        PowermeterCfg* cfg = findCfgById(cfgId);
                        if (!cfg || (cfg->generation != cfgGeneration)) {
                            Log.warn("pm: cfg %d not found", cfgId);
                            return;
                        }

                        if (returnCode == HTTP_CODE_OK) {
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
                                cfg->powerSum = evaluateJsonExpression(doc, cfg->jsonPathPowerSum);
                                cfg->powerL1 = evaluateJsonExpression(doc, cfg->jsonPathPowerL1);
                                cfg->powerL2 = evaluateJsonExpression(doc, cfg->jsonPathPowerL2);
                                cfg->powerL3 = evaluateJsonExpression(doc, cfg->jsonPathPowerL3);
                                cfg->consum = evaluateJsonExpression(doc, cfg->jsonPathConsum);
                                cfg->deliver = evaluateJsonExpression(doc, cfg->jsonPathDeliver);

                                cfg->setPower(cfg->powerSum, PowermeterCfg::TargetType::Sum);
                                cfg->setPower(cfg->powerL1, PowermeterCfg::TargetType::L1);
                                cfg->setPower(cfg->powerL2, PowermeterCfg::TargetType::L2);
                                cfg->setPower(cfg->powerL3, PowermeterCfg::TargetType::L3);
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
                case PowermeterCfg::PowermeterType::Tasmota:
                    break;
            #endif
            #if defined(PM_TYPE_HICHI)
                case PowermeterCfg::PowermeterType::Hichi:
                    break;
            #endif
            #if defined(PM_TYPE_TIBBER)
                /*  Anscheinend nutzt bei mir Tibber auch diese Freq.
                    862.75 MHz - keine Verbindung
                    863.00 MHz - geht (standard) jedoch hat Tibber dann Probleme... => 4 & 5 Balken
                    863.25 MHz - geht (ohne Tibber Probleme) => 3 & 4 Balken
                */
                case PowermeterCfg::PowermeterType::Tibber:
                    if (cfg->refresh < 3) cfg->refresh = 3;

                    httpHelper->add(String(cfg->url), "", [this, cfgId, cfgGeneration](int returnCode, String payload) {
                        PowermeterCfg* cfg = findCfgById(cfgId);
                        if (!cfg || (cfg->generation != cfgGeneration)) {
                            Log.warn("pm: cfg not found", cfgId);
                            return;
                        }

                        if (returnCode == HTTP_CODE_OK) {
//                            sml_states_t currentState;
                            float _powerMeterTotal = 0.0;
                            float _powerMeter1Power = 0.0;
                            float _powerMeter2Power = 0.0;
                            float _powerMeter3Power = 0.0;
                            float _powerMeterImport = 0.0;
                            float _powerMeterExport = 0.0;

                            const std::list<OBISHandler> smlHandlerList{
                                {{0x01, 0x00, 0x10, 0x07, 0x00, 0xff}, &smlOBISW, &_powerMeterTotal},   // total - OBIS-Kennzahl für momentane Gesamtwirkleistung
                                {{0x01, 0x00, 0x24, 0x07, 0x00, 0xff}, &smlOBISW, &_powerMeter1Power},  // OBIS-Kennzahl für momentane Wirkleistung in Phase L1
                                {{0x01, 0x00, 0x38, 0x07, 0x00, 0xff}, &smlOBISW, &_powerMeter2Power},  // OBIS-Kennzahl für momentane Wirkleistung in Phase L2
                                {{0x01, 0x00, 0x4c, 0x07, 0x00, 0xff}, &smlOBISW, &_powerMeter3Power},  // OBIS-Kennzahl für momentane Wirkleistung in Phase L3
                                {{0x01, 0x00, 0x01, 0x08, 0x00, 0xff}, &smlOBISWh, &_powerMeterImport},
                                {{0x01, 0x00, 0x02, 0x08, 0x00, 0xff}, &smlOBISWh, &_powerMeterExport}
                            };

                            double readVal = 0;
                            unsigned char c;

                            for (int i = 0; i < payload.length(); ++i) {
                                c = payload[i];
                                sml_states_t smlCurrentState = smlState(c);

                                switch (smlCurrentState) {
                                    case SML_LISTEND:
                                        for (auto &handler : smlHandlerList) {
                                            if (smlOBISCheck(handler.OBIS)) {
                                                handler.Fn(readVal);
                                                *handler.Arg = readVal;
                                            }
                                        }
                                        break;
                                    case SML_FINAL:
                                        cfg->powerSum = _powerMeterTotal;
                                        cfg->powerL1 = _powerMeter1Power;
                                        cfg->powerL2 = _powerMeter2Power;
                                        cfg->powerL3 = _powerMeter3Power;

                                        cfg->setPower(cfg->powerSum, PowermeterCfg::TargetType::Sum);
                                        cfg->setPower(cfg->powerL1, PowermeterCfg::TargetType::L1);
                                        cfg->setPower(cfg->powerL2, PowermeterCfg::TargetType::L2);
                                        cfg->setPower(cfg->powerL3, PowermeterCfg::TargetType::L3);
                                        this->newData = true;

    //                            if (mCfg->debug) {
    //                                Log.info("power: %.1f", power);
    //                            }

    //                            if (mCfg->log_over_mqtt) {
    //                                mMqtt->publish(String("zero/state/groups/" + String(grp->id) + "/powermeter/P").c_str(), String(ah::round1(power)).c_str(), false);
    //                            }
                                        break;
                                }
                            }
                        } else {
                            (cfg->error <= 250) ? cfg->error += 2 : cfg->error = 250;
    // TODO: Errorhandling
                            Log.error("pm: loop: cfg: %d error: HTTPrequest: %d", cfg->id, returnCode);
                        }
                    });

                    break;
            #endif
            #if defined(PM_TYPE_SHRDZM)
                case PowermeterCfg::PowermeterType::Shrdzm:
    //
                    break;
            #endif
                case PowermeterCfg::PowermeterType::None:
                default:
                    break;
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

void Powermeter::cleanDeferredCfgDeletes() {
    uint32_t now = millis();

    while (!deferredCfgDeletes.empty()) {
        auto& front = deferredCfgDeletes.front();

        if ((int32_t)(now - front.second) >= 0) {  // correct even with millis() overflow
            Log.debug(DebugPrint::Function::Powermeter, "pm: cleanDeferredCfgDeletes: delete cfg: %d, gen: %d", front.first->id, static_cast<uint8_t>(front.first->generation));
            deferredCfgDeletes.pop();
        } else
            break;
    }
}

uint8_t Powermeter::getNumberOfCfgs() {
    return static_cast<uint8_t>(this->cfgs.size());
}

uint8_t Powermeter::getNextId() {
    uint8_t id = 0;

    // check for gaps
    for(;id < this->cfgs.size(); id++) {
        if(nullptr == findCfgById(id))
            return id;
    }

    return static_cast<uint8_t>(id + 1); // next id must be size of cfgs + 1
}

PowermeterCfg* Powermeter::addCfg(std::unique_ptr<PowermeterCfg> cfg) {
    PowermeterCfg* retval = nullptr;

    Log.debug(DebugPrint::Function::Powermeter, "pm: addCfg: id: %d", cfg->id);

    this->cfgs.push_back(std::move(cfg));
    retval = this->cfgs.back().get();

    return retval;
}

bool Powermeter::replaceCfg(std::unique_ptr<PowermeterCfg> newCfg) {
    bool retval = false;
    auto it = std::find_if(cfgs.begin(), cfgs.end(), [&newCfg](const auto& cit) { return cit->id == newCfg->id; });

    if(it != cfgs.end()) {
        newCfg->generation = it->get()->generation + 1;

        PowermeterCfg* old = it->release();

        *it = std::move(newCfg);
        retval = true;

        this->deferredCfgDeletes.emplace(std::move(old), millis() + DeferedDeleteTimeout);
    }

    return retval;
}

bool Powermeter::removeCfg(PowermeterCfg* cfg) {
    bool retval = false;
    auto it = std::find_if(cfgs.begin(), cfgs.end(), [cfg](const auto& cit) { return cit->id == cfg->id; });

    if(it != cfgs.end()) {
        PowermeterCfg* old = it->release();

        it = this->cfgs.erase(it);
        retval = true;

        this->deferredCfgDeletes.emplace(std::move(old), millis() + DeferedDeleteTimeout);
    }

    return retval;
}

PowermeterCfg* Powermeter::findCfgById(uint8_t id) {
    auto it = std::find_if(cfgs.begin(), cfgs.end(), [id](const auto& cit) { return cit->id == id; });
    return (it != cfgs.end()) ? it->get() : nullptr;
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

    #if defined(PM_TYPE_MQTT)
        this->loopThroughCfgs([this](PowermeterCfg* cfg) {
            if (!cfg->enabled)
                return true;

            if (cfg->type != PowermeterCfg::PowermeterType::Mqtt)
                return true;

            if (!strcmp(cfg->url, ""))
                return true;

            this->mqtt->subscribeExtern(String(cfg->url).c_str(), PubMqtt::QOS_2);

            return true;
        });
    #endif /*PM_TYPE_MQTT*/

    return;
}

bool Powermeter::onMqttMessage(const std::string& topic, const std::string& payload) {
    if (!this->isInitialized)
        return false;

    bool topicHasTargetReached = false;

    #if defined(PM_TYPE_MQTT)
        this->loopThroughCfgs([this, topic, payload, &topicHasTargetReached](PowermeterCfg* cfg) {

            if (!cfg->enabled) {
                if (this->cfg->debug) {
                    Log.info("pm: cfg %u: topic %s ignored, cfg is disabled", cfg->id, topic.c_str());
                }
                return true; // continue loopThroughCfgs
            }

            if (cfg->type != PowermeterCfg::PowermeterType::Mqtt) {
                if (this->cfg->debug) {
                    Log.info("pm: cfg %u: topic %s ignored, cfg pm is not mqtt", cfg->id, topic.c_str());
                }
                return true; // continue loopThroughCfgs
            }

            if (!strcmp(cfg->url, "")) {
                if (this->cfg->debug) {
                    Log.info("pm: cfg %u: topic %s ignored, cfg url is empty", cfg->id, topic.c_str());
                }
                return true; // continue loopThroughCfgs
            }

            if (!mqttHelper::matchTopic(cfg->url, topic)) {
                if (this->cfg->debug) {
                    Log.info("pm: cfg %u: topic %s ignored, topic %s does not match", cfg->id, topic.c_str(), cfg->url);
                }
                return true; // continue loopThroughCfgs
            }

            String sPayload = String(payload.c_str());
            String txTopic;
            String txPayload;

            if (this->cfg->debug) {
                Log.info("pm: cfg %u: topic %s accepted, try to decode payload: %s", cfg->id, topic.c_str(), sPayload.c_str());
            }

            if (sPayload.startsWith("{") && sPayload.endsWith("}") || sPayload.startsWith("[") && sPayload.endsWith("]"))
            {
// TODO: deserializeJson liefert NoMemory
// TODO: 2048 vergrößert auf 3072 weil beim Shelly ab und an NoMemory kam
//                        DynamicJsonDocument doc(payload.length() + 256);
                DynamicJsonDocument doc(3072);
                DeserializationError error = deserializeJson(doc, sPayload);

                if (error) {
                    (cfg->error <= 250) ? cfg->error += 2 : cfg->error = 250;
// TODO: Errorhandling
                    Log.error("pm: cfg %u: topic %s payload %s error, deserializeJson: %s failed.", cfg->id, topic.c_str(), sPayload.c_str(), cfg->id, error.c_str());
                } else {
                    (cfg->error > 0) ? cfg->error-- : cfg->error = 0;
// TODO: Errorhandling
                    cfg->powerSum = evaluateJsonExpression(doc, cfg->jsonPathPowerSum);
                    cfg->powerL1 = evaluateJsonExpression(doc, cfg->jsonPathPowerL1);
                    cfg->powerL2 = evaluateJsonExpression(doc, cfg->jsonPathPowerL2);
                    cfg->powerL3 = evaluateJsonExpression(doc, cfg->jsonPathPowerL3);

                    cfg->setPower(cfg->powerSum, PowermeterCfg::TargetType::Sum);
                    cfg->setPower(cfg->powerL1, PowermeterCfg::TargetType::L1);
                    cfg->setPower(cfg->powerL2, PowermeterCfg::TargetType::L2);
                    cfg->setPower(cfg->powerL3, PowermeterCfg::TargetType::L3);

                    cfg->consum = evaluateJsonExpression(doc, cfg->jsonPathConsum);
                    cfg->deliver = evaluateJsonExpression(doc, cfg->jsonPathDeliver);
                    this->newData = true;

                    if (this->cfg->debug) {
                        Log.info("pm: cfg %u: topic %s accepted, payload: %s accepted, P=%.1fW, P1=%.1fW, P2=%.1fW, P3=%.1f, Wc=%.3fkWh, Wd=%.3fkWh", cfg->id, topic.c_str(), sPayload.c_str(), cfg->powerSum, cfg->powerL1, cfg->powerL2, cfg->powerL3, cfg->consum, cfg->deliver);
                    }

                    if (this->mqttSendData) {
                        if (this->mqttSendDataAsJSON) {
                            txTopic = String("pm/") + String(cfg->id) + String("/state");
                            DynamicJsonHandler json;
                            json.addProperty("P", String(cfg->powerSum, 1));
                            json.addProperty("P1", String(cfg->powerL1, 1));
                            json.addProperty("P2", String(cfg->powerL2, 1));
                            json.addProperty("P3", String(cfg->powerL3, 1));
                            json.addProperty("Wc", String(cfg->consum, 3));
                            json.addProperty("Wd", String(cfg->deliver, 3));
                            txPayload = json.toString();
                            this->mqtt->publish(txTopic.c_str(), txPayload.c_str(), false);
                            if (this->cfg->debug) {
                                Log.info("pm: cfg %u: state (json) sent.", cfg->id);
                            }
                        } else {
                            txTopic = String("pm/") + String(cfg->id) + String("/P");
                            this->mqtt->publish(txTopic.c_str(), String(cfg->powerSum, 1).c_str(), false);
                            txTopic = String("pm/") + String(cfg->id) + String("/P1");
                            this->mqtt->publish(txTopic.c_str(), String(cfg->powerL1, 1).c_str(), false);
                            txTopic = String("pm/") + String(cfg->id) + String("/P2");
                            this->mqtt->publish(txTopic.c_str(), String(cfg->powerL2, 1).c_str(), false);
                            txTopic = String("pm/") + String(cfg->id) + String("/P3");
                            this->mqtt->publish(txTopic.c_str(), String(cfg->powerL3, 1).c_str(), false);
                            txTopic = String("pm/") + String(cfg->id) + String("/Wc");
                            this->mqtt->publish(txTopic.c_str(), String(cfg->consum, 3).c_str(), false);
                            txTopic = String("pm/") + String(cfg->id) + String("/Wd");
                            this->mqtt->publish(txTopic.c_str(), String(cfg->deliver, 3).c_str(), false);
                            if (this->cfg->debug) {
                                Log.info("pm: cfg %u: state sent.", cfg->id);
                            }
                        }
                    }
                }
            } else {
                if (strcmp(topic.c_str(), cfg->jsonPathPowerSum) == 0) {
                    cfg->powerSum = sPayload.toFloat();
                    cfg->setPower(cfg->powerSum, PowermeterCfg::TargetType::Sum);
                    this->newData = true;

                    if (this->cfg->debug) {
                        Log.info("pm: cfg %u: topic %s accepted, payload: %s accepted, P=%.1fW", cfg->id, topic.c_str(), sPayload.c_str(), cfg->powerSum);
                    }

                    if (this->mqttSendData) {
                        if (this->mqttSendDataAsJSON) {
                            txTopic = String("pm/") + String(cfg->id) + String("/state");
                            DynamicJsonHandler json;
                            json.addProperty("P", String(cfg->powerSum, 1));
                            txPayload = json.toString();
                            this->mqtt->publish(txTopic.c_str(), txPayload.c_str(), false);
                            if (this->cfg->debug) {
                                Log.info("pm: cfg %u: state (json) sent.", cfg->id);
                            }
                        } else {
                            txTopic = String("pm/") + String(cfg->id) + String("/P");
                            this->mqtt->publish(txTopic.c_str(), String(cfg->powerSum, 1).c_str(), false);
                            if (this->cfg->debug) {
                                Log.info("pm: cfg %u: state sent.", cfg->id);
                            }
                        }
                    }
                }
                if (strcmp(topic.c_str(), cfg->jsonPathPowerL1) == 0) {
                    cfg->powerL1 = sPayload.toFloat();
                    cfg->setPower(cfg->powerL1, PowermeterCfg::TargetType::L1);
                    if (!strcmp(cfg->jsonPathPowerSum, "")) {
                        cfg->powerSum = cfg->powerL1 + cfg->powerL2 + cfg->powerL3;
                        cfg->setPower(cfg->powerSum, PowermeterCfg::TargetType::Sum);
                    }
                    this->newData = true;

                    if (this->cfg->debug) {
                        Log.info("pm: cfg %u: topic %s accepted, payload: %s accepted, P1=%.1fW", cfg->id, topic.c_str(), sPayload.c_str(), cfg->powerL1);
                    }

                    if (this->mqttSendData) {
                        if (this->mqttSendDataAsJSON) {
                            txTopic = String("pm/") + String(cfg->id) + String("/state");
                            DynamicJsonHandler json;
                            json.addProperty("P1", String(cfg->powerL1, 1));
                            txPayload = json.toString();
                            this->mqtt->publish(txTopic.c_str(), txPayload.c_str(), false);
                            if (this->cfg->debug) {
                                Log.info("pm: cfg %u: state (json) sent.", cfg->id);
                            }
                        } else {
                            txTopic = String("pm/") + String(cfg->id) + String("/P1");
                            this->mqtt->publish(txTopic.c_str(), String(cfg->powerL1, 1).c_str(), false);
                            if (this->cfg->debug) {
                                Log.info("pm: cfg %u: state sent.", cfg->id);
                            }
                        }
                    }
                }
                if (strcmp(topic.c_str(), cfg->jsonPathPowerL2) == 0) {
                    cfg->powerL2 = sPayload.toFloat();
                    cfg->setPower(cfg->powerL2, PowermeterCfg::TargetType::L2);
                    if (!strcmp(cfg->jsonPathPowerSum, "")) {
                        cfg->powerSum = cfg->powerL1 + cfg->powerL2 + cfg->powerL3;
                        cfg->setPower(cfg->powerSum, PowermeterCfg::TargetType::Sum);
                    }
                    this->newData = true;

                    if (this->cfg->debug) {
                        Log.info("pm: cfg %u: topic %s accepted, payload: %s accepted, P2=%.1fW", cfg->id, topic.c_str(), sPayload.c_str(), cfg->powerL2);
                    }

                    if (this->mqttSendData) {
                        if (this->mqttSendDataAsJSON) {
                            txTopic = String("pm/") + String(cfg->id) + String("/state");
                            DynamicJsonHandler json;
                            json.addProperty("P2", String(cfg->powerL2, 1));
                            txPayload = json.toString();
                            this->mqtt->publish(txTopic.c_str(), txPayload.c_str(), false);
                            if (this->cfg->debug) {
                                Log.info("pm: cfg %u: state (json) sent.", cfg->id);
                            }
                        } else {
                            txTopic = String("pm/") + String(cfg->id) + String("/P2");
                            this->mqtt->publish(txTopic.c_str(), String(cfg->powerL2, 1).c_str(), false);
                            if (this->cfg->debug) {
                                Log.info("pm: cfg %u: state sent.", cfg->id);
                            }
                        }
                    }
                }
                if (strcmp(topic.c_str(), cfg->jsonPathPowerL3) == 0) {
                    cfg->powerL3 = sPayload.toFloat();
                    cfg->setPower(cfg->powerL3, PowermeterCfg::TargetType::L3);
                    if (!strcmp(cfg->jsonPathPowerSum, "")) {
                        cfg->powerSum = cfg->powerL1 + cfg->powerL2 + cfg->powerL3;
                        cfg->setPower(cfg->powerSum, PowermeterCfg::TargetType::Sum);
                    }
                    this->newData = true;

                    if (this->cfg->debug) {
                        Log.info("pm: cfg %u: topic %s accepted, payload: %s accepted, P3=%.1fW", cfg->id, topic.c_str(), sPayload.c_str(), cfg->powerL3);
                    }

                    if (this->mqttSendData) {
                        if (this->mqttSendDataAsJSON) {
                            txTopic = String("pm/") + String(cfg->id) + String("/state");
                            DynamicJsonHandler json;
                            json.addProperty("P3", String(cfg->powerL3, 1));
                            txPayload = json.toString();
                            this->mqtt->publish(txTopic.c_str(), txPayload.c_str(), false);
                            if (this->cfg->debug) {
                                Log.info("pm: cfg %u: state (json) sent.", cfg->id);
                            }
                        } else {
                            txTopic = String("pm/") + String(cfg->id) + String("/P3");
                            this->mqtt->publish(txTopic.c_str(), String(cfg->powerL3, 1).c_str(), false);
                            if (this->cfg->debug) {
                                Log.info("pm: cfg %u: state sent.", cfg->id);
                            }
                        }
                    }
                }
                if(mqttHelper::matchTopic(cfg->jsonPathConsum, topic)) {
                    String key = mqttHelper::extractPlusPart(cfg->jsonPathConsum, topic);
                    this->sumConsum[key] = sPayload.toFloat();
                    cfg->consum = 0;
                    for (auto& pair : this->sumConsum) {
                        cfg->consum += (pair.second / 1000);
                    }
                    this->newData = true;

                    if (this->cfg->debug) {
                        Log.info("pm: cfg %u: topic %s accepted, payload: %s accepted, Wc=%.3fkWh", cfg->id, topic.c_str(), sPayload.c_str(), cfg->consum);
                    }

                    if (this->mqttSendData) {
                        if (this->mqttSendDataAsJSON) {
                            txTopic = String("pm/") + String(cfg->id) + String("/state");
                            DynamicJsonHandler json;
                            json.addProperty("Wc", String(cfg->consum, 3));
                            txPayload = json.toString();
                            this->mqtt->publish(txTopic.c_str(), txPayload.c_str(), false);
                            if (this->cfg->debug) {
                                Log.info("pm: cfg %u: state (json) sent.", cfg->id);
                            }
                        } else {
                            txTopic = String("pm/") + String(cfg->id) + String("/Wc");
                            this->mqtt->publish(txTopic.c_str(), String(cfg->consum, 3).c_str(), false);
                            if (this->cfg->debug) {
                                Log.info("pm: cfg %u: state sent.", cfg->id);
                            }
                        }
                    }
                }
                if(mqttHelper::matchTopic(cfg->jsonPathDeliver, topic)) {
                    String key = mqttHelper::extractPlusPart(cfg->jsonPathConsum, topic);
                    this->sumDeliver[key] = sPayload.toFloat();
                    cfg->deliver = 0;
                    for (auto& pair : this->sumDeliver) {
                        cfg->deliver += (pair.second / 1000);
                    }
                    this->newData = true;

                    if (this->cfg->debug) {
                        Log.info("pm: cfg %u: topic %s accepted, payload: %s accepted, Wd=%.3fkWh", cfg->id, topic.c_str(), sPayload.c_str(), cfg->deliver);
                    }

                    if (this->mqttSendData) {
                        if (this->mqttSendDataAsJSON) {
                            txTopic = String("pm/") + String(cfg->id) + String("/state");
                            DynamicJsonHandler json;
                            json.addProperty("Wd", String(cfg->deliver, 3));
                            txPayload = json.toString();
                            this->mqtt->publish(txTopic.c_str(), txPayload.c_str(), false);
                            if (this->cfg->debug) {
                                Log.info("pm: cfg %u: state (json) sent.", cfg->id);
                            }
                        } else {
                            txTopic = String("pm/") + String(cfg->id) + String("/Wd");
                            this->mqtt->publish(txTopic.c_str(), String(cfg->deliver, 3).c_str(), false);
                            if (this->cfg->debug) {
                                Log.info("pm: cfg %u: state sent.", cfg->id);
                            }
                        }
                    }
                }
           }

            topicHasTargetReached = true;

            return true;
        });
    #endif /*PM_TYPE_MQTT*/

    return topicHasTargetReached;
}

bool Powermeter::onMqttMessage(const char* topic, const uint8_t* payload, size_t len) {
    if (!this->isInitialized)
        return false;

    bool topicHasTargetReached = false;

    #if defined(PM_TYPE_MQTT)
        this->loopThroughCfgs([this, topic, payload, len, &topicHasTargetReached](PowermeterCfg* cfg) {

            if (!cfg->enabled)
                return true; // continue loopThroughCfgs

            if (cfg->type != PowermeterCfg::PowermeterType::Mqtt)
                return true; // continue loopThroughCfgs

            if (!strcmp(cfg->url, ""))
                return true; // continue loopThroughCfgs

            if(!mqttHelper::matchTopic(cfg->url, topic))
                return true; // continue loopThroughCfgs

            String sPayload = String((const char*)payload).substring(0, len);

            if (this->cfg->debug)
                Log.info("pm: mqtt powermeter val: %s", sPayload.c_str());

            if (sPayload.startsWith("{") && sPayload.endsWith("}") || sPayload.startsWith("[") && sPayload.endsWith("]"))
            {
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
                    cfg->powerSum = evaluateJsonExpression(doc, cfg->jsonPathPowerSum);
                    cfg->powerL1 = evaluateJsonExpression(doc, cfg->jsonPathPowerL1);
                    cfg->powerL2 = evaluateJsonExpression(doc, cfg->jsonPathPowerL2);
                    cfg->powerL3 = evaluateJsonExpression(doc, cfg->jsonPathPowerL3);

                    cfg->setPower(cfg->powerSum, PowermeterCfg::TargetType::Sum);
                    cfg->setPower(cfg->powerL1, PowermeterCfg::TargetType::L1);
                    cfg->setPower(cfg->powerL2, PowermeterCfg::TargetType::L2);
                    cfg->setPower(cfg->powerL3, PowermeterCfg::TargetType::L3);

                    cfg->consum = evaluateJsonExpression(doc, cfg->jsonPathConsum);
                    cfg->deliver = evaluateJsonExpression(doc, cfg->jsonPathDeliver);
                    this->newData = true;
                }
            } else {
                if (strcmp(topic, cfg->jsonPathPowerSum) == 0) {
                    cfg->powerSum = sPayload.toFloat();
                    cfg->setPower(cfg->powerSum, PowermeterCfg::TargetType::Sum);
                    this->newData = true;
                }
                if (strcmp(topic, cfg->jsonPathPowerL1) == 0) {
                    cfg->powerL1 = sPayload.toFloat();
                    cfg->setPower(cfg->powerL1, PowermeterCfg::TargetType::L1);
                    if (!strcmp(cfg->jsonPathPowerSum, "")) {
                        cfg->powerSum = cfg->powerL1 + cfg->powerL2 + cfg->powerL3;
                        cfg->setPower(cfg->powerSum, PowermeterCfg::TargetType::Sum);
                    }
                    this->newData = true;
                }
                if (strcmp(topic, cfg->jsonPathPowerL2) == 0) {
                    cfg->powerL2 = sPayload.toFloat();
                    cfg->setPower(cfg->powerL2, PowermeterCfg::TargetType::L2);
                    if (!strcmp(cfg->jsonPathPowerSum, "")) {
                        cfg->powerSum = cfg->powerL1 + cfg->powerL2 + cfg->powerL3;
                        cfg->setPower(cfg->powerSum, PowermeterCfg::TargetType::Sum);
                    }
                    this->newData = true;
                }
                if (strcmp(topic, cfg->jsonPathPowerL3) == 0) {
                    cfg->powerL3 = sPayload.toFloat();
                    cfg->setPower(cfg->powerL3, PowermeterCfg::TargetType::L3);
                    if (!strcmp(cfg->jsonPathPowerSum, "")) {
                        cfg->powerSum = cfg->powerL1 + cfg->powerL2 + cfg->powerL3;
                        cfg->setPower(cfg->powerSum, PowermeterCfg::TargetType::Sum);
                    }
                    this->newData = true;
                }
                if(mqttHelper::matchTopic(cfg->jsonPathConsum, topic)) {
                    String key = mqttHelper::extractPlusPart(cfg->jsonPathConsum, topic);
                    this->sumConsum[key] = sPayload.toFloat();
                    cfg->consum = 0;
                    for (auto& pair : this->sumConsum) {
                        cfg->consum += (pair.second / 1000);
                    }
                    this->newData = true;
                }
                if(mqttHelper::matchTopic(cfg->jsonPathDeliver, topic)) {
                    String key = mqttHelper::extractPlusPart(cfg->jsonPathConsum, topic);
                    this->sumDeliver[key] = sPayload.toFloat();
                    cfg->deliver = 0;
                    for (auto& pair : this->sumDeliver) {
                        cfg->deliver += (pair.second / 1000);
                    }
                    this->newData = true;
                }
            }

//            // MQTT - Powermeter
//            Log.info("ze: mqtt powermeter %.1f", power);
//            if (mCfg->debug) {
//                if (mMqtt->isConnected()) {
//                    mMqtt->publish(String("zero/state/groups/" + String(grp->id) + "/powermeter/P").c_str(), String(ah::round1(power)).c_str(), false);
//                }
//            }

            topicHasTargetReached = true;

            return true;
        });
    #endif /*PM_TYPE_MQTT*/

    return topicHasTargetReached;
}

#endif /* #if defined(PLUGIN_POWERMETER) */
