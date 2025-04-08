//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_ZEROEXPORT)
#include "ZeroExport.hpp"


ZeroExport::ZeroExport(IApp *app, HmSystem *sys, uint32_t *timestamp)
    : app {app}
    , sys {sys}
    , timestamp {timestamp}
    , cfg {nullptr}

    , isInitialized {false}
    , mqttTopic {}

    , queue {}
    , queueIdxWrite {0}
    , queueIdxRead {0}

    , lastRun {0}

    , mqtt {nullptr}

    , _log {}
{
    this->mutex = xSemaphoreCreateBinaryStatic(&this->mutex_buffer);
    xSemaphoreGive(this->mutex);
}

void ZeroExport::setup(SettingZeroExport *cfg, Powermeter *pm, const char mqttTopic[], PubMqtt *mqtt) {
    this->cfg = cfg;
    this->pm = pm;
    snprintf(this->mqttTopic, SettingMqtt::MqttMaxTopicLength, "%s", mqttTopic);
    this->mqtt = mqtt;

    if(mqtt->isConnected())
        onMqttConnect();

    this->isInitialized = true;
}

void ZeroExport::loop(std::function<float(uint8_t group)> powerMeterMin, std::function<float(uint8_t group)> powerMeterAvg) {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip when not initialized or not enabled

    uint32_t Tsp = millis();
    if ((Tsp - this->lastRun) <= 1000)
        return;  // skip when it is to fast
    this->lastRun = Tsp;

    if (this->cfg->debug)
        Log.info("ze: loop");

//    clearLog();

    ExportQueue Queue;
    if (!getQueue(&Queue))
        return; // skip if queue is empty

    if (this->cfg->debug)
        Log.info("ze: loop: Queue: %d items", this->getQueueItems());

    // Load Data group
    ZeroExportGroup *CfgGroup = findGroupById(Queue.group);
    if (NULL == CfgGroup) {
        if (this->cfg->debug)
            Log.error("ze: group %d not found", Queue.group);
        return; // skip wenn group not found
    }

    // Load Data group iv
    ZeroExportGroupInverter *CfgGroupInv = CfgGroup->findInverterById(Queue.inv);
    if (NULL == CfgGroupInv) {
        if (this->cfg->debug)
            Log.error("ze: group %d, iv %d not found", Queue.group, Queue.inv);
        return; // skip wenn groupInv not found
    }

    if (this->cfg->debug)
        Log.info("pm: loop: group: %d iv: %d", CfgGroupInv->id);

    // Load Data inverter
    Inverter *iv = this->sys->findInverterById(Queue.id);
    if (NULL == iv) {
        if (this->cfg->debug)
            Log.error("ze: group %d, iv %d, iv cfg %d not found", Queue.group, Queue.inv, Queue.id);
        return; // skip wenn inverter config not found
    }

    // Init battSwitch
    if (!CfgGroup->battSwitch && !CfgGroup->battSwitchInit) {
        if (!iv->alarmCnt)
            return;

        bool stb_flag = false;

        for (int16_t i = 0; i < iv->alarmCnt; i++) {
            if (iv->lastAlarm[i].code == 124) {
                stb_flag = true;
                _log.addProperty("alarm1", stb_flag);
                _log.addProperty("start", iv->lastAlarm[i].start);
                _log.addProperty("end", iv->lastAlarm[i].end);

                if (iv->lastAlarm[i].end > iv->lastAlarm[i].start) {
                    stb_flag = false;
                    _log.addProperty("alarm2", stb_flag);
                }
                sendLog();
                clearLog();
            }
        }

        if (!stb_flag)
            CfgGroup->battSwitch = true;

        CfgGroup->battSwitchInit = true;
    }

    _log.addProperty("g", Queue.group);
    _log.addProperty("i", Queue.inv);

    // Check Data->iv
    if (!iv->checkAvailable()) {
        if (this->cfg->debug) {
            _log.addProperty("nA", "!isAvailable");
            sendLog();
        }
        clearLog();
        return;
    }

    // Check Data->waitAck
    if (CfgGroupInv->waitAck > 0) {
        if (this->cfg->debug) {
            _log.addProperty("wA", CfgGroupInv->waitAck);
            sendLog();
        }
        clearLog();
        return;
    }

CfgGroup->powerL1 = 0;
CfgGroup->powerL2 = 0;
CfgGroup->powerL3 = 0;
CfgGroup->powerSum = 0;

    uint16_t groupPower = 0;
    uint16_t groupLimit = 0;
    loopThroughGroups([iv, &groupPower, &groupLimit, &CfgGroup, &CfgGroupInv](ZeroExportGroup* grp) {
        ZeroExportGroupInverter *giv = grp->findInverterById(iv->getIndex());
        if(nullptr != giv) {
            groupPower += giv->power;  // Calc Data->groupPower
switch(CfgGroupInv->invPmTarget) {
    case PowermeterCfg::TargetType::L1:
        CfgGroup->powerL1 += giv->power;
        break;
    case PowermeterCfg::TargetType::L2:
        CfgGroup->powerL2 += giv->power;
        break;
    case PowermeterCfg::TargetType::L3:
        CfgGroup->powerL3 += giv->power;
        break;
    default:
        CfgGroup->powerSum += giv->power;
        break;
}
            groupLimit += giv->limit;  // Calc Data->groupLimit
        } else
            Log.info("ze: iv-id: %d not found in group-id: %d", iv->getIndex(), grp->id);
        return true;
    });

    _log.addProperty("gP", groupPower);
    _log.addProperty("gL", groupLimit);

    // Batteryprotection
    _log.addProperty("bEn", (uint8_t)CfgGroup->battCfg);

    switch (CfgGroup->battCfg) {
        case ZeroExportGroup::BatteryCfg::none:
            if (CfgGroup->battSwitch != true) {
                CfgGroup->battSwitch = true;
                _log.addProperty("bA", "turn on");
            }
            break;
        case ZeroExportGroup::BatteryCfg::invUdc:
        case ZeroExportGroup::BatteryCfg::mqttU:
        case ZeroExportGroup::BatteryCfg::mqttSoC:
            if (CfgGroup->battSwitch != true) {
                if (CfgGroup->battValue > CfgGroup->battLimitOn) {
                    CfgGroup->battSwitch = true;
                    _log.addProperty("bA", "turn on");
                }
                // if ((CfgGroup->battValue > CfgGroup->battLimitOff) && (CfgGroupInv->power > 0)) {
                //     CfgGroup->battSwitch = true;
                //     _log.addProperty("bA", "turn on");
                // }
            } else {
                if (CfgGroup->battValue < CfgGroup->battLimitOff) {
                    CfgGroup->battSwitch = false;
                    _log.addProperty("bA", "turn off");
                }
            }
            _log.addProperty("bU", ah::round1(CfgGroup->battValue));
            break;
        default:
            if (CfgGroup->battSwitch == true) {
                CfgGroup->battSwitch = false;
                _log.addProperty("bA", "turn off");
            }
            break;
    }
    _log.addProperty("bSw", CfgGroup->battSwitch);

    // Controller

    // Powermeter
    PowermeterCfg *pmCfg = this->pm->findCfgById(CfgGroup->pmId);
    if(pmCfg == nullptr) {
        // TODO: Switch WR off. Alarm.
        CfgGroup->enabled = false;
        Log.error("ze: loop: iv: %d pm: %d not found.", CfgGroupInv->id, pmCfg->id);
        return;
    }
    if(pmCfg->enabled != true) {
        // TODO: Errorhandling
        Log.error("ze: loop: iv: %d pm: %d disabled.", CfgGroupInv->id, pmCfg->id);
        return;
    }
    Log.info("ze: loop: iv: %d pm: %f", CfgGroupInv->id, pmCfg->powerSum);

    // Führungsgröße w in Watt
    int16_t w = CfgGroup->setPoint;
    _log.addProperty("w", w);

    // Powermeter
//    if (pmCfg->powerNew < pmCfg->powerBufferMax)
    if (pmCfg->powerNew < CfgGroupInv->invPmNewValues)
// TODO: WR wieder zur Queue hinzufügen weil er ja nicht bearbeitet wurde? Aber dann müsste der WR aktualisiert werden wenn er sich wieder meldet.
        return;

    // Get Regelgröße x in Watt
    int16_t x = 0;
    switch (CfgGroupInv->invPmGetPower) {
        case PowermeterCfg::GetPowerType::GetPowerMin:
            x = pmCfg->getPowerMin(CfgGroupInv->invPmTarget);
            break;
        case PowermeterCfg::GetPowerType::GetPowerMax:
            x = pmCfg->getPowerMax(CfgGroupInv->invPmTarget);
            break;
        case PowermeterCfg::GetPowerType::GetPowerAvg:
            x = pmCfg->getPowerAvg(CfgGroupInv->invPmTarget);
            break;
        default:
            x = pmCfg->getPower(CfgGroupInv->invPmTarget);
            break;
    }
    _log.addProperty("x", x);

    // Berechne Regelabweichung e in Watt
    int16_t e = w - x;
    switch (CfgGroupInv->invPmTarget) {
        case PowermeterCfg::TargetType::L1:
            CfgGroup->RegelabweichungL1 = e;
            break;
        case PowermeterCfg::TargetType::L2:
            CfgGroup->RegelabweichungL2 = e;
            break;
        case PowermeterCfg::TargetType::L3:
            CfgGroup->RegelabweichungL3 = e;
            break;
        default:
            CfgGroup->RegelabweichungSum = e;
            break;
    }
    _log.addProperty("e", e);

    // Keine Regelung innerhalb der Toleranzgrenzen
    if ((e < CfgGroup->powerTolerance) && (e > -CfgGroup->powerTolerance)) {
        e = 0;
        _log.addProperty("eK", e);
        sendLog();
        clearLog();
        return;
    }

    // Regler
    float Kp = CfgGroup->Kp * -0.01;
    float Ki = CfgGroup->Ki * -0.001;
    float Kd = CfgGroup->Kd * -0.001;
    unsigned long Ta = Tsp - CfgGroup->lastRefresh;
    CfgGroup->lastRefresh = Tsp;
    int16_t yP = Kp * e;
    CfgGroup->eSum += e;
    int16_t yI = Ki * Ta * CfgGroup->eSum;
    if (Ta == 0) {
        _log.addProperty("Error", "Ta = 0");
        sendLog();
        clearLog();
        return;
    }
    int16_t yD = Kd * (e - CfgGroup->eOld) / Ta;

    if (this->cfg->debug) {
        _log.addProperty("Kp", Kp);
        _log.addProperty("Ki", Ki);
        _log.addProperty("Kd", Kd);
        _log.addProperty("Ta", Ta);
        _log.addProperty("yP", yP);
        _log.addProperty("yI", yI);
        _log.addProperty("eSum", CfgGroup->eSum);
        _log.addProperty("yD", yD);
        _log.addProperty("eOld", CfgGroup->eOld);
    }

    CfgGroup->eOld = e;
    int16_t y = yP + yI + yD;

    _log.addProperty("y", y);

    // Regelbegrenzung
    // TODO: Hier könnte man den maximalen Sprung begrenzen

    // Stellgröße y in W
    CfgGroupInv->limitNew += y;

    // Check

    if (CfgGroupInv->action == ZeroExportGroupInverter::Action::doNone) {
        if ((CfgGroup->battSwitch == true) && (CfgGroupInv->limitNew > CfgGroupInv->powerMin) && (CfgGroupInv->power == 0) && (this->cfg->sleep != true) && (CfgGroup->sleep != true)) {
            if (CfgGroupInv->actionTimer < 0) CfgGroupInv->actionTimer = 0;
            if (CfgGroupInv->actionTimer == 0) CfgGroupInv->actionTimer = 1;
            if (CfgGroupInv->actionTimer > 10) {
                CfgGroupInv->action = ZeroExportGroupInverter::Action::doTurnOn;
                _log.addProperty("do", "doTurnOn");
            }
        }
        if ((CfgGroupInv->turnOff) && (CfgGroupInv->limitNew <= 0) && (CfgGroupInv->power > 0)) {
            if (CfgGroupInv->actionTimer > 0) CfgGroupInv->actionTimer = 0;
            if (CfgGroupInv->actionTimer == 0) CfgGroupInv->actionTimer = -1;
            if (CfgGroupInv->actionTimer < 30) {
                CfgGroupInv->action = ZeroExportGroupInverter::Action::doTurnOff;
                _log.addProperty("do", "doTurnOff");
            }
        }
        if (((CfgGroup->battSwitch == false) || (this->cfg->sleep == true) || (CfgGroup->sleep == true)) && (CfgGroupInv->power > 0)) {
            CfgGroupInv->action = ZeroExportGroupInverter::Action::doTurnOff;
            _log.addProperty("do", "sleep");
        }
    }
    _log.addProperty("doT", (uint8_t)CfgGroupInv->action);

    if (CfgGroupInv->action == ZeroExportGroupInverter::Action::doNone) {
        _log.addProperty("l", CfgGroupInv->limit);
        _log.addProperty("ln", CfgGroupInv->limitNew);

        // groupMax
        uint16_t otherIvLimit = groupLimit - CfgGroupInv->limit;
        if ((otherIvLimit + CfgGroupInv->limitNew) > CfgGroup->powerMax) {
            CfgGroupInv->limitNew = CfgGroup->powerMax - otherIvLimit;
        }
        if (this->cfg->debug) {
            _log.addProperty("gPM", CfgGroup->powerMax);
        }

        // PowerMax
        uint16_t powerMax = 100;
        if (CfgGroupInv->MaxPower > 100) powerMax = CfgGroupInv->MaxPower;
        if (CfgGroupInv->powerMax < powerMax) powerMax = CfgGroupInv->powerMax;
        if (CfgGroupInv->limitNew > powerMax) CfgGroupInv->limitNew = powerMax;

        // PowerMin
        uint16_t powerMin = CfgGroupInv->MaxPower / 100 * 2;
        if (CfgGroupInv->powerMin > powerMin) powerMin = CfgGroupInv->powerMin;
        if (CfgGroupInv->limitNew < powerMin) CfgGroupInv->limitNew = powerMin;

        // Sleep
        if (this->cfg->sleep || CfgGroup->sleep) CfgGroupInv->limitNew = powerMin;

        // Standby -> PowerMin
        if (CfgGroupInv->power == 0) CfgGroupInv->limitNew = powerMin;

        // Mindeständerung GroupWrLimitMinDiff
        if ((CfgGroupInv->limitNew < (CfgGroupInv->limit + GroupWrLimitMinDiff)) && (CfgGroupInv->limitNew > (CfgGroupInv->limit - GroupWrLimitMinDiff))) CfgGroupInv->limitNew = CfgGroupInv->limit;

        if (CfgGroupInv->limit != CfgGroupInv->limitNew) CfgGroupInv->action = ZeroExportGroupInverter::Action::doActivePowerContr;

        if ((CfgGroupInv->limit == powerMin) && (CfgGroupInv->power == 0)) {
            CfgGroupInv->action = ZeroExportGroupInverter::Action::doNone;
            if (!this->cfg->debug) {
                clearLog();
                return;
            }
        }

        //            CfgGroupInv->actionTimer = 0;
        // TODO: Timer stoppen wenn Limit gesetzt wird.
        _log.addProperty("lN", CfgGroupInv->limitNew);

        CfgGroupInv->limit = CfgGroupInv->limitNew;
    }

    // doAction
    _log.addProperty("a", (uint8_t)CfgGroupInv->action);

    switch (CfgGroupInv->action) {
        case ZeroExportGroupInverter::Action::doRestart:
            if (iv->setDevControlRequest(Restart)) {
                this->app->triggerTickSend(iv->getIndex());
                CfgGroupInv->waitAck = 120;
                CfgGroupInv->action = ZeroExportGroupInverter::Action::doNone;
                CfgGroupInv->actionTimer = 0;
                CfgGroupInv->actionTimestamp = Tsp;
            }
            break;
        case ZeroExportGroupInverter::Action::doTurnOn:
            if (iv->setDevControlRequest(TurnOn)) {
                this->app->triggerTickSend(iv->getIndex());
                CfgGroupInv->waitAck = 120;
                CfgGroupInv->action = ZeroExportGroupInverter::Action::doNone;
                CfgGroupInv->actionTimer = 0;
                CfgGroupInv->actionTimestamp = Tsp;
            }
            break;
        case ZeroExportGroupInverter::Action::doTurnOff:
            if (iv->setDevControlRequest(TurnOff)) {
                this->app->triggerTickSend(iv->getIndex());
                CfgGroupInv->waitAck = 120;
                CfgGroupInv->action = ZeroExportGroupInverter::Action::doNone;
                CfgGroupInv->actionTimer = 0;
                CfgGroupInv->actionTimestamp = Tsp;
            }
            break;
        case ZeroExportGroupInverter::Action::doActivePowerContr:
            iv->powerLimit[0] = static_cast<uint16_t>(std::round(CfgGroupInv->limit * 10.0));
            iv->powerLimit[1] = AbsolutNonPersistent;
            if (iv->setDevControlRequest(ActivePowerContr)) {
                this->app->triggerTickSend(iv->getIndex());
                CfgGroupInv->waitAck = 60;
                CfgGroupInv->action = ZeroExportGroupInverter::Action::doNone;
                CfgGroupInv->actionTimer = 0;
                CfgGroupInv->actionTimestamp = Tsp;
            }
            break;
        default:
            break;
    }

//    // MQTT - Inverter
//    if (this->mqtt->isConnected()) {
//        mqttPublish(String("zero/state/groups/" + String(Queue.group) + "/inverter/" + String(Queue.inv)).c_str(), _log.toString().c_str());
//    }

    sendLog();
    clearLog();

    return;
}

