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
        return; // skip when not initialized and not enabled

    uint32_t Tsp = millis();
    if (this->lastRun > (Tsp - 1000))
        return; // skip when it is to fast
    this->lastRun = Tsp;

    if (this->cfg->debug)
        Log.info("ze: %s", F("loop:"));

//    // sendLog();
//    clearLog();

    ExportQueue Queue;
    if (!getQueue(&Queue))
        return; // Exit if Queue is empty

    if (this->cfg->debug)
        Log.info("ze: Loop: %s", F("Queue"));

    // Load Data from Queue
    ZeroExportGroup *CfgGroup = findGroupById(Queue.group);
    ZeroExportGroupInverter *CfgGroupInv = CfgGroup->findInverterById(Queue.inv);
    if (this->cfg->debug)
        Log.info("pm: loop: group: %d iv: %d", CfgGroupInv->id);

    Inverter *iv = this->sys->findInverterById(Queue.id);
    if (NULL == iv)
        return;
// Bis hier OK
//    if (!CfgGroup->battSwitch && !CfgGroup->battSwitchInit) {
//        if (!iv->alarmCnt)
//            return;

//        bool stb_flag = false;
//        for (int16_t i = 0; i < iv->alarmCnt; i++) {
//            if (iv->lastAlarm[i].code == 124) {
//                stb_flag = true;
//                _log.addProperty("alarm1", stb_flag);
//                _log.addProperty("start", iv->lastAlarm[i].start);
//                _log.addProperty("end", iv->lastAlarm[i].end);

//                if (iv->lastAlarm[i].end > iv->lastAlarm[i].start) {
//                    stb_flag = false;
//                    _log.addProperty("alarm2", stb_flag);
//                }
//                sendLog();
//                clearLog();
//            }
//        }

//        CfgGroup->battSwitchInit = true;
//        if (!stb_flag)
//            CfgGroup->battSwitch = true;
//    }

//    _log.addProperty("g", Queue.group);
//    _log.addProperty("i", Queue.inv);

//    // Check Data->iv
//    if (!iv->isAvailable()) {
//        if (this->cfg->debug) {
//            _log.addProperty("nA", "!isAvailable");
//            sendLog();
//        }
//        clearLog();
//        return;
//    }

//    // Check Data->waitAck
//    if (CfgGroupInv->waitAck > 0) {
//        if (this->cfg->debug) {
//            _log.addProperty("wA", CfgGroupInv->waitAck);
//            sendLog();
//        }
//        clearLog();
//        return;
//    }

//    // Wird nur zum debuggen benötigt?
//    uint16_t groupPower = 0;
//    uint16_t groupLimit = 0;
//    loopThroughGroups([iv, &groupPower, &groupLimit](ZeroExportGroup* grp) {
//        groupPower += grp->findInverterById(iv->getIndex())->power;  // Calc Data->groupPower
//        groupLimit += grp->findInverterById(iv->getIndex())->limit;  // Calc Data->groupLimit
//        return true;
//    });

//    _log.addProperty("gP", groupPower);
//    _log.addProperty("gL", groupLimit);
//    // Wird nur zum debuggen benötigt?

//    // Batteryprotection
//    _log.addProperty("bEn", (uint8_t)CfgGroup->battCfg);

//    switch (CfgGroup->battCfg) {
//        case ZeroExportGroup::BatteryCfg::none:
//            if (CfgGroup->battSwitch != true) {
//                CfgGroup->battSwitch = true;

