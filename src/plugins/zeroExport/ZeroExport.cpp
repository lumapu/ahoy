//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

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
    , powerMeter {}

    , mqtt {nullptr}

    , _log {}
{}

void ZeroExport::setup(SettingZeroExport *cfg, const char mqttTopic[], PubMqtt *mqtt) {
    this->cfg = cfg;
    snprintf(this->mqttTopic, SettingMqtt::MqttMaxTopicLength, "%s", mqttTopic);
    this->mqtt = mqtt;

    this->isInitialized = this->powerMeter.setup(this->app, this->cfg, mqttTopic, this->mqtt, &_log);
}

void ZeroExport::loop() {
    if ((!this->isInitialized) || (!this->cfg->enabled)) return;

    this->powerMeter.loop();
    // sendLog();
    clearLog();

    // Takt
    uint32_t Tsp = millis();
    if (this->lastRun > (Tsp - 1000))
        return;

    this->lastRun = Tsp;

    #ifdef ZEROEXPORT_DEBUG
        if (this->cfg->debug) DBGPRINTLN(F("Takt:"));
    #endif /*ZEROEXPORT_DEBUG*/

    // Exit if Queue is empty
    ExportQueue Queue;
    if (!getQueue(&Queue))
        return;

    #ifdef ZEROEXPORT_DEBUG
        if (this->cfg->debug) DBGPRINTLN(F("Queue:"));
    #endif /*ZEROEXPORT_DEBUG*/

    // Load Data from Queue
    SettingZeroExportGroup *CfgGroup = &this->cfg->groups[Queue.group];
    SettingZeroExportGroupInverter *CfgGroupInv = &CfgGroup->inverters[Queue.inv];
    Inverter *iv = this->sys->findInverterById(Queue.id);
    if (NULL == iv)
        return;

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

        CfgGroup->battSwitchInit = true;
        if (!stb_flag)
            CfgGroup->battSwitch = true;
    }

    _log.addProperty("g", Queue.group);
    _log.addProperty("i", Queue.inv);

    // Check Data->iv
    if (!iv->isAvailable()) {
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

    // Wird nur zum debuggen benötigt?
    uint16_t groupPower = 0;
    uint16_t groupLimit = 0;
    for (uint8_t inv = 0; inv < SettingZeroExportGroup::GroupMaxInverters; inv++) {
        groupPower += this->cfg->groups[Queue.group].inverters[inv].power;  // Calc Data->groupPower
        groupLimit += this->cfg->groups[Queue.group].inverters[inv].limit;  // Calc Data->groupLimit
    }

    _log.addProperty("gP", groupPower);
    _log.addProperty("gL", groupLimit);
    // Wird nur zum debuggen benötigt?

    // Batteryprotection
    _log.addProperty("bEn", (uint8_t)CfgGroup->battCfg);

    switch (CfgGroup->battCfg) {
        case SettingZeroExportGroup::BatteryCfg::none:
            if (CfgGroup->battSwitch != true) {
                CfgGroup->battSwitch = true;

                _log.addProperty("bA", "turn on");
            }
            break;
        case SettingZeroExportGroup::BatteryCfg::invUdc:
        case SettingZeroExportGroup::BatteryCfg::mqttU:
        case SettingZeroExportGroup::BatteryCfg::mqttSoC:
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

    // Führungsgröße w in Watt
    int16_t w = CfgGroup->setPoint;
    _log.addProperty("w", w);

    // Regelgröße x in Watt
    int16_t x = 0.0;
    if (CfgGroup->minimum) {
        x = this->powerMeter.getDataMIN(Queue.group);
    } else {
        x = this->powerMeter.getDataAVG(Queue.group);
    }
    _log.addProperty("x", x);

    // Regelabweichung e in Watt
    int16_t e = w - x;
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

    if (CfgGroupInv->action == SettingZeroExportGroupInverter::Action::doNone) {
        if ((CfgGroup->battSwitch == true) && (CfgGroupInv->limitNew > CfgGroupInv->powerMin) && (CfgGroupInv->power == 0) && (this->cfg->sleep != true) && (CfgGroup->sleep != true)) {
            if (CfgGroupInv->actionTimer < 0) CfgGroupInv->actionTimer = 0;
            if (CfgGroupInv->actionTimer == 0) CfgGroupInv->actionTimer = 1;
            if (CfgGroupInv->actionTimer > 10) {
                CfgGroupInv->action = SettingZeroExportGroupInverter::Action::doTurnOn;
                _log.addProperty("do", "doTurnOn");
            }
        }
        if ((CfgGroupInv->turnOff) && (CfgGroupInv->limitNew <= 0) && (CfgGroupInv->power > 0)) {
            if (CfgGroupInv->actionTimer > 0) CfgGroupInv->actionTimer = 0;
            if (CfgGroupInv->actionTimer == 0) CfgGroupInv->actionTimer = -1;
            if (CfgGroupInv->actionTimer < 30) {
                CfgGroupInv->action = SettingZeroExportGroupInverter::Action::doTurnOff;
                _log.addProperty("do", "doTurnOff");
            }
        }
        if (((CfgGroup->battSwitch == false) || (this->cfg->sleep == true) || (CfgGroup->sleep == true)) && (CfgGroupInv->power > 0)) {
            CfgGroupInv->action = SettingZeroExportGroupInverter::Action::doTurnOff;
            _log.addProperty("do", "sleep");
        }
    }
    _log.addProperty("doT", (uint8_t)CfgGroupInv->action);

    if (CfgGroupInv->action == SettingZeroExportGroupInverter::Action::doNone) {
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

        if (CfgGroupInv->limit != CfgGroupInv->limitNew) CfgGroupInv->action = SettingZeroExportGroupInverter::Action::doActivePowerContr;

        if ((CfgGroupInv->limit == powerMin) && (CfgGroupInv->power == 0)) {
            CfgGroupInv->action = SettingZeroExportGroupInverter::Action::doNone;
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
        case SettingZeroExportGroupInverter::Action::doRestart:
            if (iv->setDevControlRequest(Restart)) {
                this->app->triggerTickSend(iv->getIndex());
                CfgGroupInv->waitAck = 120;
                CfgGroupInv->action = SettingZeroExportGroupInverter::Action::doNone;
                CfgGroupInv->actionTimer = 0;
                CfgGroupInv->actionTimestamp = Tsp;
            }
            break;
        case SettingZeroExportGroupInverter::Action::doTurnOn:
            if (iv->setDevControlRequest(TurnOn)) {
                this->app->triggerTickSend(iv->getIndex());
                CfgGroupInv->waitAck = 120;
                CfgGroupInv->action = SettingZeroExportGroupInverter::Action::doNone;
                CfgGroupInv->actionTimer = 0;
                CfgGroupInv->actionTimestamp = Tsp;
            }
            break;
        case SettingZeroExportGroupInverter::Action::doTurnOff:
            if (iv->setDevControlRequest(TurnOff)) {
                this->app->triggerTickSend(iv->getIndex());
                CfgGroupInv->waitAck = 120;
                CfgGroupInv->action = SettingZeroExportGroupInverter::Action::doNone;
                CfgGroupInv->actionTimer = 0;
                CfgGroupInv->actionTimestamp = Tsp;
            }
            break;
        case SettingZeroExportGroupInverter::Action::doActivePowerContr:
            iv->powerLimit[0] = static_cast<uint16_t>(CfgGroupInv->limit * 10.0);
            iv->powerLimit[1] = AbsolutNonPersistent;
            if (iv->setDevControlRequest(ActivePowerContr)) {
                this->app->triggerTickSend(iv->getIndex());
                CfgGroupInv->waitAck = 60;
                CfgGroupInv->action = SettingZeroExportGroupInverter::Action::doNone;
                CfgGroupInv->actionTimer = 0;
                CfgGroupInv->actionTimestamp = Tsp;
            }
            break;
        default:
            break;
    }

    // MQTT - Inverter
    if (this->mqtt->isConnected()) {
        mqttPublish(String("zero/state/groups/" + String(Queue.group) + "/inverter/" + String(Queue.inv)).c_str(), _log.toString().c_str());
    }

    sendLog();
    clearLog();

    return;
}

void ZeroExport::tickSecond() {
    if ((!this->isInitialized) || (!this->cfg->enabled)) return;

    // Reduce WaitAck every second
    for (uint8_t group = 0; group < SettingZeroExport::MaxGroupCnt; group++) {
        if (!this->cfg->groups[group].enabled) continue;

        for (uint8_t inv = 0; inv < SettingZeroExportGroup::GroupMaxInverters; inv++) {
            if (!this->cfg->groups[group].inverters[inv].enabled) continue;

            if (this->cfg->groups[group].inverters[inv].waitAck > 0) {
                this->cfg->groups[group].inverters[inv].waitAck--;
            }

            if (this->cfg->groups[group].inverters[inv].actionTimer > 0) this->cfg->groups[group].inverters[inv].actionTimer++;
            if (this->cfg->groups[group].inverters[inv].actionTimer < 0) this->cfg->groups[group].inverters[inv].actionTimer--;
        }
    }
}

void ZeroExport::tickMidnight(void) {
    if ((!this->isInitialized) || (!this->cfg->enabled)) return;

    for (uint8_t group = 0; group < SettingZeroExport::MaxGroupCnt; group++) {
        if (!this->cfg->groups[group].enabled) continue;

        for (uint8_t inv = 0; inv < SettingZeroExportGroup::GroupMaxInverters; inv++) {
            if (!this->cfg->groups[group].inverters[inv].enabled) continue;

            this->cfg->groups[group].inverters[inv].action = SettingZeroExportGroupInverter::Action::doRestart;
        }
    }
}

void ZeroExport::eventAckSetLimit(Inverter *iv) {
    if ((!this->isInitialized) || (!this->cfg->enabled)) return;

    for (uint8_t group = 0; group < SettingZeroExport::MaxGroupCnt; group++) {
        if (!this->cfg->groups[group].enabled) continue;

        for (uint8_t inv = 0; inv < SettingZeroExportGroup::GroupMaxInverters; inv++) {
            if (!this->cfg->groups[group].inverters[inv].enabled) continue;

            if (iv->getIndex() == (uint8_t)this->cfg->groups[group].inverters[inv].id) {
                _log.addProperty("g", group);
                _log.addProperty("i", inv);

                this->cfg->groups[group].inverters[inv].waitAck = 0;

                _log.addProperty("wA", this->cfg->groups[group].inverters[inv].waitAck);

                // Wenn ein neuer LimitWert da ist. Soll es in group schreiben.
                if (iv->actPowerLimit != 0xffff) {
                    _log.addProperty("l", this->cfg->groups[group].inverters[inv].limit);

                    this->cfg->groups[group].inverters[inv].limit = iv->actPowerLimit;

                    _log.addProperty("lF", this->cfg->groups[group].inverters[inv].limit);
                }
                sendLog();
                clearLog();
            }
        }
    }
}

void ZeroExport::eventAckSetPower(Inverter *iv) {
    if ((!this->isInitialized) || (!this->cfg->enabled)) return;

    for (uint8_t group = 0; group < SettingZeroExport::MaxGroupCnt; group++) {
        if (!this->cfg->groups[group].enabled) continue;

        for (uint8_t inv = 0; inv < SettingZeroExportGroup::GroupMaxInverters; inv++) {
            if (!this->cfg->groups[group].inverters[inv].enabled) continue;

            if (iv->getIndex() == this->cfg->groups[group].inverters[inv].id) {
                _log.addProperty("g", group);
                _log.addProperty("i", inv);

                this->cfg->groups[group].inverters[inv].waitAck = 0;

                _log.addProperty("wA", this->cfg->groups[group].inverters[inv].waitAck);
                sendLog();
                clearLog();
            }
        }
    }
}

void ZeroExport::eventAckSetReboot(Inverter *iv) {
    if ((!this->isInitialized) || (!this->cfg->enabled)) return;

    for (uint8_t group = 0; group < SettingZeroExport::MaxGroupCnt; group++) {
        if (!this->cfg->groups[group].enabled) continue;

        for (uint8_t inv = 0; inv < SettingZeroExportGroup::GroupMaxInverters; inv++) {
            if (!this->cfg->groups[group].inverters[inv].enabled) continue;

            if (iv->getIndex() == this->cfg->groups[group].inverters[inv].id) {
                _log.addProperty("g", group);
                _log.addProperty("i", inv);

                this->cfg->groups[group].inverters[inv].waitAck = 0;

                _log.addProperty("wA", this->cfg->groups[group].inverters[inv].waitAck);

                this->cfg->groups[group].inverters[inv].limit = this->cfg->groups[group].inverters[inv].powerMin;
                iv->powerLimit[0] = static_cast<uint16_t>(this->cfg->groups[group].inverters[inv].limit * 10.0);
                iv->powerLimit[1] = AbsolutNonPersistent;
                if (iv->setDevControlRequest(ActivePowerContr)) {
                    this->app->triggerTickSend(iv->getIndex());
                    this->cfg->groups[group].inverters[inv].waitAck = 60;
                    this->cfg->groups[group].inverters[inv].action = SettingZeroExportGroupInverter::Action::doNone;
                    this->cfg->groups[group].inverters[inv].actionTimer = 0;
                    this->cfg->groups[group].inverters[inv].actionTimestamp = millis();
                }
                sendLog();
                clearLog();
            }
        }
    }
}

void ZeroExport::eventNewDataAvailable(Inverter *iv) {
    if ((!this->isInitialized) || (!this->cfg->enabled)) return;

    for (uint8_t group = 0; group < SettingZeroExport::MaxGroupCnt; group++) {
        SettingZeroExportGroup *CfgGroup = &this->cfg->groups[group];
        if (!CfgGroup->enabled) continue;

        for (uint8_t inv = 0; inv < SettingZeroExportGroup::GroupMaxInverters; inv++) {
            SettingZeroExportGroupInverter *CfgGroupInv = &CfgGroup->inverters[inv];
            if (!CfgGroupInv->enabled) continue;
            if (CfgGroupInv->id != iv->getIndex()) continue;

            _log.addProperty("g", group);
            _log.addProperty("i", inv);

            // TODO: Ist nach eventAckSetLimit verschoben
            // if (iv->actPowerLimit != 0xffff) {
            //    mLog["l"] = this->cfg->groups[group].inverters[inv].limit;
            //    this->cfg->groups[group].inverters[inv].limit = iv->actPowerLimit;
            //    mLog["lF"] = this->cfg->groups[group].inverters[inv].limit;
            //}

            // TODO: Es dauert bis getMaxPower übertragen wird.
            if (iv->getMaxPower() > 0) {
                CfgGroupInv->MaxPower = iv->getMaxPower();

                _log.addProperty("pM", CfgGroupInv->MaxPower);
            }

            record_t *rec;
            rec = iv->getRecordStruct(RealTimeRunData_Debug);
            if (iv->getLastTs(rec) > (millis() - 15000)) {
                CfgGroupInv->power = iv->getChannelFieldValue(CH0, FLD_PAC, rec);

                _log.addProperty("pM", CfgGroupInv->MaxPower);

                CfgGroupInv->dcVoltage = iv->getChannelFieldValue(CH1, FLD_UDC, rec);
                _log.addProperty("bU", ah::round1(CfgGroupInv->dcVoltage));

                // Batterieüberwachung - Überwachung über die DC-Spannung am PV-Eingang 1 des Inverters
                if (CfgGroup->battCfg == SettingZeroExportGroup::BatteryCfg::invUdc) {
                    if ((CfgGroup->battSwitch == false) && (CfgGroup->battValue < CfgGroupInv->dcVoltage)) {
                        CfgGroup->battValue = CfgGroupInv->dcVoltage;
                    }
                    if ((CfgGroup->battSwitch == true) && (CfgGroup->battValue > CfgGroupInv->dcVoltage)) {
                        CfgGroup->battValue = CfgGroupInv->dcVoltage;
                    }
                }

                // Fallschirm 2: Für nicht übernommene Limits bzw. nicht regelnde Inverter
                // Bisher ist nicht geklärt ob der Inverter das Limit bestätigt hat
                // Erstmalig aufgetreten bei @knickohr am 28.04.2024 ... l=300 pM=300, p=9
                if (CfgGroupInv->MaxPower > 0) {
                    uint16_t limitPercent = 100 / CfgGroupInv->MaxPower * CfgGroupInv->limit;
                    uint16_t powerPercent = 100 / CfgGroupInv->MaxPower * CfgGroupInv->power;
                    uint16_t delta = abs(limitPercent - powerPercent);
                    if ((delta > 10) && (CfgGroupInv->power > 0)) {
                        _log.addProperty("delta", delta);
                        unsigned long delay = iv->getLastTs(rec) - CfgGroupInv->actionTimestamp;
                        _log.addProperty("delay", delay);
                        if (delay > 30000) {
                            CfgGroupInv->action = SettingZeroExportGroupInverter::Action::doActivePowerContr;
                            _log.addProperty("do", "doActivePowerContr");
                        }
                        if (delay > 60000) {
                            CfgGroupInv->action = SettingZeroExportGroupInverter::Action::doRestart;
                            _log.addProperty("do", "doRestart");
                        }
                    }
                }
            }

            ExportQueue Entry;
            Entry.group = group;
            Entry.inv = inv;
            Entry.id = iv->getIndex();
            putQueue(Entry);

            sendLog();
            clearLog();
            return;
        }
    }
    return;
}

void ZeroExport::onMqttConnect(void) {
    this->mqtt->subscribe("zero/ctrl/#", QOS_2);

    if (!this->cfg->enabled) return;

    this->powerMeter.onMqttConnect();

    // "topic":"userdefined battSoCTopic" oder "userdefinedUTopic"
    for (uint8_t group = 0; group < SettingZeroExport::MaxGroupCnt; group++) {
        if (!this->cfg->groups[group].enabled) continue;

        if ((this->cfg->groups[group].battCfg != SettingZeroExportGroup::BatteryCfg::mqttU) && (this->cfg->groups[group].battCfg != SettingZeroExportGroup::BatteryCfg::mqttSoC)) continue;

        if (!strcmp(this->cfg->groups[group].battTopic, "")) continue;

        this->mqtt->subscribeExtern(String(this->cfg->groups[group].battTopic).c_str(), QOS_2);
    }
}

bool ZeroExport::onMqttMessage(const char* topic, const uint8_t* payload, size_t len)
{
    // Check if ZE is init, when not, directly out of here!
    if (!this->isInitialized) return false;

    bool result = true;

    // FremdTopic "topic":"userdefined power" ist für ZeroExport->Powermeter
    if (!this->powerMeter.onMqttMessage(topic, payload, len))
    {
        // FremdTopic "topic":"userdefined battSoCTopic" oder "userdefinedUTopic" ist für ZeroExport(Batterie)
        if (!onMqttMessageBattery(topic, payload, len))
        {
            // LokalerTopic "topic": ???/zero ist für ZeroExport
            if (!onMqttMessageZeroExport(topic, payload, len))
            {
                result = false;
            }
        }
    }

    sendLog();
    clearLog();

    return result;
}

bool ZeroExport::putQueue(ExportQueue item) {
    if ((this->queueIdxWrite + 1) % MaxQueueEntries == this->queueIdxRead) return false;
    this->queue[this->queueIdxWrite] = item;
    this->queueIdxWrite = (this->queueIdxWrite + 1) % MaxQueueEntries;
    return true;
}

bool ZeroExport::getQueue(ExportQueue *value) {
    bool retval = true;

    *value = this->queue[this->queueIdxRead];
    if (this->queueIdxRead == this->queueIdxWrite)
        retval = false; // queue is empty
    else
        this->queueIdxRead = (this->queueIdxRead + 1) % MaxQueueEntries;

    return retval;
}

void ZeroExport::mqttSubscribe(String gr, String payload) {
    mqttPublish(gr, payload);
    this->mqtt->subscribe(gr.c_str(), QOS_2);
}

void ZeroExport::mqttPublish(String gr, String payload, bool retain) {
    this->mqtt->publish(gr.c_str(), payload.c_str(), retain);
}

bool ZeroExport::onMqttMessageBattery(const char* topic, const uint8_t* payload, size_t len) {
    // check if topic is Fremdtopic
    String baseTopic = String(mqttTopic);

    if (strncmp(topic, baseTopic.c_str(), baseTopic.length()) != 0)
    {

        for (uint8_t group = 0; group < SettingZeroExport::MaxGroupCnt; group++) {
            if (!this->cfg->groups[group].enabled) continue;

            if ((this->cfg->groups[group].battCfg != SettingZeroExportGroup::BatteryCfg::mqttU) && (this->cfg->groups[group].battCfg != SettingZeroExportGroup::BatteryCfg::mqttSoC)) continue;

            if (!strcmp(this->cfg->groups[group].battTopic, "")) continue;

            if (checkIntegerProperty(topic, this->cfg->groups[group].battTopic, payload, len, &this->cfg->groups[group].battValue, &_log))
            {
                String sPayload = String((const char*)payload).substring(0, len);
                DPRINTLN(DBG_INFO, String("ze: mqtt payload ") + sPayload);
                DPRINTLN(DBG_INFO, String("ze: mqtt battvalue ") + String(this->cfg->groups[group].battValue));
                return true;
            }
        }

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
            if (checkBoolProperty(p, "/enabled", payload, len, &this->cfg->groups[topicGroup].enabled, &_log)) return true;
// Reconnect
            // "topic":"???/zero/ctrl/groups/+/sleep"
            if (checkBoolProperty(p, "/sleep", payload, len, &this->cfg->groups[topicGroup].sleep, &_log)) return true;

            // "topic":"???/zero/ctrl/groups/+/pm_ip"
            if (checkCharProperty(p, "/pm_ip", payload, len, this->cfg->groups[topicGroup].pm_src, SettingZeroExportGroup::MaxLengthPmSrc, &_log)) return true;
// Reconnect

            // "topic":"???/zero/ctrl/groups/+/pm_jsonPath"
            if (checkCharProperty(p, "/pm_jsonPath", payload, len, this->cfg->groups[topicGroup].pm_jsonPath, SettingZeroExportGroup::MaxLengthPmJsonPath, &_log)) return true;
// Reconnect

            // "topic":"???/zero/ctrl/groups/+/battery/switch"
            if (checkBoolProperty(p, "/battery/switch", payload, len, &this->cfg->groups[topicGroup].battSwitch, &_log)) return true;

            // "topic":"???/zero/ctrl/groups/+/advanced/setPoint"
            if (checkIntegerProperty(p, "/advanced/setPoint", payload, len, &this->cfg->groups[topicGroup].setPoint, &_log)) return true;

            // "topic":"???/zero/ctrl/groups/+/advanced/powerTolerance"
            if (checkIntegerProperty(p, "/advanced/powerTolerance", payload, len, &this->cfg->groups[topicGroup].powerTolerance, &_log)) return true;

            // "topic":"???/zero/ctrl/groups/+/advanced/powerMax"
            if (checkIntegerProperty(p, "/advanced/powerMax", payload, len, &this->cfg->groups[topicGroup].powerMax, &_log)) return true;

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
                if (checkBoolProperty(p, "/enabled", payload, len, &this->cfg->groups[topicGroup].inverters[topicInverter].enabled, &_log)) return true;

                // "topic":"???/zero/ctrl/groups/+/inverter/+/powerMin"
                if (checkIntegerProperty(p, "/powerMin", payload, len, &this->cfg->groups[topicGroup].inverters[topicInverter].powerMin, &_log)) return true;

                // "topic":"???/zero/ctrl/groups/+/inverter/+/powerMax"
                if (checkIntegerProperty(p, "/powerMax", payload, len, &this->cfg->groups[topicGroup].inverters[topicInverter].powerMax, &_log)) return true;

            }

            return true;
        }
    }

    return false;
}

void ZeroExport::sendLog(void) {
    // Log over Webserial
    if (this->cfg->log_over_webserial) {
        DPRINTLN(DBG_INFO, String("ze: ") + _log.toString());
    }

    // Log over MQTT
    if (this->cfg->log_over_mqtt) {
        this->mqtt->publish("zero/log", _log.toString().c_str(), false);
    }
}

void ZeroExport::clearLog(void) {
    _log.clear();
}