uint8_t ZeroExport::getNumberOfGroups() {
    return this->groups.size();
}

ZeroExportGroup* ZeroExport::addGroup(uint8_t id) {
    ZeroExportGroup* retval = nullptr;

    std::unique_ptr<ZeroExportGroup> group {new ZeroExportGroup(id)};
    retval = this->groups.emplace_back(std::move(group)).get();

    return retval;
}

bool ZeroExport::removeGroup(ZeroExportGroup* group) {
    bool retval = false;

    uint8_t index = group->id;
    if (index < (uint8_t)this->groups.size() && this->groups[index].get() == group) {
        auto it = this->groups.begin();
        std::advance(it, index);
        it = this->groups.erase(it);
    }

    return retval;
}

ZeroExportGroup* ZeroExport::findGroupById(uint8_t id) {
    ZeroExportGroup* retval = nullptr;
    if (auto lookup = std::find_if(this->groups.begin(), this->groups.end(), [id](const std::unique_ptr<ZeroExportGroup> &grp) { return grp->id == id; }); lookup != this->groups.end())
        retval = lookup->get();
    return retval;
}

void ZeroExport::loopThroughGroups(std::function<bool(ZeroExportGroup* grp)> cb) {
    for(auto&& grp : this->groups) {
        if(!cb(grp.get()))
            break;
    }
}