//                _log.addProperty("bA", "turn on");
//            }
//            break;
//        case ZeroExportGroup::BatteryCfg::invUdc:
//        case ZeroExportGroup::BatteryCfg::mqttU:
//        case ZeroExportGroup::BatteryCfg::mqttSoC:
//            if (CfgGroup->battSwitch != true) {
//                if (CfgGroup->battValue > CfgGroup->battLimitOn) {
//                    CfgGroup->battSwitch = true;
//                    _log.addProperty("bA", "turn on");
//                }
//                // if ((CfgGroup->battValue > CfgGroup->battLimitOff) && (CfgGroupInv->power > 0)) {
//                //     CfgGroup->battSwitch = true;
//                //     _log.addProperty("bA", "turn on");
//                // }
//            } else {
//                if (CfgGroup->battValue < CfgGroup->battLimitOff) {
//                    CfgGroup->battSwitch = false;
//                    _log.addProperty("bA", "turn off");
//                }
//            }
//            _log.addProperty("bU", ah::round1(CfgGroup->battValue));
//            break;
//        default:
//            if (CfgGroup->battSwitch == true) {
//                CfgGroup->battSwitch = false;
//                _log.addProperty("bA", "turn off");
//            }
//            break;
//    }
//    _log.addProperty("bSw", CfgGroup->battSwitch);

//    // Controller

    // Powermeter
    PowermeterCfg *pmCfg = this->pm->findCfgById(CfgGroup->pmId);
    if(pmCfg->enabled != true) {
        // TODO: Errorhandling
        Log.error("ze: loop: iv: %d pm: %d disabled ", CfgGroupInv->id, pmCfg->id);
        return;
    }
    Log.info("ze: loop: iv: %d pm: %f ", CfgGroupInv->id, pmCfg->powerSum);

    // Führungsgröße w in Watt
    int16_t w = CfgGroup->setPoint;
//    _log.addProperty("w", w);
    Log.info("ze: loop: iv: %d Führungsgröße w in W: %d ", CfgGroupInv->id, w);

    // Regelgröße x in Watt
    int16_t x = 0;
//    if (CfgGroup->minimum) {
        x = pmCfg->getPowerMax(0);
//        x = powerMeterMin(Queue.group);
//    } else {
//        x = powerMeterAvg(Queue.group);
//    }
//    _log.addProperty("x", x);
    Log.info("ze: loop: iv: %d Regelgröße x in W: %d ", CfgGroupInv->id, x);

    // Regelabweichung e in Watt
    int16_t e = w - x;
//    _log.addProperty("e", e);
    Log.info("ze: loop: iv: %d Regelabweichung e in W: %d ", CfgGroupInv->id, e);

    // Keine Regelung innerhalb der Toleranzgrenzen
    if ((e < CfgGroup->powerTolerance) && (e > -CfgGroup->powerTolerance)) {
        e = 0;
//        _log.addProperty("eK", e);
//        sendLog();
//        clearLog();
        Log.info("ze: loop: iv: %d Regelabweichung e < Tolerance exit", CfgGroupInv->id);
        return;
    }

//    // Regler
//    float Kp = CfgGroup->Kp * -0.01;
//    float Ki = CfgGroup->Ki * -0.001;
//    float Kd = CfgGroup->Kd * -0.001;
//    unsigned long Ta = Tsp - CfgGroup->lastRefresh;
//    CfgGroup->lastRefresh = Tsp;
//    int16_t yP = Kp * e;
//    CfgGroup->eSum += e;
//    int16_t yI = Ki * Ta * CfgGroup->eSum;
//    if (Ta == 0) {
//        _log.addProperty("Error", "Ta = 0");
//        sendLog();
//        clearLog();
//        return;
//    }
//    int16_t yD = Kd * (e - CfgGroup->eOld) / Ta;

//    if (this->cfg->debug) {
//        _log.addProperty("Kp", Kp);
//        _log.addProperty("Ki", Ki);
//        _log.addProperty("Kd", Kd);
//        _log.addProperty("Ta", Ta);
//        _log.addProperty("yP", yP);
//        _log.addProperty("yI", yI);
//        _log.addProperty("eSum", CfgGroup->eSum);
//        _log.addProperty("yD", yD);
//        _log.addProperty("eOld", CfgGroup->eOld);
//    }

//    CfgGroup->eOld = e;
//    int16_t y = yP + yI + yD;

//    _log.addProperty("y", y);

