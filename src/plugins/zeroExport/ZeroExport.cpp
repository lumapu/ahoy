//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)
#include "ZeroExport.hpp"


ZeroExport::ZeroExport(IApp *app, HmSystem *sys)
    : Component("ZeroExport")
    , app {app}
    , sys {sys}

    , cfg {nullptr}

    , mqttTopic {}
    , mqtt {nullptr}

    , isInitialized {false}

    , lastRun {0}

    , queue {}
    , queueIdxWrite {0}
    , queueIdxRead {0}

    , pm {nullptr}
    , bat {nullptr}

    , _log {}
{
    this->mutex = xSemaphoreCreateBinaryStatic(&this->mutex_buffer);
    xSemaphoreGive(this->mutex);
}

void ZeroExport::setup(SettingZeroExport *cfg, Powermeter *pm, Battery *bat, const std::string mqttTopic, PubMqtt *mqtt) {
    this->cfg = cfg;

    this->pm = pm;
    this->bat = bat;
    this->mqttTopic = mqttTopic;
    this->mqtt = mqtt;

    if(this->mqtt->isConnected())
        this->onMqttConnect();

    this->isInitialized = true;
}

void ZeroExport::loop() {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip when not initialized or not enabled

    uint32_t Tsp = millis();
    if ((Tsp - this->lastRun) <= 1000)
        return;  // skip when it is to fast
    this->lastRun = Tsp;

    if (this->cfg->debug)
        Log.info("ze: loop");

    ExportQueue Queue;
    if (!getQueue(&Queue))
        return; // skip if queue is empty

    if (this->cfg->debug)
        Log.info("ze: loop: Queue: %d items", this->getQueueItems());

    // Load Data group
    ZeroExportGroup *CfgGroup = findGroupById(Queue.group);
    if (CfgGroup == nullptr) {
        if (this->cfg->debug)
            Log.error("ze: group %d not found", Queue.group);
        return; // skip wenn group not found
    }

    // Load Data group iv
    ZeroExportGroupInverter *CfgGroupInv = CfgGroup->findInverterById(Queue.inv);
    if (CfgGroupInv == nullptr) {
        if (this->cfg->debug)
            Log.error("ze: group %d, iv %d not found", Queue.group, Queue.inv);
        return; // skip wenn groupInv not found
    }

    if (this->cfg->debug)
        Log.info("pm: loop: group: %d iv: %d", CfgGroupInv->id);

    // Load Data inverter
    Inverter *iv = this->sys->findInverterById(Queue.id);
    if (iv == nullptr) {
        if (this->cfg->debug)
            Log.error("ze: group %d, iv %d, iv cfg %d not found", Queue.group, Queue.inv, Queue.id);
        return; // skip wenn inverter config not found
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
        if (grp == nullptr) {
            return true; // skip, continue loopThroughGroups
        }

        ZeroExportGroupInverter *giv = grp->findInverterById(iv->getIndex());
        if (giv != nullptr) {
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
        }
//         else
//            Log.info("ze: iv-id: %d not found in group-id: %d", iv->getIndex(), grp->id);
        return true;
    });

    _log.addProperty("gP", groupPower);
    _log.addProperty("gL", groupLimit);

    // Batteryprotection
    if (CfgGroup->batEnabled == true) {
        BatteryCfg *batCfg = this->bat->findCfgById(CfgGroup->batId);
        if(batCfg == nullptr) {
            // TODO: Switch WR off. Alarm.
//            CfgGroup->enabled = false;
            CfgGroup->mainSwitch = false;
            Log.error("ze: loop: iv: %d bat: %d not found.", CfgGroupInv->id, batCfg->id);
            return;
        }
        if(batCfg->enabled != true) {
            // TODO: Errorhandling
            CfgGroup->mainSwitch = false;
            Log.error("ze: loop: iv: %d bat: %d disabled.", CfgGroupInv->id, batCfg->id);
            return;
        }
        CfgGroup->mainSwitch = batCfg->mainSwitch;
    } else {
        CfgGroup->mainSwitch = true;
    }

    Log.info("ze: loop: iv: %d bat: %d", CfgGroupInv->id, (uint8_t)CfgGroup->mainSwitch);

    // Controller

    // Powermeter
    PowermeterCfg *pmCfg = this->pm->findCfgById(CfgGroup->pmId);
    if(pmCfg == nullptr) {
        // TODO: Switch WR off. Alarm.
        CfgGroup->enabled = false;
        Log.error("ze: loop: iv: %d pm: %d not found.", CfgGroupInv->id, CfgGroup->pmId);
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
    if (Ta == 0) {
        _log.addProperty("Error", "Ta = 0 -> Ta = 1");
        Ta = 1;
    }
    CfgGroup->lastRefresh = Tsp;
    int16_t yP = Kp * e;
    CfgGroup->eSum += e;
// TODO: if (eSum > ?) eSum = ??;
// TODO: if (eSum < ?) eSum = ??;
    int16_t yI = Ki * Ta * CfgGroup->eSum;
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
        if ((CfgGroup->mainSwitch == true) && (CfgGroupInv->limitNew > CfgGroupInv->powerMin) && (CfgGroupInv->power == 0) && (this->cfg->sleep != true) && (CfgGroup->sleep != true)) {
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
        if (((CfgGroup->mainSwitch == false) || (this->cfg->sleep == true) || (CfgGroup->sleep == true)) && (CfgGroupInv->power > 0)) {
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
// TODO: Pointerfehler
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
        if (grp == nullptr) {
// TODO: Log
            return true;
        }
        if (!grp->enabled)
            return true; // skip group

        grp->loopThroughInverters([](ZeroExportGroupInverter *inv) {
            if (inv == nullptr) {
// TODO: Log
                return true;
            }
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
        if (grp == nullptr) {
// TODO: Log
            return true;
        }
        if (!grp->enabled)
            return true; // skip group

        grp->loopThroughInverters([](ZeroExportGroupInverter *inv) {
            if (inv == nullptr) {
// TODO: Log
                return true;
            }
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
        if (grp == nullptr) {
// TODO: Log
            return true;
        }
        if (!grp->enabled)
            return true; // skip group

        grp->loopThroughInverters([this, iv, grp](ZeroExportGroupInverter *inv) {
            if (inv == nullptr) {
// TODO: Log
                return true;
            }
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
        if (grp == nullptr) {
            // TODO: Log
            return true;
        }
        if (!grp->enabled)
            return true; // skip group

        grp->loopThroughInverters([this, grp, iv](ZeroExportGroupInverter *inv) {
            if (inv == nullptr) {
// TODO: Log
                return true;
            }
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
        if (grp == nullptr) {
// TODO: Log
            return true;
        }
        if (!grp->enabled)
            return true; // skip group

        grp->loopThroughInverters([this, iv, grp](ZeroExportGroupInverter *inv) {
            if (inv == nullptr) {
// TODO: Log
                return true;
            }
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
        if (grp == nullptr) {
// TODO: Log
            return true;
        }
        if (!grp->enabled)
            return true;

        grp->loopThroughInverters([this ,iv, grp](ZeroExportGroupInverter *inv) {
            if (inv == nullptr) {
// TODO: Log
                return true;
            }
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

//                inv->dcVoltage = iv->getChannelFieldValue(CH1, FLD_UDC, rec);
//                _log.addProperty("bU", ah::round1(inv->dcVoltage));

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

    #warning subscribe nur noch einmal machen, während intialer configuration, aber nicht bei jedem reconnct
    this->mqtt->subscribe("ze/ctrl/#", PubMqtt::QOS_2);

    return;
}

bool ZeroExport::onMqttMessage(const std::string& topic, const std::string& payload) {
    if (!this->isInitialized)
        return false;

    bool result = true;

    // LokalerTopic "topic": ???/ze ist für ZeroExport
    if (!onMqttMessageZeroExport(topic, payload))
        result = false;

    return result;
}

bool ZeroExport::onMqttMessage(const char* topic, const uint8_t* payload, size_t len) {
    if (!this->isInitialized)
        return false;

    bool result = true;

        // LokalerTopic "topic": ???/ze ist für ZeroExport
    const std::string strPayload(reinterpret_cast<const char*>(payload), len);
    if (!onMqttMessageZeroExport(topic, strPayload, len))
        result = false;

    //sendLog();
    //clearLog();

    return result;
}

DynamicJsonHandler* ZeroExport::getLog() {
    return &this->_log;
}

bool ZeroExport::putQueue(ExportQueue item) {
    xSemaphoreTake(this->mutex, portMAX_DELAY);

    if ((this->queueIdxWrite + 1) % MaxQueueEntries == this->queueIdxRead) {
        xSemaphoreGive(this->mutex);
        return false;
    }

    this->queue[this->queueIdxWrite] = item;
    this->queueIdxWrite = (this->queueIdxWrite + 1) % MaxQueueEntries;

    xSemaphoreGive(this->mutex);

    return true;
}

bool ZeroExport::getQueue(ExportQueue *value) {
    if (value == nullptr) {
        return false;
    }

    bool retval = true;

    xSemaphoreTake(this->mutex, portMAX_DELAY);

    if (this->queueIdxRead == this->queueIdxWrite) {
        retval = false; // queue is empty
    } else {
        *value = this->queue[this->queueIdxRead];
        this->queueIdxRead = (this->queueIdxRead + 1) % MaxQueueEntries;
    }

    xSemaphoreGive(this->mutex);
    return retval;
}

uint8_t ZeroExport::getQueueItems() {
    xSemaphoreTake(this->mutex, portMAX_DELAY);

    uint8_t items = (this->queueIdxWrite + MaxQueueEntries - this->queueIdxRead) % MaxQueueEntries;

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

bool ZeroExport::onMqttMessageZeroExport(const std::string& topic, const std::string& payload)
{
    std::string baseTopic = std::string(this->mqttTopic) + "/ze/ctrl";

    if (topic.compare(0, baseTopic.length(), baseTopic) == 0)
    {

        // tmpTopic ist der Rest nach baseTopic
        std::string tmpTopic = topic.substr(baseTopic.length());

        auto msgTopicParts = splitTopic(tmpTopic, '/');

        if (msgTopicParts.size() == 1) {

            // /enabled
            if (msgTopicParts[0] == "enabled") {
                if (getBoolProperty(payload, &this->cfg->enabled, sizeof(this->cfg->enabled), &_log)) {
                    Log.info("ze: mqtt set enabled = %u", this->cfg->enabled);
                    return true;
                }
            }

            // /sleep
            if (msgTopicParts[0] == "sleep") {
                if (getBoolProperty(payload, &this->cfg->sleep, sizeof(this->cfg->sleep), &_log)) {
                    Log.info("ze: mqtt set sleep = %u", this->cfg->sleep);
                    return true;
                }
            }

        }

        if (msgTopicParts.size() >= 3) {

            // /groups/?/*
            if (msgTopicParts[0] == "groups") {

                int topicGroup = -1;
                try {
                    topicGroup = std::stoi(msgTopicParts[1]);
                } catch (...) {
                    return false; // keine valide Gruppe
                }

                ZeroExportGroup* grp = this->findGroupById(topicGroup);
                if (grp == nullptr) {
                    // TODO: Log
                    return false;
                }

                if (msgTopicParts.size() == 3) {

                    // /groups/?/enabled
                    if (msgTopicParts[2] == "enabled") {
                        if (getBoolProperty(payload, &grp->enabled, sizeof(&grp->enabled), &_log)) {
                            Log.info("ze: mqtt set group %u enabled = %u", grp->id, grp->enabled);
                            return true;
                        }
                    }

                    // /groups/?/sleep
                    if (msgTopicParts[2] == "sleep") {
                        if (getBoolProperty(payload, &grp->sleep, sizeof(&grp->sleep), &_log)) {
                            Log.info("ze: mqtt set group %u sleep = %u", grp->id, grp->sleep);
                            return true;
                        }
                    }

                }

                if (msgTopicParts.size() == 4) {

                    // /groups/?/advanced/*
                    if (msgTopicParts[2] == "advanced") {

                        // /groups/?/advanced/setPoint
                        if (msgTopicParts[3] == "setPoint") {
                            if (getIntProperty(payload, &grp->setPoint, sizeof(&grp->setPoint), &_log)) {
                                Log.info("ze: mqtt set group %u advanced setPoint = %d", grp->id, grp->setPoint);
                                return true;
                            }
                        }
                        // /groups/?/advanced/powerTolerance
                        if (msgTopicParts[3] == "powerTolerance") {
                            if (getIntProperty(payload, &grp->powerTolerance, sizeof(&grp->powerTolerance), &_log)) {
                                Log.info("ze: mqtt set group %u advanced powerTolerance = %d", grp->id, grp->powerTolerance);
                                return true;
                            }
                        }
                        // /groups/?/advanced/powerMax
                        if (msgTopicParts[3] == "powerMax") {
                            if (getIntProperty(payload, &grp->powerMax, sizeof(&grp->powerMax), &_log)) {
                                Log.info("ze: mqtt set group %u advanced powerMax = %d", grp->id, grp->powerMax);
                                return true;
                            }
                        }

                    }

                }

                if (msgTopicParts.size() >= 5) {

                    // /groups/?/inverter/*
                    if (msgTopicParts[2] == "inverter") {

                        int topicInverter = -1;
                        try {
                            topicInverter = std::stoi(msgTopicParts[3]);
                        } catch (...) {
                            return false; // keine valider Inverter
                        }

                        ZeroExportGroupInverter* iv = grp->findInverterById(topicInverter);
                        if (iv == nullptr) {
                            // TODO: Log
                            return false;
                        }

                        if (msgTopicParts.size() == 5) {

                            // /groups/?/inverter/?/enabled
                            if (msgTopicParts[4] == "enabled") {
                                if (getBoolProperty(payload, &iv->enabled, sizeof(&iv->enabled), &_log)) {
                                    Log.info("ze: matt set group %u inverter %u enabled = %u", grp->id, iv->id, iv->enabled);
                                    return true;
                                }
                            }

                            // /groups/?/inverter/?/powerMin
                            if (msgTopicParts[4] == "powerMin") {
                                if (getIntProperty(payload, &iv->powerMin, sizeof(&iv->powerMin), &_log)) {
                                    Log.info("ze: matt set group %u inverter %u powerMin = %u", grp->id, iv->id, iv->powerMin);
                                    return true;
                                }
                            }

                            // /groups/?/inverter/?/powerMax
                            if (msgTopicParts[4] == "powerMax") {
                                if (getIntProperty(payload, &iv->powerMax, sizeof(&iv->powerMax), &_log)) {
                                    Log.info("ze: matt set group %u inverter %u powerMax = %u", grp->id, iv->id, iv->powerMax);
                                    return true;
                                }
                            }

                        }

                    }

                }

            }

        }

    }

    return false;
}

bool ZeroExport::onMqttMessageZeroExport(const std::string& topic, const std::string& payload, size_t len)
{

    // check if topic is for zeroExport
    std::string baseTopic = this->mqttTopic + "/ze/ctrl";

    if(topic.compare(baseTopic) == 0) {
        _log.addProperty("k", topic);

        std::string p = topic.substr(baseTopic.length());

        // "topic":"???/zero/ctrl/enabled"
        if (checkBoolProperty(p, "/enabled", payload, &this->cfg->enabled, &_log)) return true;
// reconnect
        // "topic":"???/zero/ctrl/sleep"
        if (checkBoolProperty(p, "/sleep", payload, &this->cfg->sleep, &_log)) return true;

        // "topic":"???/zero/ctrl/groups"
        if(p.compare("/groups") == 0) {

            baseTopic += "/groups"; // add '/groups'
            p = topic.substr(baseTopic.length());

            // extract number from topic

            int pos = 0;
            int topicGroup = -1;
            while (pos < p.length()) {
                if (std::isdigit(p[pos])) {
                    topicGroup = std::stoi(p);
                    break;
                }
                pos++;
            }

            #ifdef ZEROEXPORT_DEBUG
                DBGPRINT(String("groups "));
                DBGPRINTLN(String(topicGroup));
            #endif /*ZEROEXPORT_DEBUG*/

            baseTopic += "/" + topicGroup; // add '/+'
            p = topic.substr(baseTopic.length());

            ZeroExportGroup *grp = this->findGroupById(topicGroup);
            if (grp == nullptr) {
// TODO: log
                return false;
            }

            // "topic":"???/zero/ctrl/groups/+/enabled"
            if (checkBoolProperty(p, "/enabled", payload, &grp->enabled, &_log)) return true;
// Reconnect
            // "topic":"???/zero/ctrl/groups/+/sleep"
            if (checkBoolProperty(p, "/sleep", payload, &grp->sleep, &_log)) return true;

            // "topic":"???/zero/ctrl/groups/+/advanced/setPoint"
            if (checkIntegerProperty(p, "/advanced/setPoint", payload, &grp->setPoint, &_log)) return true;

            // "topic":"???/zero/ctrl/groups/+/advanced/powerTolerance"
            if (checkIntegerProperty(p, "/advanced/powerTolerance", payload, &grp->powerTolerance, &_log)) return true;

            // "topic":"???/zero/ctrl/groups/+/advanced/powerMax"
            if (checkIntegerProperty(p, "/advanced/powerMax", payload, &grp->powerMax, &_log)) return true;

            // "topic":"???/zero/ctrl/groups/+/inverter"
            if(p.compare("/inverter") == 0) {
                baseTopic += "/inverter"; // add '/inverter'
                p = topic.substr(baseTopic.length());

                // extract number from topic
                int pos = 0;
                int topicInverter = -1;
                while (pos < p.length()) {
                    if (std::isdigit(p[pos])) {
                        topicInverter = std::stoi(p);
                        break;
                    }
                    pos++;
                }

                #ifdef ZEROEXPORT_DEBUG
                    DBGPRINT(String("inverter "));
                    DBGPRINTLN(String(topicInverter));
                #endif /*ZEROEXPORT_DEBUG*/

                baseTopic += "/" + topicInverter; // add '/+'
                p = topic.substr(baseTopic.length());

                ZeroExportGroupInverter *iv = grp->findInverterById(topicInverter);
                if (iv == nullptr) {
// TODO: Log
                    return false;
                }

                // "topic":"???/zero/ctrl/groups/+/inverter/+/enabled"
                if (checkBoolProperty(p, "/enabled", payload, &iv->enabled, &_log))
                    return true;

                // "topic":"???/zero/ctrl/groups/+/inverter/+/powerMin"
                if (checkIntegerProperty(p, "/powerMin", payload, &iv->powerMin, &_log))
                    return true;

                // "topic":"???/zero/ctrl/groups/+/inverter/+/powerMax"
                if (checkIntegerProperty(p, "/powerMax", payload, &iv->powerMax, &_log))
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
//        this->mqtt->publish("zero/log", jsonCStr, false);
#warning('TODO');
    }
}

void ZeroExport::clearLog(void) {
    _log.clear();
}

#endif