void ZeroExport::tickSecond() {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return;

    // Reduce WaitAck every second
    loopThroughGroups([](ZeroExportGroup* grp) {
        if (!grp->enabled)
            return true; // skip group

        grp->loopThroughInverters([](ZeroExportGroupInverter *inv) {
            if (!inv->enabled)
                return true;

            if (inv->waitAck > 0)
                inv->waitAck--;
            if (inv->actionTimer > 0)
                inv->actionTimer++;
            if (inv->actionTimer < 0)
                inv->actionTimer--;

            return true;
        });

        return true;
    });
}

void ZeroExport::tickMidnight(void) {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return;

    loopThroughGroups([](ZeroExportGroup* grp) {
        if (!grp->enabled)
            return true; // skip group

        grp->loopThroughInverters([](ZeroExportGroupInverter *inv) {
            if (!inv->enabled)
                return true;

            inv->action = ZeroExportGroupInverter::Action::doRestart;
            return true;
        });

        return true;
    });
}

void ZeroExport::eventAckSetLimit(Inverter *iv) {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return;

    loopThroughGroups([this, iv](ZeroExportGroup* grp) {
        if (!grp->enabled)
            return true; // skip group

        grp->loopThroughInverters([this, iv, grp](ZeroExportGroupInverter *inv) {
            if (!inv->enabled)
                return true; // skip inverter

            if (iv->getIndex() == (uint8_t)inv->id) {
//                _log.addProperty("g", grp->id);
//                _log.addProperty("i", inv->id);

                inv->waitAck = 0;

//                _log.addProperty("wA", inv->waitAck);

                // Wenn ein neuer LimitWert da ist. Soll es in group schreiben.
                if (iv->actPowerLimit != 0xffff) {
//                    _log.addProperty("l", inv->limit);

                    inv->limit = iv->actPowerLimit;

//                    _log.addProperty("lF", inv->limit);
                }
//                sendLog();
//                clearLog();

                return true;
            }

            return true;
        });

        return true;
    });
}

