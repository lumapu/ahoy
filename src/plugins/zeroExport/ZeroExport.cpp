//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)



#include "ZeroExport.h"
#include "ZeroExport_Cfg.h"
#include "../powermeter/Powermeter_Type.h"

#if defined(ENABLE_UTIL_RTCMEMORY)
#include "../../utils/RTCmemory.h"
#endif



ZeroExport::ZeroExport(IApp *app, HmSystem *sys)
    : Component(Type::ZeroExport)
    , app {app}
    , sys {sys}

    , cfg {nullptr}
    , subscriber {
        [this](const uint8_t index, const AhoyLib::InverterField field, const DataManagement::DataPoint& point) { eventInverterDataUpdate(index, field, point); },
        [this](const uint8_t index, const Powermeter_DataField field, const DataManagement::DataPoint& point) { eventPowermeterDataUpdate(index, field, point); }
    }

    , mqttTopic {}
    , mqtt {nullptr}

    , isInitialized {false}

    , lastRun {0}

    // , queue {}
    // , queueIdxWrite {0}
    // , queueIdxRead {0}

    // , pm {nullptr}
    // , bat {nullptr}

    , _log {}

    , groups {}
{
    // this->mutex = xSemaphoreCreateBinaryStatic(&this->mutex_buffer);
    // xSemaphoreGive(this->mutex);
}



void ZeroExport::setup(SettingZeroExport *cfg, Powermeter *pm, Battery *bat, const std::string mqttTopic, PubMqtt *mqtt) {
    this->cfg = cfg;

    // this->pm = pm;
    // this->bat = bat;
    this->mqttTopic = mqttTopic;
    this->mqtt = mqtt;

    // this->mqtt->subscribe("ze/ctrl/#", PubMqtt::QOS_2);

    forEachCfg([this](ZeroExport_Cfg& zeCfg) {
        if (!zeCfg.enabled)
            return true; // continue forEachCfg

// Fix: Nach Änderung der Konfiguration ist pm blockiert, da die ZeCfgs nicht neu initialisiert werden. Daher hier sicherheitshalber pmIsBlocked zurücksetzen, damit die ZeCfgs wieder normal funktionieren.
//        zeCfg.pmIsBlocked = false;

        zeCfg.loopThroughInverters([this, &zeCfg](ZeroExport_Cfg_Inverter *zeCfgInv) {
            this->subscriber.addInverter(zeCfgInv->getId());

            return true; // continue forEachCfg
        });

        return true; // continue forEachCfg
    });

    this->isInitialized = true;
}



