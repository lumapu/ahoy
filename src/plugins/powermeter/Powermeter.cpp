//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_POWERMETER) && defined(ENABLE_MQTT)

#include "Powermeter.hpp"

Powermeter::Powermeter(IApp *app, HmSystem *sys, HttpClientHelper* httpHelper, NewDataCb newDataCb)
    : Component(Type::Powermeter)
    , app {app}
    , sys {sys}

    , cfg {nullptr}

    , mqttTopic {}
    , mqttSendData {true}
#warning("TODO: mqttSendData default = false wenn Settings programmiert");
    , mqttSendDataAsJSON {false}
    , mqtt {nullptr}

    , isInitialized {false}

    , previousTsp {0}

    , httpHelper {httpHelper}

    , newData {false}
    , newDataCb {newDataCb}

    , val {}
    , txTopic {}
    , txPayload {}
    , networkConnected {false}
{}

void Powermeter::setup(SettingPowermeter *cfg, const std::string mqttBaseTopic, bool mqttSendDataAsJSON, PubMqtt *mqtt) {
    this->cfg = cfg;
    this->mqttTopic = mqttBaseTopic;
    this->mqttSendDataAsJSON = mqttSendDataAsJSON;
    this->mqtt = mqtt;

    this->mqtt->subscribe("pm/ctrl/#", PubMqtt::QOS_2);

    loopThroughCfgs([this](PowermeterCfg* cfg) {
        if (cfg->type == PowermeterCfg::PowermeterType::Mqtt) {
            if(!cfg->url.empty()) {
                this->mqtt->subscribeExtern(cfg->url, PubMqtt::QOS_2);
            }
        }

        return true; // continue loop over cfgs
    });

    this->isInitialized = true;
}