void ZeroExport::eventAckSetPower(Inverter *iv) {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return;

    loopThroughGroups([this, iv](ZeroExportGroup* grp) {
        if (!grp->enabled)
            return true; // skip group

        grp->loopThroughInverters([this, grp, iv](ZeroExportGroupInverter *inv) {
            if (!inv->enabled)
                return true;

            if (iv->getIndex() == inv->id) {
//                _log.addProperty("g", grp->id);
//                _log.addProperty("i", inv->id);

                inv->waitAck = 0;

//                _log.addProperty("wA", inv->waitAck);
//                sendLog();
//                clearLog();
            }

            return true;
        });

        return true;
    });
}

void ZeroExport::eventAckSetReboot(Inverter *iv) {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return;

    loopThroughGroups([this, iv](ZeroExportGroup* grp) {
        if (!grp->enabled)
            return true; // skip group

        grp->loopThroughInverters([this, iv, grp](ZeroExportGroupInverter *inv) {
            if (!inv->enabled)
                return true;

            if (iv->getIndex() == inv->id) {
//                _log.addProperty("g", grp->id);
//                _log.addProperty("i", inv->id);

                inv->waitAck = 0;

//                _log.addProperty("wA", inv->waitAck);

                inv->limit = inv->powerMin;
                iv->powerLimit[0] = static_cast<uint16_t>(inv->limit * 10.0);
                iv->powerLimit[1] = AbsolutNonPersistent;
                if (iv->setDevControlRequest(ActivePowerContr)) {
                    this->app->triggerTickSend(iv->getIndex());
                    inv->waitAck = 60;
                    inv->action = ZeroExportGroupInverter::Action::doNone;
                    inv->actionTimer = 0;
                    inv->actionTimestamp = millis();
                }
//                sendLog();
//                clearLog();
            }

            return true;
        });

        return true;
    });
}