//    // Regelbegrenzung
//    // TODO: Hier könnte man den maximalen Sprung begrenzen

//    // Stellgröße y in W
//    CfgGroupInv->limitNew += y;

//    // Check

//    if (CfgGroupInv->action == ZeroExportGroupInverter::Action::doNone) {
//        if ((CfgGroup->battSwitch == true) && (CfgGroupInv->limitNew > CfgGroupInv->powerMin) && (CfgGroupInv->power == 0) && (this->cfg->sleep != true) && (CfgGroup->sleep != true)) {
//            if (CfgGroupInv->actionTimer < 0) CfgGroupInv->actionTimer = 0;
//            if (CfgGroupInv->actionTimer == 0) CfgGroupInv->actionTimer = 1;
//            if (CfgGroupInv->actionTimer > 10) {
//                CfgGroupInv->action = ZeroExportGroupInverter::Action::doTurnOn;
//                _log.addProperty("do", "doTurnOn");
//            }
//        }
//        if ((CfgGroupInv->turnOff) && (CfgGroupInv->limitNew <= 0) && (CfgGroupInv->power > 0)) {
//            if (CfgGroupInv->actionTimer > 0) CfgGroupInv->actionTimer = 0;
//            if (CfgGroupInv->actionTimer == 0) CfgGroupInv->actionTimer = -1;
//            if (CfgGroupInv->actionTimer < 30) {
//                CfgGroupInv->action = ZeroExportGroupInverter::Action::doTurnOff;
//                _log.addProperty("do", "doTurnOff");
//            }
//        }
//        if (((CfgGroup->battSwitch == false) || (this->cfg->sleep == true) || (CfgGroup->sleep == true)) && (CfgGroupInv->power > 0)) {
//            CfgGroupInv->action = ZeroExportGroupInverter::Action::doTurnOff;
//            _log.addProperty("do", "sleep");
//        }
//    }
//    _log.addProperty("doT", (uint8_t)CfgGroupInv->action);

//    if (CfgGroupInv->action == ZeroExportGroupInverter::Action::doNone) {
//        _log.addProperty("l", CfgGroupInv->limit);
//        _log.addProperty("ln", CfgGroupInv->limitNew);

//        // groupMax
//        uint16_t otherIvLimit = groupLimit - CfgGroupInv->limit;
//        if ((otherIvLimit + CfgGroupInv->limitNew) > CfgGroup->powerMax) {
//            CfgGroupInv->limitNew = CfgGroup->powerMax - otherIvLimit;
//        }
//        if (this->cfg->debug) {
//            _log.addProperty("gPM", CfgGroup->powerMax);
//        }

//        // PowerMax
//        uint16_t powerMax = 100;
//        if (CfgGroupInv->MaxPower > 100) powerMax = CfgGroupInv->MaxPower;
//        if (CfgGroupInv->powerMax < powerMax) powerMax = CfgGroupInv->powerMax;
//        if (CfgGroupInv->limitNew > powerMax) CfgGroupInv->limitNew = powerMax;

//        // PowerMin
//        uint16_t powerMin = CfgGroupInv->MaxPower / 100 * 2;
//        if (CfgGroupInv->powerMin > powerMin) powerMin = CfgGroupInv->powerMin;
//        if (CfgGroupInv->limitNew < powerMin) CfgGroupInv->limitNew = powerMin;

//        // Sleep
//        if (this->cfg->sleep || CfgGroup->sleep) CfgGroupInv->limitNew = powerMin;

//        // Standby -> PowerMin
//        if (CfgGroupInv->power == 0) CfgGroupInv->limitNew = powerMin;

//        // Mindeständerung GroupWrLimitMinDiff
//        if ((CfgGroupInv->limitNew < (CfgGroupInv->limit + GroupWrLimitMinDiff)) && (CfgGroupInv->limitNew > (CfgGroupInv->limit - GroupWrLimitMinDiff))) CfgGroupInv->limitNew = CfgGroupInv->limit;