void Powermeter::loop() {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip when not initialized or not enabled

    this->cleanDeferredCfgDeletes();

    if (millis() < this->previousTsp)
        return;  // skip when it is to fast

    this->previousTsp = millis() + 1000;

    if (this->cfg->debug)
        Log.debug(DebugPrint::Function::Powermeter, "pm: loop");

    if(!this->networkConnected)
        return; // skip when no network connection

    this->loopThroughCfgs([this](PowermeterCfg* cfg) {
        if (!cfg->enabled)
            return true; // skip cfg

        if (millis() < cfg->previousTsp)
            return true; // skip cfg

        cfg->previousTsp = millis() + ((uint32_t)cfg->refresh * 1000);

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
                    httpHelper->add(cfg->url, "", [this, cfgId, cfgGeneration](int returnCode, std::string payload) {
                        PowermeterCfg* cfg = findCfgById(cfgId);
                        if (!cfg || (cfg->generation != cfgGeneration)) {
                            Log.warn("pm: cfg %d not found", cfgId);
                            return;
                        }

                        if (returnCode == HTTP_CODE_OK) {
    // TODO: deserializeJson liefert NoMemory
    // TODO: 2048 vergrößert auf 3072 weil beim Shelly ab und an NoMemory kam
    //                        DynamicJsonDocument doc(payload.length() + 256);
                            std::unique_ptr<DynamicJsonDocument> doc = std::make_unique<DynamicJsonDocument>(3072);
                            DeserializationError error = deserializeJson(*doc, payload);

                            if (error) {
                                (cfg->error <= 250) ? cfg->error += 2 : cfg->error = 250;
    // TODO: Errorhandling
                                Log.error("pm: loop: cfg: %d error: deserializeJson: %s", cfg->id, error.c_str());
                            } else {
                                (cfg->error > 0) ? cfg->error-- : cfg->error = 0;
    // TODO: Errorhandling
                                cfg->powerSum = evaluateJsonExpression(*doc, cfg->jsonPathPowerSum);
                                cfg->powerL1 = evaluateJsonExpression(*doc, cfg->jsonPathPowerL1);
                                cfg->powerL2 = evaluateJsonExpression(*doc, cfg->jsonPathPowerL2);
                                cfg->powerL3 = evaluateJsonExpression(*doc, cfg->jsonPathPowerL3);
                                cfg->consum = evaluateJsonExpression(*doc, cfg->jsonPathConsum);
                                cfg->deliver = evaluateJsonExpression(*doc, cfg->jsonPathDeliver);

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

                    httpHelper->add(cfg->url, "", [this, cfgId, cfgGeneration](int returnCode, std::string payload) {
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
                                        cfg->consum = _powerMeterImport / 1000.0f; // Wh -> kWh
                                        cfg->deliver = _powerMeterExport / 1000.0f; // Wh -> kWh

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
    // TODO: vor Aktivierung den Pointerfehler wegen zu kurzer Lebensdauer beheben.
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

    if (retval->type == PowermeterCfg::PowermeterType::Mqtt) {
        if(!retval->url.empty()) {
            //this->mqtt->subscribeExtern(retval->url, PubMqtt::QOS_2);
        }
    }

    return retval;
}

bool Powermeter::replaceCfg(std::unique_ptr<PowermeterCfg> newCfg) {
    bool retval = false;
    auto it = std::find_if(cfgs.begin(), cfgs.end(), [&newCfg](const auto& cit) { return cit->id == newCfg->id; });

    if(it != cfgs.end()) {
        newCfg->generation = it->get()->generation + 1;

        PowermeterCfg* old = it->release();
        if(!old->url.empty())
            this->mqtt->unsubscribeExtern(old->url);

        if (newCfg->type == PowermeterCfg::PowermeterType::Mqtt) {
            if(!newCfg->url.empty())
                this->mqtt->subscribeExtern(newCfg->url, PubMqtt::QOS_2);
        }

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
        if(!old->url.empty())
            this->mqtt->unsubscribeExtern(old->url);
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

void Powermeter::onNetworkConnectionChanged(bool connected) {
    this->networkConnected = connected;
}

bool Powermeter::onMqttMessage(const std::string& topic, const std::string& payload) {
    if (!this->isInitialized)
        return false;

    bool topicHasTargetReached = false;

    #if defined(PM_TYPE_MQTT)
        this->loopThroughCfgs([this, topic, payload, &topicHasTargetReached](PowermeterCfg* cfg) {

            if (cfg == nullptr) {
                Log.info("pm: cfg ?: topic %s ignored, cfg is nullptr", topic.c_str());
                return true; // continue loopThroughCfgs
            }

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

            if (cfg->url.empty()) {
                if (this->cfg->debug) {
                    Log.info("pm: cfg %u: topic %s ignored, cfg url is empty", cfg->id, topic.c_str());
                }
                return true; // continue loopThroughCfgs
            }

            if (!mqttHelper::matchTopic(cfg->url, topic)) {
                if (this->cfg->debug) {
                    Log.info("pm: cfg %u: topic %s ignored, topic %s does not match", cfg->id, topic.c_str(), cfg->url.c_str());
                }
                return true; // continue loopThroughCfgs
            }

//            std::string txTopic;
//            std::string txPayload;

            if (this->cfg->debug) {
                Log.info("pm: cfg %u: topic %s accepted, try to decode payload: %s", cfg->id, topic.c_str(), payload.c_str());
            }

            if(payload.empty()) {
                if (this->cfg->debug) {
                    Log.info("pm: cfg %u: topic %s ignored, payload is empty", cfg->id, topic.c_str());
                }
                return true; // continue loopThroughCfgs
            }

            if ((payload.front() == '{' && payload.back() == '}') || (payload.front() == '[' && payload.back() == ']')) {
// TODO: deserializeJson liefert NoMemory
// TODO: 2048 vergrößert auf 3072 weil beim Shelly ab und an NoMemory kam
//                        DynamicJsonDocument doc(payload.length() + 256);
                DynamicJsonDocument doc(3072);
                DeserializationError error = deserializeJson(doc, payload);

                if (error) {
                    (cfg->error <= 250) ? cfg->error += 2 : cfg->error = 250;
// TODO: Errorhandling
                    Log.error("pm: cfg %u: topic %s payload %s error, deserializeJson: %s failed.", cfg->id, topic.c_str(), payload.c_str(), cfg->id, error.c_str());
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
                        Log.info("pm: cfg %u: topic %s accepted, payload: %s accepted, P=%.1fW, P1=%.1fW, P2=%.1fW, P3=%.1f, Wc=%.3fkWh, Wd=%.3fkWh", cfg->id, topic.c_str(), payload.c_str(), cfg->powerSum, cfg->powerL1, cfg->powerL2, cfg->powerL3, cfg->consum, cfg->deliver);
                    }

                    if (this->mqttSendData) {
                        if (this->mqttSendDataAsJSON) {
                            txTopic = "pm/" + std::to_string(cfg->id) + "/state";
                            DynamicJsonHandler json;
                            json.addProperty("P", ah::to_string_prec(cfg->powerSum, 1));
                            json.addProperty("P1", ah::to_string_prec(cfg->powerL1, 1));
                            json.addProperty("P2", ah::to_string_prec(cfg->powerL2, 1));
                            json.addProperty("P3", ah::to_string_prec(cfg->powerL3, 1));
                            json.addProperty("Wc", ah::to_string_prec(cfg->consum, 3));
                            json.addProperty("Wd", ah::to_string_prec(cfg->deliver, 3));
                            txPayload = json.toString().c_str();
                            this->mqtt->publish(txTopic.c_str(), txPayload.c_str(), false);
                            if (this->cfg->debug) {
                                Log.info("pm: cfg %u: state (json) sent.", cfg->id);
                            }
                        } else {
                            txTopic = "pm/" + std::to_string(cfg->id) + "/P";
//                            this->mqtt->publish(txTopic.c_str(), String(cfg->powerSum, 1).c_str(), false);
                            snprintf(this->val.data(), this->val.size(), "%.1f", cfg->powerSum);
                            this->mqtt->publish(txTopic.c_str(), this->val.data(), false);
// TODO:
                            txTopic = "pm/" + std::to_string(cfg->id) + "/P1";
//                            this->mqtt->publish(txTopic.c_str(), String(cfg->powerL1, 1).c_str(), false);
                            snprintf(this->val.data(), this->val.size(), "%.1f", cfg->powerL1);
                            this->mqtt->publish(txTopic.c_str(), this->val.data(), false);
// TODO:
                            txTopic = "pm/" + std::to_string(cfg->id) + "/P2";
//                            this->mqtt->publish(txTopic.c_str(), String(cfg->powerL2, 1).c_str(), false);
                            snprintf(this->val.data(), this->val.size(), "%.1f", cfg->powerL2);
                            this->mqtt->publish(txTopic.c_str(), this->val.data(), false);
// TODO:
                            txTopic = "pm/" + std::to_string(cfg->id) + "/P3";
//                            this->mqtt->publish(txTopic.c_str(), String(cfg->powerL3, 1).c_str(), false);
                            snprintf(this->val.data(), this->val.size(), "%.1f", cfg->powerL3);
                            this->mqtt->publish(txTopic.c_str(), this->val.data(), false);
// TODO:
                            txTopic = "pm/" + std::to_string(cfg->id) + "/Wc";
//                            this->mqtt->publish(txTopic.c_str(), String(cfg->consum, 3).c_str(), false);
                            snprintf(this->val.data(), this->val.size(), "%.3f", cfg->consum);
                            this->mqtt->publish(txTopic.c_str(), this->val.data(), false);
// TODO:
                            txTopic = "pm/" + std::to_string(cfg->id) + "/Wd";
//                            this->mqtt->publish(txTopic.c_str(), String(cfg->deliver, 3).c_str(), false);
                            snprintf(this->val.data(), this->val.size(), "%.3f", cfg->deliver);
                            this->mqtt->publish(txTopic.c_str(), this->val.data(), false);
// TODO:
                            if (this->cfg->debug) {
                                Log.info("pm: cfg %u: state sent.", cfg->id);
                            }
                        }
                    }
                }
            } else {
                if (topic == cfg->jsonPathPowerSum)
                    handlePowerPayload(topic, payload, cfg, Phase::Sum);
                if (topic == cfg->jsonPathPowerL1)
                    handlePowerPayload(topic, payload, cfg, Phase::L1);
                if (topic == cfg->jsonPathPowerL2)
                    handlePowerPayload(topic, payload, cfg, Phase::L2);
                if (topic == cfg->jsonPathPowerL3)
                    handlePowerPayload(topic, payload, cfg, Phase::L3);

                handleEnergyTopic(topic, payload, cfg->jsonPathConsum, this->sumConsum, cfg->consum, "Wc", cfg);
                handleEnergyTopic(topic, payload, cfg->jsonPathDeliver, this->sumDeliver, cfg->deliver, "Wd", cfg);
           }

            topicHasTargetReached = true;

            return true;
        });
    #endif /*PM_TYPE_MQTT*/

    return topicHasTargetReached;
}

#if defined(PM_TYPE_MQTT)
void Powermeter::handlePowerPayload(const std::string& topic, const std::string& payload, PowermeterCfg* cfg, Phase phase) {
    float value = std::stof(payload);
    std::string mqttKey;
    PowermeterCfg::TargetType target = PowermeterCfg::TargetType::Unkown;

    switch (phase) {
        case Phase::Sum:
            cfg->powerSum = value;
            target = PowermeterCfg::TargetType::Sum;
            mqttKey = "P";
            break;
        case Phase::L1:
            cfg->powerL1 = value;
            target = PowermeterCfg::TargetType::L1;
            mqttKey = "P1";
            break;
        case Phase::L2:
            cfg->powerL2 = value;
            target = PowermeterCfg::TargetType::L2;
            mqttKey = "P2";
            break;
        case Phase::L3:
            cfg->powerL3 = value;
            target = PowermeterCfg::TargetType::L3;
            mqttKey = "P3";
            break;
    }

    if(PowermeterCfg::TargetType::Unkown != target)
        cfg->setPower(value, target);

    if (phase != Phase::Sum && !cfg->jsonPathPowerSum.empty()) {
        cfg->powerSum = cfg->powerL1 + cfg->powerL2 + cfg->powerL3;
        cfg->setPower(cfg->powerSum, PowermeterCfg::TargetType::Sum);
    }

    this->newData = true;

    if (this->cfg->debug)
        Log.info("pm: cfg %u: topic %s accepted, payload: %s accepted, %s=%.1fW", cfg->id, topic.c_str(), payload.c_str(), mqttKey.c_str(), value);

    handleMqttSendData(cfg, mqttKey, value, 1);
}

void Powermeter::handleEnergyTopic(const std::string& topic, const std::string& payload, const std::string& jsonPath, std::map<std::string, float>& sumMap, float& value, const std::string& mqttKey, PowermeterCfg* cfg) {
    if (!mqttHelper::matchTopic(jsonPath, topic))
        return;

    std::string key = mqttHelper::extractPlusPart(jsonPath, topic);
    sumMap[key] = std::stof(payload);

    value = 0;
    for (const auto& pair : sumMap) {
        value += (pair.second / 1000.0f);
    }

    this->newData = true;

    if (this->cfg->debug)
        Log.info("pm: cfg %u: topic %s accepted, payload: %s accepted, %s=%.3fkWh", cfg->id, topic.c_str(), payload.c_str(), mqttKey.c_str(), value);

    handleMqttSendData(cfg, mqttKey, value, 3);
}

void Powermeter::handleMqttSendData(PowermeterCfg* cfg, const std::string& mqttKey, float value, uint8_t precision) {
    if (this->mqttSendData) {
//        std::string txTopic;
//        std::string txPayload;

        if (this->mqttSendDataAsJSON) {
            txTopic = "pm/" + std::to_string(cfg->id) + "/state";
            DynamicJsonHandler json;
            json.addProperty(mqttKey, ah::to_string_prec(value, precision));
            txPayload = json.toString().c_str();
        } else {
            txTopic = "pm/" + std::to_string(cfg->id) + "/" + mqttKey;
            txPayload = ah::to_string_prec(value, precision);
        }

        this->mqtt->publish(txTopic.c_str(), txPayload.c_str(), false);

        if (this->cfg->debug) {
            Log.info("pm: cfg %u: state%s sent.", cfg->id, this->mqttSendDataAsJSON ? " (json)" : "");
        }
    }
}
#endif /*PM_TYPE_MQTT*/

#endif /* #if defined(PLUGIN_POWERMETER) */