void ZeroExport::eventNewDataAvailable(Inverter *iv) {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return;

    loopThroughGroups([this, iv](ZeroExportGroup* grp) {
        if (!grp->enabled)
            return true;

        grp->loopThroughInverters([this ,iv, grp](ZeroExportGroupInverter *inv) {
            if (!inv->enabled)
                return true;

            if (inv->id != iv->getIndex())
                return true;

//            _log.addProperty("g", grp->id);
//            _log.addProperty("i", inv->id);

            // TODO: Ist nach eventAckSetLimit verschoben
            // if (iv->actPowerLimit != 0xffff) {
            //    mLog["l"] = this->cfg->groups[group].inverters[inv].limit;
            //    this->cfg->groups[group].inverters[inv].limit = iv->actPowerLimit;
            //    mLog["lF"] = this->cfg->groups[group].inverters[inv].limit;
            //}

            // TODO: Es dauert bis getMaxPower übertragen wird.
            if (iv->getMaxPower() > 0) {
                inv->MaxPower = iv->getMaxPower();

//                _log.addProperty("pM", inv->MaxPower);
            }

            record_t *rec;
            rec = iv->getRecordStruct(RealTimeRunData_Debug);
            if (iv->getLastTs(rec) > (millis() - 15000)) {
                inv->power = iv->getChannelFieldValue(CH0, FLD_PAC, rec);

//                _log.addProperty("pM", inv->MaxPower);

                inv->dcVoltage = iv->getChannelFieldValue(CH1, FLD_UDC, rec);
//                _log.addProperty("bU", ah::round1(inv->dcVoltage));

                // Batterieüberwachung - Überwachung über die DC-Spannung am PV-Eingang 1 des Inverters
                if (grp->battCfg == ZeroExportGroup::BatteryCfg::invUdc) {
                    if ((grp->battSwitch == false) && (grp->battValue < inv->dcVoltage))
                        grp->battValue = inv->dcVoltage;
                    if ((grp->battSwitch == true) && (grp->battValue > inv->dcVoltage))
                        grp->battValue = inv->dcVoltage;
                }

                // Fallschirm 2: Für nicht übernommene Limits bzw. nicht regelnde Inverter
                // Bisher ist nicht geklärt ob der Inverter das Limit bestätigt hat
                // Erstmalig aufgetreten bei @knickohr am 28.04.2024 ... l=300 pM=300, p=9
                if (inv->MaxPower > 0) {
                    uint16_t limitPercent = 100 / inv->MaxPower * inv->limit;
                    uint16_t powerPercent = 100 / inv->MaxPower * inv->power;
                    uint16_t delta = abs(limitPercent - powerPercent);
                    if ((delta > 10) && (inv->power > 0)) {
//                        _log.addProperty("delta", delta);
                        unsigned long delay = iv->getLastTs(rec) - inv->actionTimestamp;
//                        _log.addProperty("delay", delay);
                        if (delay > 30000) {
                            inv->action = ZeroExportGroupInverter::Action::doActivePowerContr;
//                            _log.addProperty("do", "doActivePowerContr");
                        }
                        if (delay > 60000) {
                            inv->action = ZeroExportGroupInverter::Action::doRestart;
//                            _log.addProperty("do", "doRestart");
                        }
                    }
                }
            }

            ExportQueue Entry;
            Entry.group = grp->id;
            Entry.inv = inv->id;
            Entry.id = iv->getIndex();
            putQueue(Entry);

//            sendLog();
//            clearLog();
            return false; // break loopThroughInveters
        });

        return true;
    });
}

