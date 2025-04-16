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

    if(this->mqtt->isConnected())
        this->onMqttConnect();

    this->isInitialized = true;
}

void Powermeter::loop() {
    cleanDeferredCfgDeletes();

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

        uint8_t cfgId = cfg->id;
        uint8_t cfgGeneration = cfg->generation;
        switch(cfg->type) {
            #if defined(PM_TYPE_SHELLY)
            case PowermeterCfg::PowermeterType::Shelly:
                httpHelper->add(String(cfg->url), "", [this, cfgId, cfgGeneration](int returnCode, String payload) {
                    PowermeterCfg* cfg = findCfgById(cfgId);
                    if (!cfg || (cfg->generation != cfgGeneration)) {
                        Log.warn("pm: cfg not found", cfgId);
                        return;
                    }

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
                        int16_t powerSum = 0;
                        int16_t powerL1 = 0;
                        int16_t powerL2 = 0;
                        int16_t powerL3 = 0;

                        sml_states_t currentState;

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
                            {{0x01, 0x00, 0x02, 0x08, 0x00, 0xff}, &smlOBISWh, &_powerMeterExport}};

                        float power = 0.0;
                        double readVal = 0;
                        unsigned char c;

                        for (int i = 0; i < payload.length(); ++i) {
                            c = payload[i];
                            sml_states_t smlCurrentState = smlState(c);

                            switch (smlCurrentState) {
                                case SML_FINAL:
                                    powerSum = _powerMeterTotal;
                                    powerL1 = _powerMeter1Power;
                                    powerL2 = _powerMeter2Power;
                                    powerL3 = _powerMeter3Power;
                                    cfg->powerSum = powerSum;
                                    cfg->powerL1 = powerL1;
                                    cfg->powerL2 = powerL2;
                                    cfg->powerL3 = powerL3;
                                    cfg->setPower(powerSum, PowermeterCfg::TargetType::Sum);
                                    cfg->setPower(powerL1, PowermeterCfg::TargetType::L1);
                                    cfg->setPower(powerL2, PowermeterCfg::TargetType::L2);
                                    cfg->setPower(powerL3, PowermeterCfg::TargetType::L3);
                                    this->newData = true;

//                            if (mCfg->debug) {
//                                Log.info("power: %.1f", power);
//                            }

//                            if (mCfg->log_over_mqtt) {
//                                mMqtt->publish(String("zero/state/groups/" + String(grp->id) + "/powermeter/P").c_str(), String(ah::round1(power)).c_str(), false);
//                            }
                                    break;
                                case SML_LISTEND:
                                    // check handlers on last received list
                                    for (auto &handler : smlHandlerList) {
                                        if (smlOBISCheck(handler.OBIS)) {
                                            handler.Fn(readVal);
                                            *handler.Arg = readVal;
                                        }
                                    }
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
            Log.debug("pm: cleanDeferredCfgDeletes: delete cfg: %d, gen: %d", front.first->id, front.first->generation);
            deferredCfgDeletes.pop();
        } else
            break;
    }
}

uint8_t Powermeter::getNumberOfCfgs() {
    return this->cfgs.size();
}

uint8_t Powermeter::getNextId() {
    uint8_t id = 0;

    // check for gaps
    for(;id < this->cfgs.size(); id++) {
        if(nullptr == findCfgById(id))
            return id;
    }

    return id + 1; // next id must be size of cfgs + 1
}

PowermeterCfg* Powermeter::addCfg(std::unique_ptr<PowermeterCfg> cfg) {
    PowermeterCfg* retval = nullptr;

    Log.debug("pm: addCfg: id: %d", cfg->id);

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

    // "topic":"userdefined url"
    #if defined(PM_TYPE_MQTT)
        loopThroughCfgs([this](PowermeterCfg* cfg) {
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

bool Powermeter::onMqttMessage(const char* topic, const uint8_t* payload, size_t len) {
    if (!this->isInitialized)
        return false;

    bool result = true;

    #if defined(PM_TYPE_MQTT)
        loopThroughCfgs([this, topic, payload, len, &result](PowermeterCfg* cfg) {

            if (!cfg->enabled)
                return true;

            if (cfg->type != PowermeterCfg::PowermeterType::Mqtt)
                return true;

            if (!strcmp(cfg->url, ""))
                return true;

            if(!mqttHelper::matchTopic(cfg->url, topic))
                return true;

            String sPayload = String((const char*)payload).substring(0, len);

//                #ifdef ZEROEXPORT_DEBUG
//                    DPRINTLN(DBG_INFO, String("ze: mqtt powermeter val: ") + sPayload);
Log.info(String("ze: mqtt powermeter val: ") + sPayload);
//                #endif /*ZEROEXPORT_DEBUG*/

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
                    cfg->setPower(cfg->powerSum, PowermeterCfg::TargetType::Sum);
                    cfg->powerL1 = evaluateJsonExpression(doc, cfg->jsonPathPowerL1);
                    cfg->setPower(cfg->powerL1, PowermeterCfg::TargetType::L1);
                    cfg->powerL2 = evaluateJsonExpression(doc, cfg->jsonPathPowerL2);
                    cfg->setPower(cfg->powerL2, PowermeterCfg::TargetType::L2);
                    cfg->powerL3 = evaluateJsonExpression(doc, cfg->jsonPathPowerL3);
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

            result = true;

            return true;
        });
    #endif /*PM_TYPE_MQTT*/

    return result;
}

#endif /* #if defined(PLUGIN_POWERMETER) */