//        if (CfgGroupInv->limit != CfgGroupInv->limitNew) CfgGroupInv->action = ZeroExportGroupInverter::Action::doActivePowerContr;

//        if ((CfgGroupInv->limit == powerMin) && (CfgGroupInv->power == 0)) {
//            CfgGroupInv->action = ZeroExportGroupInverter::Action::doNone;
//            if (!this->cfg->debug) {
//                clearLog();
//                return;
//            }
//        }

//        //            CfgGroupInv->actionTimer = 0;
//        // TODO: Timer stoppen wenn Limit gesetzt wird.
//        _log.addProperty("lN", CfgGroupInv->limitNew);

//        CfgGroupInv->limit = CfgGroupInv->limitNew;
//    }

//    // doAction
//    _log.addProperty("a", (uint8_t)CfgGroupInv->action);

//    switch (CfgGroupInv->action) {
//        case ZeroExportGroupInverter::Action::doRestart:
//            if (iv->setDevControlRequest(Restart)) {
//                this->app->triggerTickSend(iv->getIndex());
//                CfgGroupInv->waitAck = 120;
//                CfgGroupInv->action = ZeroExportGroupInverter::Action::doNone;
//                CfgGroupInv->actionTimer = 0;
//                CfgGroupInv->actionTimestamp = Tsp;
//            }
//            break;
//        case ZeroExportGroupInverter::Action::doTurnOn:
//            if (iv->setDevControlRequest(TurnOn)) {
//                this->app->triggerTickSend(iv->getIndex());
//                CfgGroupInv->waitAck = 120;
//                CfgGroupInv->action = ZeroExportGroupInverter::Action::doNone;
//                CfgGroupInv->actionTimer = 0;
//                CfgGroupInv->actionTimestamp = Tsp;
//            }
//            break;
//        case ZeroExportGroupInverter::Action::doTurnOff:
//            if (iv->setDevControlRequest(TurnOff)) {
//                this->app->triggerTickSend(iv->getIndex());
//                CfgGroupInv->waitAck = 120;
//                CfgGroupInv->action = ZeroExportGroupInverter::Action::doNone;
//                CfgGroupInv->actionTimer = 0;
//                CfgGroupInv->actionTimestamp = Tsp;
//            }
//            break;
//        case ZeroExportGroupInverter::Action::doActivePowerContr:
//            iv->powerLimit[0] = static_cast<uint16_t>(CfgGroupInv->limit * 10.0);
//            iv->powerLimit[1] = AbsolutNonPersistent;
//            if (iv->setDevControlRequest(ActivePowerContr)) {
//                this->app->triggerTickSend(iv->getIndex());
//                CfgGroupInv->waitAck = 60;
//                CfgGroupInv->action = ZeroExportGroupInverter::Action::doNone;
//                CfgGroupInv->actionTimer = 0;
//                CfgGroupInv->actionTimestamp = Tsp;
//            }
//            break;
//        default:
//            break;
//    }

//    // MQTT - Inverter
//    if (this->mqtt->isConnected()) {
//        mqttPublish(String("zero/state/groups/" + String(Queue.group) + "/inverter/" + String(Queue.inv)).c_str(), _log.toString().c_str());
//    }