void ZeroExport::onMqttConnect(void) {
    if (!this->isInitialized)
        return;

    this->mqtt->subscribe("zero/ctrl/#", PubMqtt::QOS_2);

    if (!this->cfg->enabled)
        return;

    // "topic":"userdefined battSoCTopic" oder "userdefinedUTopic"
    loopThroughGroups([this](ZeroExportGroup* grp) {
        if (!grp->enabled)
            return true;

        if ((grp->battCfg != ZeroExportGroup::BatteryCfg::mqttU) && (grp->battCfg != ZeroExportGroup::BatteryCfg::mqttSoC))
            return true;

        if (!strcmp(grp->battTopic, ""))
            return true;

        this->mqtt->subscribeExtern(String(grp->battTopic).c_str(), PubMqtt::QOS_2);

        return true;
    });
}

bool ZeroExport::onMqttMessage(const char* topic, const uint8_t* payload, size_t len) {
    if (!this->isInitialized)
        return false;

    bool result = true;

    // FremdTopic "topic":"userdefined battSoCTopic" oder "userdefinedUTopic" ist für ZeroExport(Batterie)
    if (!onMqttMessageBattery(topic, payload, len)) {
        // LokalerTopic "topic": ???/zero ist für ZeroExport
        if (!onMqttMessageZeroExport(topic, payload, len))
            result = false;
    }

    sendLog();
    clearLog();

    return result;
}

DynamicJsonHandler* ZeroExport::getLog() {
    return &this->_log;
}

bool ZeroExport::putQueue(ExportQueue item) {
    xSemaphoreTake(this->mutex, portMAX_DELAY);

    if ((this->queueIdxWrite + 1) % MaxQueueEntries == this->queueIdxRead)
        return false;

    this->queue[this->queueIdxWrite] = item;
    this->queueIdxWrite = (this->queueIdxWrite + 1) % MaxQueueEntries;

    xSemaphoreGive(this->mutex);

    return true;
}