void ZeroExport::loop() {
    if ((!this->isInitialized) || (!this->cfg->enabled)) {
        return; // skip when not initialized or not enabled
    }

    this->cleanDeferredCfgDeletes();

    uint32_t Tsp = millis();
    if (Tsp < this->lastRun) {
        return; // skip when it is to fast
    }
    this->lastRun = Tsp + 1000;

    Log.verbose(DebugPrint::Function::ZeroExport, "ze: loop");

    forEachCfg([this, Tsp](ZeroExport_Cfg& zeCfg) {
        if (!zeCfg.enabled) {
            return true; // continue forEachCfg
        }

        do {
            Log.verbose(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d", zeCfg.id, static_cast<uint8_t>(zeCfg.state));
            switch (zeCfg.state) {

                case ZeroExport_State::Done:
                    {
                        zeCfg.state = ZeroExport_State::None;
                        zeCfg.pmIsBlocked = false;
                        Log.verbose(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, inv: *, state: -> None", zeCfg.id, (uint8_t)zeCfg.state);
                    }
                    break; // break switch zeCfg.state Done

                case ZeroExport_State::Action:
                    {
                        zeCfg.loopThroughInverters([this, &zeCfg, Tsp](ZeroExport_Cfg_Inverter *zeCfgInv) {
                            if (!zeCfgInv->enabled) {
                                Log.verbose(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, inv: %d, error: not enabled", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                return true; // continue loopThroughInverters
                            }

                            Inverter *iv = this->sys->findInverterById(zeCfgInv->id);
                            if (iv == nullptr) {
                                Log.warn(DebugPrint::Function::ZeroExport, "loop: cfg: %d, state: %d, inv: %d, error: nullptr", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                return true; // continue loopThroughInverters
                            }

                            switch (zeCfgInv->action) {

                                case ZeroExport_Cfg_Inverter_Action::waitForAck:
                                    Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, inv: %d, action: waitForAck", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                    break; // break switch zeCfgInv->action

                                case ZeroExport_Cfg_Inverter_Action::doTurnOff:
                                    Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, inv: %d, action: doTurnOff", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                    if (iv->setDevControlRequest(HmSubControlCmd::TurnOff)) {
                                        this->app->triggerTickSend(iv->getIndex());
                                        zeCfgInv->waitAck = 120;
                                        zeCfgInv->action = ZeroExport_Cfg_Inverter_Action::waitForAck;
                                        Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, inv: %d, action: doTurnOff -> waitForAck", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                    }
                                    break; // break switch zeCfgInv->action

                                case ZeroExport_Cfg_Inverter_Action::doTurnOn:
                                    Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, inv: %d, action: doTurnOn", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                    if (iv->setDevControlRequest(HmSubControlCmd::TurnOn)) {
                                        this->app->triggerTickSend(iv->getIndex());
                                        zeCfgInv->waitAck = 120;
                                        zeCfgInv->action = ZeroExport_Cfg_Inverter_Action::waitForAck;
                                        Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, inv: %d, action: doTurnOn -> waitForAck", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                    }
                                    break; // break switch zeCfgInv->action

                                case ZeroExport_Cfg_Inverter_Action::doRestart:
                                    Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, inv: %d, action: doRestart", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                    if (iv->setDevControlRequest(HmSubControlCmd::Restart)) {
                                        this->app->triggerTickSend(iv->getIndex());
                                        zeCfgInv->waitAck = 120;
                                        zeCfgInv->action = ZeroExport_Cfg_Inverter_Action::waitForAck;
                                        Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, inv: %d, action: doRestart -> waitForAck", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                    }
                                    break; // break switch zeCfgInv->action

                                case ZeroExport_Cfg_Inverter_Action::doActivePowerContr:
                                    Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, inv: %d, action: doActivePowerContr (%dW)", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id, static_cast<uint16_t>(std::round(zeCfgInv->limitNew)));
                                    if (zeCfgInv->limitNew == zeCfgInv->limit) {
                                        zeCfgInv->action = ZeroExport_Cfg_Inverter_Action::doNone;
                                        Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, inv: %d, action: doActivePowerContr (no new Limit)", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                        break; // break switch zeCfgInv->action
                                    }
#warning("TODO: Turn On/Off")
// if ((iv->checkProducing()) && ((zeCfgInv->limitNew == zeCfgInv->powerMin) || (zeCfgInv->limitNew == (zeCfgInv->MaxPower / 100 * 2)))) {
//     zeCfgInv->countTurnOnOff--;
//     if (zeCfgInv->countTurnOnOff < -5) {
//         zeCfgInv->countTurnOnOff = 0;
//         zeCfgInv->action = ZeroExport_Cfg_Inverter_Action::doTurnOff;
//         Log.info(DebugPrint::Function::ZeroExport, "loop: cfg: %d, state: %d, inv: %d, action: doTurnOff", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
//         break; // break switch zeCfgInv->action
//     }
// }
// if ((!iv->checkProducing()) && (zeCfgInv->limitNew > zeCfgInv->powerMin) && (zeCfgInv->limitNew > (zeCfgInv->MaxPower / 100 * 2))) {
//     zeCfgInv->countTurnOnOff++;
//     if (zeCfgInv->countTurnOnOff > 5) {
//         zeCfgInv->countTurnOnOff = 0;
//         zeCfgInv->action = ZeroExport_Cfg_Inverter_Action::doTurnOn;
//         Log.info(DebugPrint::Function::ZeroExport, "loop: cfg: %d, state: %d, inv: %d, action: doTurnOn", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
//         break; // break switch zeCfgInv->action
//     }
// }
                                    iv->powerLimitSetPoint[0] = static_cast<uint16_t>(std::round(zeCfgInv->limitNew * 10.0));
                                    iv->powerLimitSetPoint[1] = AbsolutNonPersistent;
                                    if (iv->setDevControlRequest(HmSubControlCmd::ActivePowerContr)) {
                                        this->app->triggerTickSend(iv->getIndex());
                                        zeCfgInv->waitAck = 60;
                                        zeCfgInv->action = ZeroExport_Cfg_Inverter_Action::waitForAck;
                                        Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, inv: %d, action: doActivePowerContr (%dW) -> waitForAck", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id, static_cast<uint16_t>(std::round(zeCfgInv->limitNew)));
                                    }
                                    break; // break switch zeCfgInv->action

                                case ZeroExport_Cfg_Inverter_Action::doNone:
                                default:
                                    Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, inv: %d, action: doNone", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                    break; // break switch zeCfgInv->action
                            }

                            return true; // continue loopThroughInverters
                        });

                        zeCfg.state = ZeroExport_State::Done;
                        Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d -> Done", zeCfg.id, (uint8_t)zeCfg.state);
                    }
                    break; // break switch zeCfg.state Action

                case ZeroExport_State::Limit:
                    {
                        int32_t y = 0;
                        switch(zeCfg.pmTarget) {
                            case Powermeter_DataField::PowerL1:
                                y = zeCfg.y.L1;
                                Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, L1 Stellgröße y: %dW", zeCfg.id, (uint8_t)zeCfg.state, y);
                                break; // break switch zeCfg.pmTarget PowerL1
                            case Powermeter_DataField::PowerL2:
                                y = zeCfg.y.L2;
                                Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, L2 Stellgröße y: %dW", zeCfg.id, (uint8_t)zeCfg.state, y);
                                break; // break switch zeCfg.pmTarget PowerL2
                            case Powermeter_DataField::PowerL3:
                                y = zeCfg.y.L3;
                                Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, L3 Stellgröße y: %dW", zeCfg.id, (uint8_t)zeCfg.state, y);
                                break; // break switch zeCfg.pmTarget PowerL3
                            case Powermeter_DataField::PowerSum:
                            default:
                                y = zeCfg.y.Sum;
                                Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, Sum Stellgröße y: %dW", zeCfg.id, (uint8_t)zeCfg.state, y);
                                break; // break switch zeCfg.pmTarget PowerSum
                        }

                        if (y == 0) {
                            zeCfg.state = ZeroExport_State::Done;
                            Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d -> Done", zeCfg.id, (uint8_t)zeCfg.state);
                            break; // break switch zeCfg.state
                        }

                        if (y > 0) {
                            Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, y > 0", zeCfg.id, (uint8_t)zeCfg.state);
                            zeCfg.loopThroughInvertersSorted([this, &zeCfg, &y](ZeroExport_Cfg_Inverter *zeCfgInv) {
                                Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, inv: %d", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                if (!zeCfgInv->enabled) {
                                    Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, inv: %d, not enabled", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                    return true; // continue loopThroughInverters
                                }
                                if (zeCfgInv->waitAck > 0) {
                                    Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, inv: %d, waitAck (%d)", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id, zeCfgInv->waitAck);
                                    return true; // continue loopThroughInverters
                                }
                                if (zeCfgInv->action != ZeroExport_Cfg_Inverter_Action::doNone) {
                                    Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, inv: %d, action != doNone", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                    return true; // continue loopThroughInverters
                                }
                                uint16_t max = zeCfgInv->powerMax;
                                if (max > zeCfgInv->MaxPower) {
                                    max = zeCfgInv->MaxPower;
                                }
                                // if (max > zeCfgInv->powerMaxTemperature) {
                                //     max = zeCfgInv->powerMaxTemperature;
                                // }
                                Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, invId: %d, powerMax: %dW, MaxPower: %dW", zeCfg.id, zeCfgInv->id, zeCfgInv->powerMax, zeCfgInv->MaxPower);
                                if ((zeCfgInv->limit + y) <= max) {
                                    zeCfgInv->limitNew = zeCfgInv->limit + y;
                                    y = 0;
                                } else {
                                    zeCfgInv->limitNew = max;
                                    y = y - (max - zeCfgInv->limit);
                                    // zeCfgInv->limitProzent = 100 / zeCfgInv->MaxPower * max;
                                    zeCfgInv->limitProzent = 100;
                                }
                                Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, invId: %d, limit: %d, limitNew: %d, y: %d", zeCfg.id, zeCfgInv->id, zeCfgInv->limit, zeCfgInv->limitNew, y);
                                zeCfgInv->action = ZeroExport_Cfg_Inverter_Action::doActivePowerContr;
                                Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, set limit of inverter %d to %dW", zeCfg.id, zeCfgInv->id, zeCfgInv->limitNew);
                                zeCfg.state = ZeroExport_State::Action;
                                if (y == 0) return false; // break loopThroughInverters, work is done
                                return true; // continue loopThroughInverters
                            }, zeCfg.prioFunction, true);
                        }

                        if (y < 0) {
                            Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, y < 0", zeCfg.id, (uint8_t)zeCfg.state);
                            zeCfg.loopThroughInvertersSorted([this, &zeCfg, &y](ZeroExport_Cfg_Inverter *zeCfgInv) {
                                Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, inv: %d", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                if (!zeCfgInv->enabled) {
                                    Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, inv: %d, not enabled", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                    return true; // continue loopThroughInverters
                                }
                                if (zeCfgInv->waitAck > 0) {
                                    Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, inv: %d, waitAck (%d)", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id, zeCfgInv->waitAck);
                                    return true; // continue loopThroughInverters
                                }
                                if (zeCfgInv->action != ZeroExport_Cfg_Inverter_Action::doNone) {
                                    Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, inv: %d, action != doNone", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                    return true; // continue loopThroughInverters
                                }
                                uint16_t min = zeCfgInv->powerMin;
                                if (min < zeCfgInv->MaxPower / 100 * 2) {
                                    min = zeCfgInv->MaxPower / 100 * 2;
                                }
                                Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, invId: %d, powerMin: %dW, MinPower: %dW", zeCfg.id, zeCfgInv->id, zeCfgInv->powerMin, (zeCfgInv->MaxPower / 100 * 2));
                                if ((zeCfgInv->limit + y) >= min) {
                                    zeCfgInv->limitNew = zeCfgInv->limit + y;
                                    y = 0;
                                } else {
                                    zeCfgInv->limitNew = min;
                                    y = y - (zeCfgInv->limit - min);
                                    // zeCfgInv->limitProzent = 100 / zeCfgInv->MaxPower * min;
                                    zeCfgInv->limitProzent = 0;
                                }
                                Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, invId: %d, limit: %d, limitNew: %d, y: %d", zeCfg.id, zeCfgInv->id, zeCfgInv->limit, zeCfgInv->limitNew, y);
                                zeCfgInv->action = ZeroExport_Cfg_Inverter_Action::doActivePowerContr;
                                Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, set limit of inverter %d to %dW", zeCfg.id, zeCfgInv->id, zeCfgInv->limitNew);
                                zeCfg.state = ZeroExport_State::Action;
                                if (y == 0) return false; // break loopThroughInverters, work is done
                                return true; // continue loopThroughInverters
                            }, zeCfg.prioFunction, false);
                        }
                        if (zeCfg.state == ZeroExport_State::Limit) {
                            zeCfg.state = ZeroExport_State::None;
                        }
                    }
                    break; // break switch zeCfg.state Limit

                case ZeroExport_State::Calc:
                    {
                        // Führungsgröße w in Watt
                        ZeroExport_PowerData w = {0, 0, 0, 0};
                        w.Sum = zeCfg.setPoint;
                        w.L1 = zeCfg.setPoint;
                        w.L2 = zeCfg.setPoint;
                        w.L3 = zeCfg.setPoint;
                        Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, w.Sum: %dW, w.L1: %dW, w.L2: %dW, w.L3: %dW", zeCfg.id, (uint8_t)zeCfg.state, w.Sum, w.L1, w.L2, w.L3);

                        // Regelgröße x in Watt
                        ZeroExport_PowerData x = {0, 0, 0, 0};
                        switch (zeCfg.pmFunction) {
                            case ZeroExport_PowerFunction::GetPowerMin:
                                x.Sum = zeCfg.getPowerMin(Powermeter_DataField::PowerSum);
                                x.L1 = zeCfg.getPowerMin(Powermeter_DataField::PowerL1);
                                x.L2 = zeCfg.getPowerMin(Powermeter_DataField::PowerL2);
                                x.L3 = zeCfg.getPowerMin(Powermeter_DataField::PowerL3);
                                break;
                            case ZeroExport_PowerFunction::GetPowerMax:
                                x.Sum = zeCfg.getPowerMax(Powermeter_DataField::PowerSum);
                                x.L1 = zeCfg.getPowerMax(Powermeter_DataField::PowerL1);
                                x.L2 = zeCfg.getPowerMax(Powermeter_DataField::PowerL2);
                                x.L3 = zeCfg.getPowerMax(Powermeter_DataField::PowerL3);
                                break;
                            case ZeroExport_PowerFunction::GetPowerAvg:
                                x.Sum = zeCfg.getPowerAvg(Powermeter_DataField::PowerSum);
                                x.L1 = zeCfg.getPowerAvg(Powermeter_DataField::PowerL1);
                                x.L2 = zeCfg.getPowerAvg(Powermeter_DataField::PowerL2);
                                x.L3 = zeCfg.getPowerAvg(Powermeter_DataField::PowerL3);
                                break;
                            case ZeroExport_PowerFunction::GetPower:
                            default:
                                x.Sum = zeCfg.getPower(Powermeter_DataField::PowerSum);
                                x.L1 = zeCfg.getPower(Powermeter_DataField::PowerL1);
                                x.L2 = zeCfg.getPower(Powermeter_DataField::PowerL2);
                                x.L3 = zeCfg.getPower(Powermeter_DataField::PowerL3);
                                break;
                        }
                        Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, x.Sum: %dW, x.L1: %dW, x.L2: %dW, x.L3: %dW", zeCfg.id, (uint8_t)zeCfg.state, x.Sum, x.L1, x.L2, x.L3);

                        // Regelabweichung e in Watt
                        ZeroExport_PowerData e = {0, 0, 0, 0};
                        e.Sum = w.Sum - x.Sum;
                        e.L1 = w.L1 - x.L1;
                        e.L2 = w.L2 - x.L2;
                        e.L3 = w.L3 - x.L3;
                        zeCfg.e.Sum = e.Sum;
                        zeCfg.e.L1 = e.L1;
                        zeCfg.e.L2 = e.L2;
                        zeCfg.e.L3 = e.L3;
                        // // Keine Regelung innerhalb der Toleranzgrenzen
                        // if ((e.Sum < zeCfg.powerTolerance) && (e.Sum > -zeCfg.powerTolerance)) e.Sum = 0;
                        // if ((e.L1 < zeCfg.powerTolerance) && (e.L1 > -zeCfg.powerTolerance)) e.L1 = 0;
                        // if ((e.L2 < zeCfg.powerTolerance) && (e.L2 > -zeCfg.powerTolerance)) e.L2 = 0;
                        // if ((e.L3 < zeCfg.powerTolerance) && (e.L3 > -zeCfg.powerTolerance)) e.L3 = 0;
                        Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, e.Sum: %dW, e.L1: %dW, e.L2: %dW, e.L3: %dW", zeCfg.id, (uint8_t)zeCfg.state, e.Sum, e.L1, e.L2, e.L3);
                        // if ((e.Sum == 0) && (e.L1 == 0) && (e.L2 == 0) && (e.L3 == 0)) {
                        //     Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, Regelabweichung is within tolerance, skip regulation", zeCfg.id, (uint8_t)zeCfg.state);
                        //     break;
                        // }

                        // Regelparameter
                        float Kp = zeCfg.Kp;
                        float Ki = zeCfg.Ki;
                        float Kd = zeCfg.Kd;
                        unsigned long Ta = Tsp - zeCfg.lastRefresh;
                        zeCfg.lastRefresh = Tsp;
                        if (Ta == 0) {
                            Ta = 1;
                            Log.error(DebugPrint::Function::ZeroExport, "loop: cfg: %d, state: %d, Ta was 0, set to 1 to avoid division by zero", zeCfg.id, (uint8_t)zeCfg.state);
                        }
                        Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, Kp: %.1f%, Ki: %.1f%, Kd: %.1f%, Ta: %dms", zeCfg.id, (uint8_t)zeCfg.state, Kp, Ki, Kd, Ta);
                        if (Kd > 0) {
                            Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, eOld.Sum: %dW, eOld.L1: %dW, eOld.L2: %dW, eOld.L3: %dW", zeCfg.id, (uint8_t)zeCfg.state, zeCfg.eOld.Sum, zeCfg.eOld.L1, zeCfg.eOld.L2, zeCfg.eOld.L3);
                        }
                        if (Ki > 0) {
                            zeCfg.eSum.Sum += e.Sum;
                            zeCfg.eSum.L1 += e.L1;
                            zeCfg.eSum.L2 += e.L2;
                            zeCfg.eSum.L3 += e.L3;
                            // Begrenzung eSum
                            if (zeCfg.eSum.Sum > 300000) zeCfg.eSum.Sum = 300000;
                            if (zeCfg.eSum.Sum < -300000) zeCfg.eSum.Sum = -300000;
                            if (zeCfg.eSum.L1 > 100000) zeCfg.eSum.L1 = 100000;
                            if (zeCfg.eSum.L1 < -100000) zeCfg.eSum.L1 = -100000;
                            if (zeCfg.eSum.L2 > 100000) zeCfg.eSum.L2 = 100000;
                            if (zeCfg.eSum.L2 < -100000) zeCfg.eSum.L2 = -100000;
                            if (zeCfg.eSum.L3 > 100000) zeCfg.eSum.L3 = 100000;
                            if (zeCfg.eSum.L3 < -100000) zeCfg.eSum.L3 = -100000;
                            Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, eSum.Sum: %dW, eSum.L1: %dW, eSum.L2: %dW, eSum.L3: %dW", zeCfg.id, (uint8_t)zeCfg.state, zeCfg.eSum.Sum, zeCfg.eSum.L1, zeCfg.eSum.L2, zeCfg.eSum.L3);
                        }

                        // Regler P
                        ZeroExport_PowerData yP = {0, 0, 0, 0};
                        if (Kp > 0) {
                            yP.Sum = Kp * -0.01 * e.Sum;
                            yP.L1 = Kp * -0.01 * e.L1;
                            yP.L2 = Kp * -0.01 * e.L2;
                            yP.L3 = Kp * -0.01 * e.L3;
                            Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, yP.Sum: %dW, yP.L1: %dW, yP.L2: %dW, yP.L3: %dW", zeCfg.id, (uint8_t)zeCfg.state, yP.Sum, yP.L1, yP.L2, yP.L3);
                        }

                        // Regler I
                        ZeroExport_PowerData yI = {0, 0, 0, 0};
                        if (Ki > 0) {
                            yI.Sum = Ki * -0.001 * Ta * zeCfg.eSum.Sum;
                            yI.L1 = Ki * -0.001 * Ta * zeCfg.eSum.L1;
                            yI.L2 = Ki * -0.001 * Ta * zeCfg.eSum.L2;
                            yI.L3 = Ki * -0.001 * Ta * zeCfg.eSum.L3;
                            Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, yI.Sum: %dW, yI.L1: %dW, yI.L2: %dW, yI.L3: %dW", zeCfg.id, (uint8_t)zeCfg.state, yI.Sum, yI.L1, yI.L2, yI.L3);
                        }

                        // Regler D
                        ZeroExport_PowerData yD = {0, 0, 0, 0};
                        if (Kd > 0) {
                            yD.Sum = Kd * -0.001 * (e.Sum - zeCfg.eOld.Sum) / Ta;
                            yD.L1 = Kd * -0.001 * (e.L1 - zeCfg.eOld.L1) / Ta;
                            yD.L2 = Kd * -0.001 * (e.L2 - zeCfg.eOld.L2) / Ta;
                            yD.L3 = Kd * -0.001 * (e.L3 - zeCfg.eOld.L3) / Ta;
                            zeCfg.eOld.Sum = e.Sum;
                            zeCfg.eOld.L1 = e.L1;
                            zeCfg.eOld.L2 = e.L2;
                            zeCfg.eOld.L3 = e.L3;
                            Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, yD.Sum: %dW, yD.L1: %dW, yD.L2: %dW, yD.L3: %dW", zeCfg.id, (uint8_t)zeCfg.state, yD.Sum, yD.L1, yD.L2, yD.L3);
                        }

                        // Stellgröße y in W
                        ZeroExport_PowerData y = {0, 0, 0, 0};
                        y.Sum = yP.Sum + yI.Sum + yD.Sum;
                        y.L1 = yP.L1 + yI.L1 + yD.L1;
                        y.L2 = yP.L2 + yI.L2 + yD.L2;
                        y.L3 = yP.L3 + yI.L3 + yD.L3;
                        // Begrenzung yMin (Toleranz)
                        if ((y.Sum < zeCfg.powerTolerance) && (y.Sum > -zeCfg.powerTolerance)) y.Sum = 0;
                        if ((y.L1 < zeCfg.powerTolerance) && (y.L1 > -zeCfg.powerTolerance)) y.L1 = 0;
                        if ((y.L2 < zeCfg.powerTolerance) && (y.L2 > -zeCfg.powerTolerance)) y.L2 = 0;
                        if ((y.L3 < zeCfg.powerTolerance) && (y.L3 > -zeCfg.powerTolerance)) y.L3 = 0;
                        // Begrenzung yMax
                        if (y.Sum > 300000) y.Sum = 300000;
                        if (y.Sum < -300000) y.Sum = -300000;
                        if (y.L1 > 100000) y.L1 = 100000;
                        if (y.L1 < -100000) y.L1 = -100000;
                        if (y.L2 > 100000) y.L2 = 100000;
                        if (y.L2 < -100000) y.L2 = -100000;
                        if (y.L3 > 100000) y.L3 = 100000;
                        if (y.L3 < -100000) y.L3 = -100000;
                        zeCfg.y.Sum = y.Sum;
                        zeCfg.y.L1 = y.L1;
                        zeCfg.y.L2 = y.L2;
                        zeCfg.y.L3 = y.L3;
                        Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: %d, y.Sum: %dW, y.L1: %dW, y.L2: %dW, y.L3: %dW", zeCfg.id, (uint8_t)zeCfg.state, y.Sum, y.L1, y.L2, y.L3);

                        zeCfg.state = ZeroExport_State::Limit;
                    }
                    break; // break switch zeCfg.state Calc

                case ZeroExport_State::None:
                default:
                    {
                        Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: None", zeCfg.id);
                        bool init = false;
                        zeCfg.loopThroughInverters([this, &zeCfg, &init](ZeroExport_Cfg_Inverter *zeCfgInv) {

                            if (!zeCfgInv->enabled) {
                                return true; // continue loopThroughInverters
                            }

                            Inverter *iv = this->sys->findInverterById(zeCfgInv->id);
                            if (iv == nullptr) {
                                return true; // continue loopThroughInverters
                            }

#warning("TODO: Ignore offline Inverters")
// if (!iv->checkAvailable()) {
//     zeCfgInv->waitAck = 255;
// }

                            if (iv->info.powerCapacity > 0) {
                                // Info: Es dauert bis info.powerCapacity des Inverters verfügbar ist.
                                zeCfgInv->MaxPower = iv->info.powerCapacity;
                                Log.info(DebugPrint::Function::ZeroExport, "loop: cfg: %d, inv: %d, powerCapacity from inverter info: %dW", zeCfg.id, zeCfgInv->id, zeCfgInv->MaxPower);
                            }
                            #if defined(ENABLE_UTIL_RTCMEMORY)
                            else {
                                RTCmemory::instance().read([&zeCfg, &zeCfgInv, iv](const RTCstorage& data) {
                                    if(iv->getIndex() < MaxRtcStorageInverter) {
                                        zeCfgInv->MaxPower = data.ivMaxCapacity[iv->getIndex()];
                                        Log.info(DebugPrint::Function::ZeroExport, "loop: cfg: %d, inv: %d, powerCapacity from RTCmemory: %dW", zeCfg.id, zeCfgInv->id, zeCfgInv->MaxPower);
                                    }
                                });
                            }
                            #endif /*ENABLE_UTIL_RTCMEMORY*/

                            if (iv->info.powerCapacity == 0) {
                                init = true;
                                Log.info(DebugPrint::Function::ZeroExport, "loop: cfg: %d, wait for inverter: %d", zeCfg.id, zeCfgInv->id);
                            }
                            return true; // continue loopThroughInverters
                        });

                        if (zeCfg.pmIsChanged && !init) {
                            Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state: None->Calc", zeCfg.id);
                            zeCfg.state = ZeroExport_State::Calc;
                            zeCfg.pmIsBlocked = true;
                        }
                    }
                    break; // break switch zeCfg.state None
            }

        } while (zeCfg.state != ZeroExport_State::None);

        return true; // continue forEachCfg
    });



//     ExportQueue Queue;
//     if (!getQueue(&Queue))
//         return; // skip if queue is empty

//     if (this->cfg->debug)
//         Log.info(DebugPrint::Function::ZeroExport, "loop: Queue: %d items", this->getQueueItems());

//     // Load Data group
//     ZeroExportGroup *CfgGroup = findCfgById(Queue.group);
//     if (CfgGroup == nullptr) {
//         if (this->cfg->debug)
//             Log.error(DebugPrint::Function::ZeroExport, "group %d not found", Queue.group);
//         return; // skip wenn group not found
//     }

//     // Load Data group iv
//     ZeroExportGroupInverter *CfgGroupInv = CfgGroup->findInverterById(Queue.inv);
//     if (CfgGroupInv == nullptr) {
//         if (this->cfg->debug)
//             Log.error(DebugPrint::Function::ZeroExport, "group %d, iv %d not found", Queue.group, Queue.inv);
//         return; // skip wenn groupInv not found
//     }

//     if (this->cfg->debug)
//         Log.info("pm: loop: group: %d iv: %d", CfgGroupInv->id);

//     // Load Data inverter
//     Inverter *iv = this->sys->findInverterById(Queue.id);
//     if (iv == nullptr) {
//         if (this->cfg->debug)
//             Log.error(DebugPrint::Function::ZeroExport, "group %d, iv %d, iv cfg %d not found", Queue.group, Queue.inv, Queue.id);
//         return; // skip wenn inverter config not found
//     }

//     _log.addProperty("g", Queue.group);
//     _log.addProperty("i", Queue.inv);

//     // Check Data->iv
//     if (!iv->checkAvailable()) {
//         if (this->cfg->debug) {
//             _log.addProperty("nA", "!isAvailable");
//             sendLog();
//         }
//         clearLog();
//         return;
//     }

//     // Check Data->waitAck
//     if (CfgGroupInv->waitAck > 0) {
//         if (this->cfg->debug) {
//             _log.addProperty("wA", CfgGroupInv->waitAck);
//             sendLog();
//         }
//         clearLog();
//         return;
//     }

//     CfgGroup->powerL1 = 0;
//     CfgGroup->powerL2 = 0;
//     CfgGroup->powerL3 = 0;
//     CfgGroup->powerSum = 0;

//     uint16_t groupPower = 0;
//     uint16_t groupLimit = 0;
//     forEachCfg([iv, &groupPower, &groupLimit, &CfgGroup, &CfgGroupInv](ZeroExportGroup& grp) {
//         ZeroExportGroupInverter *giv = grp.findInverterById(iv->getIndex());
//         if (giv != nullptr) {
//             groupPower += giv->power;  // Calc Data->groupPower
//             switch(CfgGroupInv->invPmTarget) {
//                 case Powermeter_DataField::PowerL1:
//                     CfgGroup->powerL1 += giv->power;
//                     break;
//                 case Powermeter_DataField::PowerL2:
//                     CfgGroup->powerL2 += giv->power;
//                     break;
//                 case Powermeter_DataField::PowerL3:
//                     CfgGroup->powerL3 += giv->power;
//                     break;
//                 default:
//                     CfgGroup->powerSum += giv->power;
//                     break;
//             }
//             groupLimit += giv->limit;  // Calc Data->groupLimit
//         }
// //         else
// //            Log.info(DebugPrint::Function::ZeroExport, "iv-id: %d not found in group-id: %d", iv->getIndex(), grp->id);
//         return true;
//     });

//     _log.addProperty("gP", groupPower);
//     _log.addProperty("gL", groupLimit);

//     // Batteryprotection
//     if (CfgGroup->batEnabled == true) {
//         BatteryCfg *batCfg = this->bat->findCfgById(CfgGroup->batId);
//         if(batCfg == nullptr) {
//             // TODO: Switch WR off. Alarm.
// //            CfgGroup->enabled = false;
//             CfgGroup->mainSwitch = false;
//             Log.error(DebugPrint::Function::ZeroExport, "loop: iv: %d bat: %d not found.", CfgGroupInv->id, batCfg->id);
//             return;
//         }
//         if(batCfg->enabled != true) {
//             // TODO: Errorhandling
//             CfgGroup->mainSwitch = false;
//             Log.error(DebugPrint::Function::ZeroExport, "loop: iv: %d bat: %d disabled.", CfgGroupInv->id, batCfg->id);
//             return;
//         }
//         CfgGroup->mainSwitch = batCfg->mainSwitch;
//     } else {
//         CfgGroup->mainSwitch = true;
//     }

//     Log.info(DebugPrint::Function::ZeroExport, "loop: iv: %d bat: %d", CfgGroupInv->id, (uint8_t)CfgGroup->mainSwitch);

//     // Controller

//     // Powermeter
//     // PowermeterCfg *pmCfg = this->pm->findCfgById(CfgGroup->pmId);
//     // if(pmCfg == nullptr) {
//     //     // TODO: Switch WR off. Alarm.
//     //     CfgGroup->enabled = false;
//     //     Log.error(DebugPrint::Function::ZeroExport, "loop: iv: %d pm: %d not found.", CfgGroupInv->id, CfgGroup->pmId);
//     //     return;
//     // }
//     // if(pmCfg->enabled != true) {
//     //     // TODO: Errorhandling
//     //     Log.error(DebugPrint::Function::ZeroExport, "loop: iv: %d pm: %d disabled.", CfgGroupInv->id, pmCfg->id);
//     //     return;
//     // }
//     // Log.info(DebugPrint::Function::ZeroExport, "loop: iv: %d pm: %f", CfgGroupInv->id, pmCfg->powerSum);

//     // Führungsgröße w in Watt
//     int16_t w = CfgGroup->setPoint;
//     _log.addProperty("w", w);

//     // Powermeter
// //    if (pmCfg->powerNew < pmCfg->powerBufferMax)
// //    if (pmCfg->powerNew < CfgGroupInv->invPmNewValues)
//     if (CfgGroup->getPowerNewValues(CfgGroupInv->invPmTarget) < CfgGroupInv->invPmNewValues)
//         return;

//     // Get Regelgröße x in Watt
//     int16_t x = 0;
//     switch (CfgGroupInv->invPmGetPower) {
//         case PowermeterCfg::GetPowerType::GetPowerMin:
//             x = CfgGroup->getPowerMin(CfgGroupInv->invPmTarget);
//             break;
//         case PowermeterCfg::GetPowerType::GetPowerMax:
//             x = CfgGroup->getPowerMax(CfgGroupInv->invPmTarget);
//             break;
//         case PowermeterCfg::GetPowerType::GetPowerAvg:
//             x = CfgGroup->getPowerAvg(CfgGroupInv->invPmTarget);
//             break;
//         default:
//             x = CfgGroup->getPower(CfgGroupInv->invPmTarget);
//             break;
//     }
//     _log.addProperty("x", x);

//     // Berechne Regelabweichung e in Watt
//     int16_t e = w - x;
//     switch (CfgGroupInv->invPmTarget) {
//         case Powermeter_DataField::PowerL1:
//             CfgGroup->RegelabweichungL1 = e;
//             break;
//         case Powermeter_DataField::PowerL2:
//             CfgGroup->RegelabweichungL2 = e;
//             break;
//         case Powermeter_DataField::PowerL3:
//             CfgGroup->RegelabweichungL3 = e;
//             break;
//         default:
//             CfgGroup->RegelabweichungSum = e;
//             break;
//     }
//     _log.addProperty("e", e);

//     // Keine Regelung innerhalb der Toleranzgrenzen
//     if ((e < CfgGroup->powerTolerance) && (e > -CfgGroup->powerTolerance)) {
//         e = 0;
//         _log.addProperty("eK", e);
//         sendLog();
//         clearLog();
//         return;
//     }

//     // Regler
//     float Kp = CfgGroup->Kp * -0.01;
//     float Ki = CfgGroup->Ki * -0.001;
//     float Kd = CfgGroup->Kd * -0.001;
//     unsigned long Ta = Tsp - CfgGroup->lastRefresh;
//     if (Ta == 0) {
//         _log.addProperty("Error", "Ta = 0 -> Ta = 1");
//         Ta = 1;
//     }
//     CfgGroup->lastRefresh = Tsp;
//     int16_t yP = Kp * e;
//     CfgGroup->eSum += e;
// // TODO: if (eSum > ?) eSum = ??;
// // TODO: if (eSum < ?) eSum = ??;
//     int16_t yI = Ki * Ta * CfgGroup->eSum;
//     int16_t yD = Kd * (e - CfgGroup->eOld) / Ta;

//     if (this->cfg->debug) {
//         _log.addProperty("Kp", Kp);
//         _log.addProperty("Ki", Ki);
//         _log.addProperty("Kd", Kd);
//         _log.addProperty("Ta", Ta);
//         _log.addProperty("yP", yP);
//         _log.addProperty("yI", yI);
//         _log.addProperty("eSum", CfgGroup->eSum);
//         _log.addProperty("yD", yD);
//         _log.addProperty("eOld", CfgGroup->eOld);
//     }

//     CfgGroup->eOld = e;
//     int16_t y = yP + yI + yD;

//     _log.addProperty("y", y);

//     // Regelbegrenzung
//     // TODO: Hier könnte man den maximalen Sprung begrenzen

//     // Stellgröße y in W
//     CfgGroupInv->limitNew += y;

//     // Check

//     if (CfgGroupInv->action == ZeroExportGroupInverter::Action::doNone) {
//         if ((CfgGroup->mainSwitch == true) && (CfgGroupInv->limitNew > CfgGroupInv->powerMin) && (CfgGroupInv->power == 0) && (this->cfg->sleep != true) && (CfgGroup->sleep != true)) {
//             if (CfgGroupInv->actionTimer < 0) CfgGroupInv->actionTimer = 0;
//             if (CfgGroupInv->actionTimer == 0) CfgGroupInv->actionTimer = 1;
//             if (CfgGroupInv->actionTimer > 10) {
//                 CfgGroupInv->action = ZeroExportGroupInverter::Action::doTurnOn;
//                 _log.addProperty("do", "doTurnOn");
//             }
//         }
//         if ((CfgGroupInv->turnOff) && (CfgGroupInv->limitNew <= 0) && (CfgGroupInv->power > 0)) {
//             if (CfgGroupInv->actionTimer > 0) CfgGroupInv->actionTimer = 0;
//             if (CfgGroupInv->actionTimer == 0) CfgGroupInv->actionTimer = -1;
//             if (CfgGroupInv->actionTimer < 30) {
//                 CfgGroupInv->action = ZeroExportGroupInverter::Action::doTurnOff;
//                 _log.addProperty("do", "doTurnOff");
//             }
//         }
//         if (((CfgGroup->mainSwitch == false) || (this->cfg->sleep == true) || (CfgGroup->sleep == true)) && (CfgGroupInv->power > 0)) {
//             CfgGroupInv->action = ZeroExportGroupInverter::Action::doTurnOff;
//             _log.addProperty("do", "sleep");
//         }
//     }
//     _log.addProperty("doT", (uint8_t)CfgGroupInv->action);

//     if (CfgGroupInv->action == ZeroExportGroupInverter::Action::doNone) {
//         _log.addProperty("l", CfgGroupInv->limit);
//         _log.addProperty("ln", CfgGroupInv->limitNew);

//         // groupMax
//         uint16_t otherIvLimit = groupLimit - CfgGroupInv->limit;
//         if ((otherIvLimit + CfgGroupInv->limitNew) > CfgGroup->powerMax) {
//             CfgGroupInv->limitNew = CfgGroup->powerMax - otherIvLimit;
//         }
//         if (this->cfg->debug) {
//             _log.addProperty("gPM", CfgGroup->powerMax);
//         }

//         // PowerMax
//         uint16_t powerMax = 100;
//         if (CfgGroupInv->MaxPower > 100) powerMax = CfgGroupInv->MaxPower;
//         if (CfgGroupInv->powerMax < powerMax) powerMax = CfgGroupInv->powerMax;
//         if (CfgGroupInv->limitNew > powerMax) CfgGroupInv->limitNew = powerMax;

//         // PowerMin
//         uint16_t powerMin = CfgGroupInv->MaxPower / 100 * 2;
//         if (CfgGroupInv->powerMin > powerMin) powerMin = CfgGroupInv->powerMin;
//         if (CfgGroupInv->limitNew < powerMin) CfgGroupInv->limitNew = powerMin;

//         // Sleep
//         if (this->cfg->sleep || CfgGroup->sleep) CfgGroupInv->limitNew = powerMin;

//         // Standby -> PowerMin
//         if (CfgGroupInv->power == 0) CfgGroupInv->limitNew = powerMin;

//         // Mindeständerung GroupWrLimitMinDiff
//         if ((CfgGroupInv->limitNew < (CfgGroupInv->limit + GroupWrLimitMinDiff)) && (CfgGroupInv->limitNew > (CfgGroupInv->limit - GroupWrLimitMinDiff))) CfgGroupInv->limitNew = CfgGroupInv->limit;

//         if (CfgGroupInv->limit != CfgGroupInv->limitNew) CfgGroupInv->action = ZeroExportGroupInverter::Action::doActivePowerContr;

//         if ((CfgGroupInv->limit == powerMin) && (CfgGroupInv->power == 0)) {
//             CfgGroupInv->action = ZeroExportGroupInverter::Action::doNone;
//             if (!this->cfg->debug) {
//                 clearLog();
//                 return;
//             }
//         }

//         //            CfgGroupInv->actionTimer = 0;
//         // TODO: Timer stoppen wenn Limit gesetzt wird.
//         _log.addProperty("lN", CfgGroupInv->limitNew);

//         CfgGroupInv->limit = CfgGroupInv->limitNew;
//     }

//     // doAction
//     _log.addProperty("a", (uint8_t)CfgGroupInv->action);
//     bool triggerSend = false;
//     switch (CfgGroupInv->action) {
//         case ZeroExportGroupInverter::Action::doRestart:
//             if (iv->setDevControlRequest(Restart)) {
//                 this->app->triggerTickSend(iv->getIndex());
//                 CfgGroupInv->waitAck = 120;
//                 CfgGroupInv->action = ZeroExportGroupInverter::Action::doNone;
//                 CfgGroupInv->actionTimer = 0;
//                 CfgGroupInv->actionTimestamp = Tsp;
//                 triggerSend = true;
//             }
//             break;
//         case ZeroExportGroupInverter::Action::doTurnOn:
//             if (iv->setDevControlRequest(TurnOn)) {
//                 this->app->triggerTickSend(iv->getIndex());
//                 CfgGroupInv->waitAck = 120;
//                 CfgGroupInv->action = ZeroExportGroupInverter::Action::doNone;
//                 CfgGroupInv->actionTimer = 0;
//                 CfgGroupInv->actionTimestamp = Tsp;
//                 triggerSend = true;
//             }
//             break;
//         case ZeroExportGroupInverter::Action::doTurnOff:
//             if (iv->setDevControlRequest(TurnOff)) {
//                 this->app->triggerTickSend(iv->getIndex());
//                 CfgGroupInv->waitAck = 120;
//                 CfgGroupInv->action = ZeroExportGroupInverter::Action::doNone;
//                 CfgGroupInv->actionTimer = 0;
//                 CfgGroupInv->actionTimestamp = Tsp;
//                 triggerSend = true;
//             }
//             break;
//         case ZeroExportGroupInverter::Action::doActivePowerContr:
//             iv->powerLimit[0] = static_cast<uint16_t>(std::round(CfgGroupInv->limit * 10.0));
//             iv->powerLimit[1] = AbsolutNonPersistent;
//             if (iv->setDevControlRequest(ActivePowerContr)) {
//                 this->app->triggerTickSend(iv->getIndex());
//                 CfgGroupInv->waitAck = 60;
//                 CfgGroupInv->action = ZeroExportGroupInverter::Action::doNone;
//                 CfgGroupInv->actionTimer = 0;
//                 CfgGroupInv->actionTimestamp = Tsp;
//                 triggerSend = true;
//             }
//             break;
//         default:
//             break;
//     }

//     if(triggerSend) {
//         app->triggerTickSend(iv->getIndex());
//     }

// //    // MQTT - Inverter
// //    if (this->mqtt->isConnected()) {
// //        mqttPublish(String("zero/state/groups/" + String(Queue.group) + "/inverter/" + String(Queue.inv)).c_str(), _log.toString().c_str());
// // TODO: Pointerfehler
// //    }

//     sendLog();
//     clearLog();

    return;
}



void ZeroExport::tickSecond() {
    if ((!this->isInitialized) || (!this->cfg->enabled)) {
        return; // skip ze diabled or not enabled
    }

    forEachCfg([](ZeroExport_Cfg& zeCfg) {
        if (!zeCfg.enabled) {
            return true; // continue forEachCfg, skip group
        }

        zeCfg.loopThroughInverters([&zeCfg](ZeroExport_Cfg_Inverter *zeCfgInv) {
            if (zeCfgInv == nullptr) {
                return true; // continue loopThroughInverters, skip nullptr inverter
            }

            if (!zeCfgInv->enabled) {
                return true; // continue loopThroughInverters, skip disabled inverter
            }

            // Finish doActivePowerContr or doPowerOn or doPowerOff or doReboot
            if (zeCfgInv->waitAck > 0) {
                zeCfgInv->waitAck--;
Log.info(DebugPrint::Function::ZeroExport, "ticSecond: cfg: %d, invId: %d, waitAck: %d", zeCfg.id, zeCfgInv->id, zeCfgInv->waitAck);
                if (zeCfgInv->waitAck == 0) {
                    zeCfgInv->limit = zeCfgInv->limitNew;
                    zeCfgInv->limitProzent = (uint8_t)((uint16_t)100 / zeCfgInv->MaxPower * zeCfgInv->limit);
                    zeCfgInv->action = ZeroExport_Cfg_Inverter_Action::doNone;
Log.info(DebugPrint::Function::ZeroExport, "tickSecond: cfg: %d, invId: %d, manuACK waitAck: %d, limit: %d, limitProzent: %d, Action: %d", zeCfg.id, zeCfgInv->id, zeCfgInv->waitAck, zeCfgInv->limit, zeCfgInv->limitProzent, zeCfgInv->action);
                }
            }

            return true; // continue loopThroughInverters
        });

        return true; // continue forEachCfg
    });
}



// TODO: Delete
void ZeroExport::tickMidnight(void) {
    // if ((!this->isInitialized) || (!this->cfg->enabled))
    //     return;

    // forEachCfg([](ZeroExportGroup& grp) {
    //     if (!grp.enabled)
    //         return true; // skip group

    //     grp.loopThroughInverters([](ZeroExportGroupInverter *inv) {
    //         if (inv == nullptr)
    //             return true;

    //         if (!inv->enabled)
    //             return true;

    //         inv->action = ZeroExport_Cfg_Inverter_Action::doRestart;
    //         return true;
    //     });

    //     return true;
    // });
}



void ZeroExport::eventAckSetLimit(Inverter *iv) {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip ze diabled or not enabled

    forEachCfg([this, iv](ZeroExport_Cfg& zeCfg) {
        if (!zeCfg.enabled)
            return true; // continue forEachCfg, skip group

        zeCfg.loopThroughInverters([this, iv, &zeCfg](ZeroExport_Cfg_Inverter *zeCfgInv) {
            if (zeCfgInv == nullptr)
                return true; // continue loopThroughInverters, skip nullptr inverter

            if (iv->getIndex() != (uint8_t)zeCfgInv->id)
                return true; // continue loopThroughInverters, skip wrong inverter

            if (!zeCfgInv->enabled)
                return true; // continue loopThroughInverters, skip disabled inverter

            // Finish doActivePowerContr
            zeCfgInv->waitAck = 0;
            zeCfgInv->limit = zeCfgInv->limitNew;
            if (zeCfgInv->MaxPower > 0) {
                zeCfgInv->limitProzent = (uint8_t)((uint16_t)100 * zeCfgInv->limit / zeCfgInv->MaxPower);
            } else {
                zeCfgInv->limitProzent = 0;
            }
            zeCfgInv->action = ZeroExport_Cfg_Inverter_Action::doNone;
if (zeCfg.pmIsBlocked) {
            zeCfg.pmIsBlocked = false;
}
Log.info(DebugPrint::Function::ZeroExport, "tickSecond: cfg: %d, invId: %d, invACK waitAck: %d, limit: %d, limitProzent: %d, Action: %d", zeCfg.id, zeCfgInv->id, zeCfgInv->waitAck, zeCfgInv->limit, zeCfgInv->limitProzent, zeCfgInv->action);

            return true; // continue loopThroughInverters
        });

        return true; // continue forEachCfg
    });
}



void ZeroExport::eventAckSetPower(Inverter *iv) {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip ze diabled or not enabled

    forEachCfg([this, iv](ZeroExport_Cfg& zeCfg) {
        if (!zeCfg.enabled)
            return true; // continue forEachCfg, skip group

        zeCfg.loopThroughInverters([this, iv, &zeCfg](ZeroExport_Cfg_Inverter *zeCfgInv) {
            if (zeCfgInv == nullptr)
                return true; // continue loopThroughInverters, skip nullptr inverter

            if (iv->getIndex() != (uint8_t)zeCfgInv->id)
                return true; // continue loopThroughInverters, skip wrong inverter

            if (!zeCfgInv->enabled)
                return true; // continue loopThroughInverters, skip disabled inverter

            // Finish doPowerOn or do PowerOff
            zeCfgInv->waitAck = 0;
            zeCfgInv->action = ZeroExport_Cfg_Inverter_Action::doNone;
Log.info(DebugPrint::Function::ZeroExport, "tickSecond: cfg: %d, invId: %d, invACK waitAck: %d, limit: %d, limitProzent: %d, Action: %d", zeCfg.id, zeCfgInv->id, zeCfgInv->waitAck, zeCfgInv->limit, zeCfgInv->limitProzent, zeCfgInv->action);

            // // After doPowerOn or doPowerOff do doActivePowerContr powerMin
            // zeCfgInv->limit = zeCfgInv->powerMin;
            // iv->powerLimitSetPoint[0] = static_cast<uint16_t>(std::round(zeCfgInv->limitNew * 10.0));
            // iv->powerLimitSetPoint[1] = AbsolutNonPersistent;
            // if (iv->setDevControlRequest(ActivePowerContr)) {
            //     this->app->triggerTickSend(iv->getIndex());
            //     zeCfgInv->waitAck = 60;
            //     zeCfgInv->action = ZeroExport_Cfg_Inverter_Action::waitForAck;
            //     Log.info(DebugPrint::Function::ZeroExport, "loop: cfg: %d, state: %d, inv: %d, action: doPower -> doActivePowerContr (%dW) -> waitForAck", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id, static_cast<uint16_t>(std::round(zeCfgInv->limitNew)));
            // }

            return true; // continue loopThroughInverters
        });

        return true; // continue forEachCfg
    });
}



void ZeroExport::eventAckSetReboot(Inverter *iv) {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip ze diabled or not enabled

    forEachCfg([this, iv](ZeroExport_Cfg& zeCfg) {
        if (!zeCfg.enabled)
            return true; // continue forEachCfg, skip group

        zeCfg.loopThroughInverters([this, iv, &zeCfg](ZeroExport_Cfg_Inverter *zeCfgInv) {
            if (zeCfgInv == nullptr)
                return true; // continue loopThroughInverters, skip nullptr inverter

            if (iv->getIndex() != (uint8_t)zeCfgInv->id)
                return true; // continue loopThroughInverters, skip wrong inverter

            if (!zeCfgInv->enabled)
                return true; // continue loopThroughInverters, skip disabled inverter

            // Finish doReboot
            zeCfgInv->waitAck = 0;
            zeCfgInv->action = ZeroExport_Cfg_Inverter_Action::doNone;
Log.info(DebugPrint::Function::ZeroExport, "tickSecond: cfg: %d, invId: %d, doReboot invACK waitAck: %d, limit: %d, limitProzent: %d, Action: %d", zeCfg.id, zeCfgInv->id, zeCfgInv->waitAck, zeCfgInv->limit, zeCfgInv->limitProzent, zeCfgInv->action);

            // // After doReboot do doActivePowerContr powerMin
            // zeCfgInv->limit = zeCfgInv->powerMin;
            // iv->powerLimitSetPoint[0] = static_cast<uint16_t>(std::round(zeCfgInv->limitNew * 10.0));
            // iv->powerLimitSetPoint[1] = AbsolutNonPersistent;
            // if (iv->setDevControlRequest(ActivePowerContr)) {
            //     this->app->triggerTickSend(iv->getIndex());
            //     zeCfgInv->waitAck = 60;
            //     zeCfgInv->action = ZeroExport_Cfg_Inverter_Action::waitForAck;
            //     Log.info(DebugPrint::Function::ZeroExport, "loop: cfg: %d, state: %d, inv: %d, action: doReboot -> doActivePowerContr (%dW) -> waitForAck", zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id, static_cast<uint16_t>(std::round(zeCfgInv->limitNew)));
            // }

            return true; // continue loopThroughInverters
        });

        return true; // continue forEachCfg
    });
}



void ZeroExport::eventInverterDataUpdate(const uint8_t index, const AhoyLib::InverterField field, const DataManagement::DataPoint point) {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip when not initialized or not enabled

    Inverter* iv = this->sys->findInverterById(index);
    if(nullptr == iv)
        return; // skip when inverter not found

    forEachCfg([this, iv, field, point](ZeroExport_Cfg &zeCfg) {
        if (!zeCfg.enabled)
            return true; // continue forEachCfg

        zeCfg.loopThroughInverters([this, iv, &zeCfg, field, point](ZeroExport_Cfg_Inverter *zeCfgInv) {
            if (zeCfgInv == nullptr)
                return true; // continue loopThroughInverters

//             if (!zeCfgInv->enabled)
//                 return true; // continue loopThroughInverters

//             if (zeCfgInv->id != iv->getIndex())
//                 return true; // continue loopThroughInverters

//             // if (iv->info.powerCapacity > 0) {
//             //     // Info: Es dauert bis info.powerCapacity des Inverters verfügbar ist.
//             //     zeCfgInv->MaxPower = iv->info.powerCapacity;
//             // }

            switch (field) {
                // case AhoyLib::InverterField::Temperature:
                //     zeCfgInv->temperature = (int16_t)point.value;
                //     Log.debug(DebugPrint::Function::ZeroExport, "ze: eventInverterDataUpdate: cfg: %d, field: %d, value: %d", zeCfg.id, (uint8_t)field, (int16_t)point.value);
                //     if (zeCfgInv->temperature > zeCfgInv->temperatureMax) {
                //         if (zeCfgInv->powerMaxTemperatureProzent > 0) {
                //             zeCfgInv->powerMaxTemperatureProzent--;
                //         }
                //     }
                //     if (zeCfgInv->temperature < zeCfgInv->temperatureMax) {
                //         if (zeCfgInv->powerMaxTemperatureProzent < 100) {
                //             zeCfgInv->powerMaxTemperatureProzent++;
                //         }
                //     }
                //     zeCfgInv->powerMaxTemperature = zeCfgInv->MaxPower * zeCfgInv->powerMaxTemperatureProzent / 100;
                //     Log.debug(DebugPrint::Function::ZeroExport, "ze: eventInverterDataUpdate: cfg: %d, iv: %d, powerMaxTemperature: %d", zeCfg.id, zeCfgInv->id, zeCfgInv->powerMaxTemperature);
                //     break;
//                 case AhoyLib::InverterField::Power:
//                     zeCfgInv->power = (uint16_t)point.value;
//                     Log.debug(DebugPrint::Function::ZeroExport, "ze: eventInverterDataUpdate: cfg: %d, iv: %d, power: %d", zeCfg.id, zeCfgInv->id, zeCfgInv->power);
// // Fallschirm
// if ((zeCfgInv->limit <= (zeCfgInv->power - 100)) || (zeCfgInv->limit >= (zeCfgInv->power + 100))) {
//     zeCfgInv->limit = zeCfgInv->power;
// }
//                     break;
//                 case AhoyLib::InverterField::ActivePowerControl:
//                     // zeCfgInv->limitProzent = (uint16_t)point.value;
//                     // Log.debug(DebugPrint::Function::ZeroExport, "ze: eventInverterDataUpdate: cfg: %d, iv: %d, limitProzent: %d", zeCfg.id, zeCfgInv->id, zeCfgInv->limitProzent);
//                     // if (zeCfgInv->MaxPower > 0) {
//                     //     zeCfgInv->limit = (uint8_t)((uint16_t)zeCfgInv->MaxPower / (uint16_t)100 * (uint16_t)point.value);
//                     //     Log.debug(DebugPrint::Function::ZeroExport, "ze: eventInverterDataUpdate: cfg: %d, iv: %d, limit: %d", zeCfg.id, zeCfgInv->id, zeCfgInv->limit);
//                     // }
// zeCfgInv->limit = zeCfgInv->limitNew;
// if (zeCfgInv->MaxPower > 0)
//     zeCfgInv->limitProzent = (uint8_t)((uint16_t)100 / zeCfgInv->MaxPower * zeCfgInv->limit);
//                     break;
                case AhoyLib::InverterField::Voltage:
                    if (zeCfg.batType == Battery_DataField::Hoymiles) {
                        zeCfg.batValue = (bool)point.value;
                        Log.debug(DebugPrint::Function::ZeroExport, "ze: eventInverterDataUpdate: cfg: %d, field: %d, value: %d", zeCfg.id, (uint8_t)field, (int16_t)point.value);
                        if (zeCfg.batValue > zeCfg.batValueOn) {
                            zeCfg.batSwitch = true;
                            Log.debug(DebugPrint::Function::ZeroExport, "ze: eventInverterDataUpdate: cfg: %d, switch: true", zeCfg.id);
                        }
                        if (zeCfg.batValue < zeCfg.batValueOff) {
                            zeCfg.batSwitch = false;
                            Log.debug(DebugPrint::Function::ZeroExport, "ze: eventInverterDataUpdate: cfg: %d, switch: false", zeCfg.id);
                        }
                    }
//                     zeCfgInv->dcVoltage = point.value;
//                     Log.debug(DebugPrint::Function::ZeroExport, "ze: eventInverterDataUpdate: cfg: %d, iv: %d, uDC: %.1f", zeCfg.id, zeCfgInv->id, zeCfgInv->dcVoltage);
                    break;
                default:
                    break;
            }

            return false; // break loopThroughInveters
        });

        return true; // continue forEachCfg
    });
}



void ZeroExport::eventPowermeterDataUpdate(const uint8_t index, const Powermeter_DataField field, const DataManagement::DataPoint& point) {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip when not initialized or not enabled

    bool InUse[ZeroExport_Cfg::pmBufferFieldsMax] = {false};

    forEachCfg([this, index, field, point, &InUse](ZeroExport_Cfg& zeCfg) {
        if (!zeCfg.enabled)
            return true; // continue forEachCfg

        if (zeCfg.pmId != index)
            return true; // continue forEachCfg

        if (InUse[static_cast<int>(field)] != true) {
            zeCfg.setPower(field, (int16_t)point.value);
            Log.debug(DebugPrint::Function::ZeroExport, "ze: eventPowermeterUpdate: cfg: %d, field: %d, value: %d", zeCfg.id, (uint8_t)field, (int16_t)point.value);
        } else {
            Log.error(DebugPrint::Function::ZeroExport, "eventPowermeterUpdate: cfg: %d, powermeter already in use, Cfg ignored.", zeCfg.id);
        }

        switch (field) {
            case Powermeter_DataField::PowerL1:
            case Powermeter_DataField::PowerL2:
            case Powermeter_DataField::PowerL3:
                InUse[static_cast<int>(field)] = true;
                break;
            case Powermeter_DataField::PowerSum:
            default:
                InUse[static_cast<int>(Powermeter_DataField::PowerSum)] = true;
                InUse[static_cast<int>(Powermeter_DataField::PowerL1)] = true;
                InUse[static_cast<int>(Powermeter_DataField::PowerL2)] = true;
                InUse[static_cast<int>(Powermeter_DataField::PowerL3)] = true;
                break;
        }

        return true; // continue forEachCfg
    });
}



void ZeroExport::eventBatteryDataUpdate(const uint8_t index, const Battery_DataField field, const DataManagement::DataPoint& point) {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip when not initialized or not enabled

    forEachCfg([this, index, field, point](ZeroExport_Cfg& zeCfg) {
        if (!zeCfg.enabled)
            return true; // continue forEachCfg

        if (zeCfg.batId != index)
            return true; // continue forEachCfg

        if (!zeCfg.batEnabled)
            return true; // continue forEachCfg

        switch (field) {
            case Battery_DataField::MqttU:
                if (zeCfg.batType == Battery_DataField::MqttU) {
                    zeCfg.batValue = (bool)point.value;
                    Log.debug(DebugPrint::Function::ZeroExport, "ze: eventBatteryDataUpdate: cfg: %d, field: %d, value: %d", zeCfg.id, (uint8_t)field, (int16_t)point.value);
                    if (zeCfg.batValue > zeCfg.batValueOn) {
                        zeCfg.batSwitch = true;
                        Log.debug(DebugPrint::Function::ZeroExport, "ze: eventBatteryDataUpdate: cfg: %d, switch: true", zeCfg.id);
                    }
                    if (zeCfg.batValue < zeCfg.batValueOff) {
                        zeCfg.batSwitch = false;
                        Log.debug(DebugPrint::Function::ZeroExport, "ze: eventBatteryDataUpdate: cfg: %d, switch: false", zeCfg.id);
                    }
                }
                break;
            case Battery_DataField::MqttSoC:
                if (zeCfg.batType == Battery_DataField::MqttSoC) {
                    zeCfg.batValue = (bool)point.value;
                    Log.debug(DebugPrint::Function::ZeroExport, "ze: eventBatteryDataUpdate: cfg: %d, field: %d, value: %d", zeCfg.id, (uint8_t)field, (int16_t)point.value);
                    if (zeCfg.batValue > zeCfg.batValueOn) {
                        zeCfg.batSwitch = true;
                        Log.debug(DebugPrint::Function::ZeroExport, "ze: eventBatteryDataUpdate: cfg: %d, switch: true", zeCfg.id);
                    }
                    if (zeCfg.batValue < zeCfg.batValueOff) {
                        zeCfg.batSwitch = false;
                        Log.debug(DebugPrint::Function::ZeroExport, "ze: eventBatteryDataUpdate: cfg: %d, switch: false", zeCfg.id);
                    }
                }
                break;
            default:
                break;
        }

        return true; // continue forEachCfg
    });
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



// DynamicJsonHandler* ZeroExport::getLog() {
//     return &this->_log;
// }



// bool ZeroExport::putQueue(ExportQueue item) {
//     xSemaphoreTake(this->mutex, portMAX_DELAY);

//     if ((this->queueIdxWrite + 1) % MaxQueueEntries == this->queueIdxRead) {
//         xSemaphoreGive(this->mutex);
//         return false;
//     }

//     this->queue[this->queueIdxWrite] = item;
//     this->queueIdxWrite = (this->queueIdxWrite + 1) % MaxQueueEntries;

//     xSemaphoreGive(this->mutex);

//     return true;
// }



// bool ZeroExport::getQueue(ExportQueue *value) {
//     if (value == nullptr) {
//         return false;
//     }

//     bool retval = true;

//     xSemaphoreTake(this->mutex, portMAX_DELAY);

//     if (this->queueIdxRead == this->queueIdxWrite) {
//         retval = false; // queue is empty
//     } else {
//         *value = this->queue[this->queueIdxRead];
//         this->queueIdxRead = (this->queueIdxRead + 1) % MaxQueueEntries;
//     }

//     xSemaphoreGive(this->mutex);
//     return retval;
// }



// uint8_t ZeroExport::getQueueItems() {
//     xSemaphoreTake(this->mutex, portMAX_DELAY);

//     uint8_t items = (this->queueIdxWrite + MaxQueueEntries - this->queueIdxRead) % MaxQueueEntries;

//     xSemaphoreGive(this->mutex);

//     return items;
// }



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
                if (getBoolProperty(payload, &this->cfg->enabled, sizeof(this->cfg->enabled))) {
                    Log.info(DebugPrint::Function::ZeroExport, "mqtt set enabled = %u", this->cfg->enabled);
                    return true;
                }
            }

            // /sleep
            if (msgTopicParts[0] == "sleep") {
                if (getBoolProperty(payload, &this->cfg->sleep, sizeof(this->cfg->sleep))) {
                    Log.info(DebugPrint::Function::ZeroExport, "mqtt set sleep = %u", this->cfg->sleep);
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

                ZeroExport_Cfg* grp = this->findCfgById(topicGroup);
                if (grp == nullptr) {
                    // TODO: Log
                    return false;
                }

                if (msgTopicParts.size() == 3) {

                    // /groups/?/enabled
                    if (msgTopicParts[2] == "enabled") {
                        if (getBoolProperty(payload, &grp->enabled, sizeof(&grp->enabled))) {
                            Log.info(DebugPrint::Function::ZeroExport, "mqtt set group %u enabled = %u", grp->id, grp->enabled);
                            return true;
                        }
                    }

                    // /groups/?/sleep
                    if (msgTopicParts[2] == "sleep") {
                        if (getBoolProperty(payload, &grp->sleep, sizeof(&grp->sleep))) {
                            Log.info(DebugPrint::Function::ZeroExport, "mqtt set group %u sleep = %u", grp->id, grp->sleep);
                            return true;
                        }
                    }

                }

                if (msgTopicParts.size() == 4) {

                    // /groups/?/advanced/*
                    if (msgTopicParts[2] == "advanced") {

                        // /groups/?/advanced/setPoint
                        if (msgTopicParts[3] == "setPoint") {
                            if (getIntProperty(payload, &grp->setPoint, sizeof(&grp->setPoint))) {
                                Log.info(DebugPrint::Function::ZeroExport, "mqtt set group %u advanced setPoint = %d", grp->id, grp->setPoint);
                                return true;
                            }
                        }
                        // /groups/?/advanced/powerTolerance
                        if (msgTopicParts[3] == "powerTolerance") {
                            if (getIntProperty(payload, &grp->powerTolerance, sizeof(&grp->powerTolerance))) {
                                Log.info(DebugPrint::Function::ZeroExport, "mqtt set group %u advanced powerTolerance = %d", grp->id, grp->powerTolerance);
                                return true;
                            }
                        }
                        // /groups/?/advanced/powerMax
                        if (msgTopicParts[3] == "powerMax") {
                            if (getIntProperty(payload, &grp->powerMax, sizeof(&grp->powerMax))) {
                                Log.info(DebugPrint::Function::ZeroExport, "mqtt set group %u advanced powerMax = %d", grp->id, grp->powerMax);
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

                        ZeroExport_Cfg_Inverter* iv = grp->findInverterById(topicInverter);
                        if (iv == nullptr) {
                            // TODO: Log
                            return false;
                        }

                        if (msgTopicParts.size() == 5) {

                            // /groups/?/inverter/?/enabled
                            if (msgTopicParts[4] == "enabled") {
                                if (getBoolProperty(payload, &iv->enabled, sizeof(&iv->enabled))) {
                                    Log.info(DebugPrint::Function::ZeroExport, "matt set group %u inverter %u enabled = %u", grp->id, iv->id, iv->enabled);
                                    return true;
                                }
                            }

                            // /groups/?/inverter/?/powerMin
                            if (msgTopicParts[4] == "powerMin") {
                                if (getIntProperty(payload, &iv->powerMin, sizeof(&iv->powerMin))) {
                                    Log.info(DebugPrint::Function::ZeroExport, "matt set group %u inverter %u powerMin = %u", grp->id, iv->id, iv->powerMin);
                                    return true;
                                }
                            }

                            // /groups/?/inverter/?/powerMax
                            if (msgTopicParts[4] == "powerMax") {
                                if (getIntProperty(payload, &iv->powerMax, sizeof(&iv->powerMax))) {
                                    Log.info(DebugPrint::Function::ZeroExport, "matt set group %u inverter %u powerMax = %u", grp->id, iv->id, iv->powerMax);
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



// void ZeroExport::sendLog(void) {
//     const char* jsonCStr = _log.toString().c_str();

//     // Log over Webserial
//     if (this->cfg->log_over_webserial) {
//         const int chunkSize = 80;
//         char chunk[chunkSize + 1] = {0};
//         int chunkIndex = 0;
//         int indentLevel = 0;

//         for (int i = 0; i < strlen(jsonCStr); i++) {
//             char c = jsonCStr[i];

//             if (c == '}' || c == ']') {
//                 if (chunkIndex > 0) {
//                     chunk[chunkIndex] = '\0';
//                     Log.info(DebugPrint::Function::ZeroExport, "%s", chunk);
//                     chunkIndex = 0;
//                 }
//                 indentLevel--;
//             }

//             if (chunkIndex == 0) {
//                 for (int j = 0; j < indentLevel; j++) {
// //                    chunk[chunkIndex++] = '\t';
//                     chunk[chunkIndex++] = '&';
//                     chunk[chunkIndex++] = 'n';
//                     chunk[chunkIndex++] = 'b';
//                     chunk[chunkIndex++] = 's';
//                     chunk[chunkIndex++] = 'p';
//                     chunk[chunkIndex++] = ';';
// }
//             }

//             chunk[chunkIndex++] = c;

//             if (c == '{' || c == '[') {
//                 chunk[chunkIndex] = '\0';
//                 Log.info(DebugPrint::Function::ZeroExport, "%s", chunk);
//                 chunkIndex = 0;
//                 indentLevel++;
//             }

//             if (c == '}' || c == ']') {
//                 chunk[chunkIndex] = '\0';
//                 Log.info(DebugPrint::Function::ZeroExport, "%s", chunk);
//                 chunkIndex = 0;
//             }

//             if (c == ',') {
//                 chunk[chunkIndex] = '\0';
//                 Log.info(DebugPrint::Function::ZeroExport, "%s", chunk);
//                 chunkIndex = 0;
//             }

//             if (chunkIndex >= chunkSize) {
//                 chunk[chunkIndex] = '\0';
//                 Log.info(DebugPrint::Function::ZeroExport, "%s", chunk);
//                 chunkIndex = 0;
//             }
//         }

//         if (chunkIndex > 0) {
//             chunk[chunkIndex] = '\0';
//             Log.info(DebugPrint::Function::ZeroExport, "%s", chunk);
//         }
//     }

//     // Log over MQTT
//     if (this->cfg->log_over_mqtt) {
// //        this->mqtt->publish("zero/log", jsonCStr, false);
// #warning('TODO');
//     }
// }



// void ZeroExport::clearLog(void) {
//     _log.clear();
// }



#endif /* #if defined(ENABLE_PLUGIN_ZEROEXPORT) */