//    sendLog();
//    clearLog();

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
return;
    loopThroughGroups([this, iv](ZeroExportGroup* grp) {
        if (!grp->enabled)
            return true; // skip group

        grp->loopThroughInverters([this, iv, grp](ZeroExportGroupInverter *inv) {
            if (!inv->enabled)
                return true; // skip inverter

            if (iv->getIndex() == (uint8_t)inv->id) {
                _log.addProperty("g", grp->id);
                _log.addProperty("i", inv->id);

                inv->waitAck = 0;

                _log.addProperty("wA", inv->waitAck);

                // Wenn ein neuer LimitWert da ist. Soll es in group schreiben.
                if (iv->actPowerLimit != 0xffff) {
                    _log.addProperty("l", inv->limit);

                    inv->limit = iv->actPowerLimit;

                    _log.addProperty("lF", inv->limit);
                }
                sendLog();
                clearLog();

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
return;
    loopThroughGroups([this, iv](ZeroExportGroup* grp) {
        if (!grp->enabled)
            return true; // skip group

        grp->loopThroughInverters([this, grp, iv](ZeroExportGroupInverter *inv) {
            if (!inv->enabled)
                return true;

            if (iv->getIndex() == inv->id) {
                _log.addProperty("g", grp->id);
                _log.addProperty("i", inv->id);

                inv->waitAck = 0;

                _log.addProperty("wA", inv->waitAck);
                sendLog();
                clearLog();
            }

            return true;
        });

        return true;
    });
}

void ZeroExport::eventAckSetReboot(Inverter *iv) {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return;
return;
    loopThroughGroups([this, iv](ZeroExportGroup* grp) {
        if (!grp->enabled)
            return true; // skip group

        grp->loopThroughInverters([this, iv, grp](ZeroExportGroupInverter *inv) {
            if (!inv->enabled)
                return true;

            if (iv->getIndex() == inv->id) {
                _log.addProperty("g", grp->id);
                _log.addProperty("i", inv->id);

                inv->waitAck = 0;

                _log.addProperty("wA", inv->waitAck);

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
                sendLog();
                clearLog();
            }

            return true;
        });

        return true;
    });
}

void ZeroExport::eventNewDataAvailable(Inverter *iv) {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return;
Log.info("ze: eventNewDataAvailable: iv: %d", iv->getIndex());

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
Log.info("ze: eventNewDataAvailable: iv: %d grp %d id %d", iv->getIndex(), grp->id, inv->id);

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
Log.info("ze: eventNewDataAvailable: iv: %d grp %d id %d getMaxPower %d", iv->getIndex(), grp->id, inv->id, inv->MaxPower);
            }

            record_t *rec;
            rec = iv->getRecordStruct(RealTimeRunData_Debug);
            if (iv->getLastTs(rec) > (millis() - 15000)) {
                inv->power = iv->getChannelFieldValue(CH0, FLD_PAC, rec);

//                _log.addProperty("pM", inv->MaxPower);

                inv->dcVoltage = iv->getChannelFieldValue(CH1, FLD_UDC, rec);
//                _log.addProperty("bU", ah::round1(inv->dcVoltage));
Log.info("ze: eventNewDataAvailable: iv: %d grp %d id %d Udc %f", iv->getIndex(), grp->id, inv->id, inv->dcVoltage);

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
Log.info("ze: eventNewDataAvailable: iv: %d grp %d id %d delta %d", iv->getIndex(), grp->id, inv->id, delta);
                        unsigned long delay = iv->getLastTs(rec) - inv->actionTimestamp;
//                        _log.addProperty("delay", delay);
Log.info("ze: eventNewDataAvailable: iv: %d grp %d id %d delay %d", iv->getIndex(), grp->id, inv->id, delay);
                        if (delay > 30000) {
                            inv->action = ZeroExportGroupInverter::Action::doActivePowerContr;
//                            _log.addProperty("do", "doActivePowerContr");
Log.info("ze: eventNewDataAvailable: iv: %d grp %d id %d do doActivePowerContr", iv->getIndex(), grp->id, inv->id);
                        }
                        if (delay > 60000) {
                            inv->action = ZeroExportGroupInverter::Action::doRestart;
//                            _log.addProperty("do", "doRestart");
Log.info("ze: eventNewDataAvailable: iv: %d grp %d id %d do doRestart", iv->getIndex(), grp->id, inv->id);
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
    // Log over Webserial
    if (this->cfg->log_over_webserial) {
        Log.info("ze: %s", _log.toString().c_str());
    }

    // Log over MQTT
    if (this->cfg->log_over_mqtt) {
        this->mqtt->publish("zero/log", _log.toString().c_str(), false);
    }
}

void ZeroExport::clearLog(void) {
    _log.clear();
}

#endif