bool ZeroExport::getQueue(ExportQueue *value) {
    bool retval = true;

    xSemaphoreTake(this->mutex, portMAX_DELAY);

    *value = this->queue[this->queueIdxRead];
    if (this->queueIdxRead == this->queueIdxWrite)
        retval = false; // queue is empty
    else
        this->queueIdxRead = (this->queueIdxRead + 1) % MaxQueueEntries;

    xSemaphoreGive(this->mutex);

    return retval;
}

uint8_t ZeroExport::getQueueItems() {
    uint8_t items;

    xSemaphoreTake(this->mutex, portMAX_DELAY);

    if (this->queueIdxRead <= this->queueIdxWrite) {
        items = this->queueIdxWrite - this->queueIdxRead;
    } else {
        items = (this->MaxQueueEntries + this->queueIdxWrite) - this->queueIdxRead;
    }

    xSemaphoreGive(this->mutex);

    return items;
}

void ZeroExport::mqttSubscribe(String gr, String payload) {
    mqttPublish(gr, payload);
    this->mqtt->subscribe(gr.c_str(), PubMqtt::QOS_2);
}

void ZeroExport::mqttPublish(String gr, String payload, bool retain) {
    this->mqtt->publish(gr.c_str(), payload.c_str(), retain);
}

bool ZeroExport::onMqttMessageBattery(const char* topic, const uint8_t* payload, size_t len) {
    // check if topic is Fremdtopic
    String baseTopic = String(mqttTopic);

    if (strncmp(topic, baseTopic.c_str(), baseTopic.length()) != 0) {
        loopThroughGroups([this, topic, payload, len](ZeroExportGroup* grp) {
            if (!grp->enabled)
                return true;

            if ((grp->battCfg != ZeroExportGroup::BatteryCfg::mqttU) && (grp->battCfg != ZeroExportGroup::BatteryCfg::mqttSoC))
                return true;

            if (!strcmp(grp->battTopic, ""))
                return true;

            if (checkIntegerProperty(topic, grp->battTopic, payload, len, &grp->battValue, &_log))
            {
                String sPayload = String((const char*)payload).substring(0, len);
                Log.info("ze: mqtt payload %s", sPayload.c_str());
                Log.info("ze: mqtt battvalue %.2f", grp->battValue);
                return false; // break loopThrougGroups
            }

            return true;
        });
    }

    return false;
}

bool ZeroExport::onMqttMessageZeroExport(const char* topic, const uint8_t* payload, size_t len)
{
    // check if topic is for zeroExport
    String baseTopic = String(mqttTopic) + String("/zero/ctrl");

    if (strncmp(topic, baseTopic.c_str(), baseTopic.length()) == 0)
    {
        _log.addProperty("k", topic);

        const char* p = topic + strlen(baseTopic.c_str());

        // "topic":"???/zero/ctrl/enabled"
        if (checkBoolProperty(p, "/enabled", payload, len, &this->cfg->enabled, &_log)) return true;
// reconnect
        // "topic":"???/zero/ctrl/sleep"
        if (checkBoolProperty(p, "/sleep", payload, len, &this->cfg->sleep, &_log)) return true;

        // "topic":"???/zero/ctrl/groups"
        if (strncmp(p, "/groups", strlen("/groups")) == 0) {

            baseTopic += String("/groups"); // add '/groups'
            p = topic + strlen(baseTopic.c_str());

            // extract number from topic
            int topicGroup = -1;
            while (*p) {
                if (isdigit(*p)) {
                    topicGroup = atoi(p);
                    break;
                }
                p++;
            }

            // reset to pointer with offset
            p = topic + strlen(baseTopic.c_str());

            #ifdef ZEROEXPORT_DEBUG
                DBGPRINT(String("groups "));
                DBGPRINTLN(String(topicGroup));
            #endif /*ZEROEXPORT_DEBUG*/

            baseTopic += String("/") + String(topicGroup); // add '/+'
            p = topic + strlen(baseTopic.c_str());

            // "topic":"???/zero/ctrl/groups/+/enabled"
            if (checkBoolProperty(p, "/enabled", payload, len, &findGroupById(topicGroup)->enabled, &_log)) return true;
// Reconnect
            // "topic":"???/zero/ctrl/groups/+/sleep"
            if (checkBoolProperty(p, "/sleep", payload, len, &findGroupById(topicGroup)->sleep, &_log)) return true;

            // "topic":"???/zero/ctrl/groups/+/pm_ip"
//            if (checkCharProperty(p, "/pm_ip", payload, len, findGroupById(topicGroup)->pm_src, ZeroExportGroup::MaxLengthPmSrc, &_log)) return true;
// Reconnect

            // "topic":"???/zero/ctrl/groups/+/pm_jsonPath"
//            if (checkCharProperty(p, "/pm_jsonPath", payload, len, findGroupById(topicGroup)->pm_jsonPath, ZeroExportGroup::MaxLengthPmJsonPath, &_log)) return true;
// Reconnect

            // "topic":"???/zero/ctrl/groups/+/battery/switch"
            if (checkBoolProperty(p, "/battery/switch", payload, len, &findGroupById(topicGroup)->battSwitch, &_log)) return true;

            // "topic":"???/zero/ctrl/groups/+/advanced/setPoint"
            if (checkIntegerProperty(p, "/advanced/setPoint", payload, len, &findGroupById(topicGroup)->setPoint, &_log)) return true;

            // "topic":"???/zero/ctrl/groups/+/advanced/powerTolerance"
            if (checkIntegerProperty(p, "/advanced/powerTolerance", payload, len, &findGroupById(topicGroup)->powerTolerance, &_log)) return true;

            // "topic":"???/zero/ctrl/groups/+/advanced/powerMax"
            if (checkIntegerProperty(p, "/advanced/powerMax", payload, len, &findGroupById(topicGroup)->powerMax, &_log)) return true;

            // "topic":"???/zero/ctrl/groups/+/inverter"
            if (strncmp(p, "/inverter", strlen("/inverter")) == 0) {

                baseTopic += String("/inverter"); // add '/inverter'
                p = topic + strlen(baseTopic.c_str());

                // extract number from topic
                int topicInverter = -1;
                while (*p) {
                    if (isdigit(*p)) {
                        topicInverter = atoi(p);
                        break;
                    }
                    p++;
                }

                // reset to pointer with offset
                p = topic + strlen(baseTopic.c_str());

                #ifdef ZEROEXPORT_DEBUG
                    DBGPRINT(String("inverter "));
                    DBGPRINTLN(String(topicInverter));
                #endif /*ZEROEXPORT_DEBUG*/

                baseTopic += String("/") + String(topicInverter); // add '/+'
                p = topic + strlen(baseTopic.c_str());

                // "topic":"???/zero/ctrl/groups/+/inverter/+/enabled"
                if (checkBoolProperty(p, "/enabled", payload, len, &findGroupById(topicGroup)->findInverterById(topicInverter)->enabled, &_log))
                    return true;

                // "topic":"???/zero/ctrl/groups/+/inverter/+/powerMin"
                if (checkIntegerProperty(p, "/powerMin", payload, len, &findGroupById(topicGroup)->findInverterById(topicInverter)->powerMin, &_log))
                    return true;

                // "topic":"???/zero/ctrl/groups/+/inverter/+/powerMax"
                if (checkIntegerProperty(p, "/powerMax", payload, len, &findGroupById(topicGroup)->findInverterById(topicInverter)->powerMax, &_log))
                    return true;

            }

            return true;
        }
    }

    return false;
}

void ZeroExport::sendLog(void) {
    const char* jsonCStr = _log.toString().c_str();

    // Log over Webserial
    if (this->cfg->log_over_webserial) {
        const int chunkSize = 80;
        char chunk[chunkSize + 1] = {0};
        int chunkIndex = 0;
        int indentLevel = 0;

        for (int i = 0; i < strlen(jsonCStr); i++) {
            char c = jsonCStr[i];

            if (c == '}' || c == ']') {
                if (chunkIndex > 0) {
                    chunk[chunkIndex] = '\0';
                    Log.info("ze: %s", chunk);
                    chunkIndex = 0;
                }
                indentLevel--;
            }

            if (chunkIndex == 0) {
                for (int j = 0; j < indentLevel; j++) {
//                    chunk[chunkIndex++] = '\t';
                    chunk[chunkIndex++] = '&';
                    chunk[chunkIndex++] = 'n';
                    chunk[chunkIndex++] = 'b';
                    chunk[chunkIndex++] = 's';
                    chunk[chunkIndex++] = 'p';
                    chunk[chunkIndex++] = ';';
}
            }

            chunk[chunkIndex++] = c;

            if (c == '{' || c == '[') {
                chunk[chunkIndex] = '\0';
                Log.info("ze: %s", chunk);
                chunkIndex = 0;
                indentLevel++;
            }

            if (c == '}' || c == ']') {
                chunk[chunkIndex] = '\0';
                Log.info("ze: %s", chunk);
                chunkIndex = 0;
            }

            if (c == ',') {
                chunk[chunkIndex] = '\0';
                Log.info("ze: %s", chunk);
                chunkIndex = 0;
            }

            if (chunkIndex >= chunkSize) {
                chunk[chunkIndex] = '\0';
                Log.info("ze: %s", chunk);
                chunkIndex = 0;
            }
        }

        if (chunkIndex > 0) {
            chunk[chunkIndex] = '\0';
            Log.info("ze: %s", chunk);
        }
    }

    // Log over MQTT
    if (this->cfg->log_over_mqtt) {
        this->mqtt->publish("zero/log", jsonCStr, false);
    }
}

void ZeroExport::clearLog(void) {
    _log.clear();
}

#endif
