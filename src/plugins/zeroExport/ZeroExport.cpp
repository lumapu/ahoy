//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_ZEROEXPORT)

    #include "plugins/zeroExport/ZeroExport.h"
    #include "plugins/zeroExport/ZeroExport_Cfg.h"
    #include "plugins/powermeter/Powermeter_Type.h"

    #if defined(ENABLE_UTIL_RTCMEMORY)
        #include "utils/RTCmemory.h"
    #endif /*ENABLE_UTIL_RTCMEMORY*/

ZeroExport::ZeroExport(IApp* app, HmSystem* sys)
    : Component(Type::ZeroExport)
    , app {app}
    , sys {sys}

    , cfg {nullptr}
    , subscriber {[this](const uint8_t index, const AhoyLib::InverterField field,
                         const DataManagement::DataPoint& point) { eventInverterDataUpdate(index, field, point); },
                  [this](const uint8_t index, const Powermeter_DataField field,
                         const DataManagement::DataPoint& point) { eventPowermeterDataUpdate(index, field, point); }}

    #if defined(ENABLE_MQTT)
    , mqttTopic {}
    , mqtt {nullptr}
    #endif

    , isInitialized {false}

    , nextExec {millis() + 10000}
    , idTimerSecond {Scheduler::InvalidTimerId}

    , groups {} {
}

    #if defined(ENABLE_MQTT)
void ZeroExport::setup(SettingZeroExport* cfg, const std::string mqttTopic, PubMqtt* mqtt) {
    #else
void ZeroExport::setup(SettingZeroExport* cfg) {
    #endif
    this->cfg = cfg;

    #if defined(ENABLE_MQTT)
    this->mqttTopic = mqttTopic;
    this->mqtt      = mqtt;
    #endif

    Log.info(DebugPrint::Function::ZeroExport, "setup()");

    forEachCfg([this](ZeroExport_Cfg& zeCfg) {
        if (!zeCfg.enabled)
            return true; // continue forEachCfg

        // Fix: Nach Änderung der Konfiguration ist pm blockiert, da die ZeCfgs nicht neu initialisiert werden. Daher
        // hier sicherheitshalber pmIsBlocked zurücksetzen, damit die ZeCfgs wieder normal funktionieren.
        //        zeCfg.pmIsBlocked = false;

        zeCfg.loopThroughInverters([this, &zeCfg](ZeroExport_Cfg_Inverter* zeCfgInv) {
            this->subscriber.addInverter(zeCfgInv->getId());

            return true; // continue forEachCfg
        });

        return true; // continue forEachCfg
    });

    Timer.cancelTimer(this->idTimerSecond);
    this->idTimerSecond = Timer.everySec([this]() { tickSecond(); }, "ZeroExport");

    this->isInitialized = true;
}

uint32_t ZeroExport::loop() {
    if ((!this->isInitialized) || (!this->cfg->enabled)) {
        return 0; // skip when not initialized or not enabled
    }

    uint32_t Tsp = millis();
    if (Tsp < this->nextExec) {
        return 0; // skip when it is to fast
    }
    this->nextExec = Tsp + 1000;

    if (this->cfg->debug) {
        Log.verbose(DebugPrint::Function::ZeroExport, "loop()");
    }

    this->cleanDeferredCfgDeletes();

    forEachCfg([this, Tsp](ZeroExport_Cfg& zeCfg) {
        do {
            switch (zeCfg.state) {

                case ZeroExport_State::Done: {
                    //                 zeCfg.pmIsBlocked = false;
                    zeCfg.nextState = ZeroExport_State::None;
                    // Log.debug(DebugPrint::Function::ZeroExport, "loop(): cfg: %d, state: %d, inv: *, state: ->
                    // None",
                    //             zeCfg.id, (uint8_t)zeCfg.state);
                    break; // break switch zeCfg.state Done
                }

                case ZeroExport_State::Action: {
                    zeCfg.loopThroughInverters([this, &zeCfg, Tsp](ZeroExport_Cfg_Inverter* zeCfgInv) {
                        if (!zeCfgInv->enabled) {
                            // Log.debug(DebugPrint::Function::ZeroExport,
                            //             "loop(): cfg: %d, state: %d, inv: %d, error: not enabled ", zeCfg.id,
                            //             (uint8_t)zeCfg.state, zeCfgInv->id);
                            return true; // continue loopThroughInverters
                        }

                        Inverter* iv = this->sys->findInverterById(zeCfgInv->id);
                        if (iv == nullptr) {
                            // Log.warn(DebugPrint::Function::ZeroExport,
                            //          "loop: cfg: %d, state: %d, inv: %d, error: nullptr ", zeCfg.id,
                            //          (uint8_t)zeCfg.state, zeCfgInv->id);
                            return true; // continue loopThroughInverters
                        }

                        switch (zeCfgInv->action) {

                            case ZeroExport_Cfg_Inverter_Action::waitForAck: {
                                Log.debug(DebugPrint::Function::ZeroExport,
                                          "loop(): cfg: %d, state: %d, inv: %d, action: waitForAck(%d)", zeCfg.id,
                                          (uint8_t)zeCfg.state, zeCfgInv->id, zeCfgInv->waitAck);
                                break; // break switch zeCfgInv->action
                            }

                            case ZeroExport_Cfg_Inverter_Action::doTurnOff: {
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                                Log.debug(DebugPrint::Function::ZeroExport,
                                          "loop(): cfg: %d, state: %d, inv: %d, action: doTurnOff ", zeCfg.id,
                                          (uint8_t)zeCfg.state, zeCfgInv->id);
    #endif /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                                if (this->app->setControlRequest(iv, static_cast<uint8_t>(HmSubControlCmd::TurnOff))) {
                                    zeCfgInv->waitAck = 120;
                                    zeCfgInv->action  = ZeroExport_Cfg_Inverter_Action::waitForAck;
                                    Log.debug(DebugPrint::Function::ZeroExport,
                                              "loop(): cfg: %d, state: % d, inv: %d, action: doTurnOff -> waitForAck ",
                                              zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                }
                                break; // break switch zeCfgInv->action
                            }

                            case ZeroExport_Cfg_Inverter_Action::doTurnOn: {
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                                Log.debug(DebugPrint::Function::ZeroExport,
                                          "loop(): cfg: %d, state: %d, inv: %d, action: doTurnOn", zeCfg.id,
                                          (uint8_t)zeCfg.state, zeCfgInv->id);
    #endif /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                                if (this->app->setControlRequest(iv, static_cast<uint8_t>(HmSubControlCmd::TurnOn))) {
                                    zeCfgInv->waitAck = 120;
                                    zeCfgInv->action  = ZeroExport_Cfg_Inverter_Action::waitForAck;
                                    Log.debug(DebugPrint::Function::ZeroExport,
                                              "loop(): cfg: %d, state: %d, inv: %d, action: doTurnOn -> waitForAck",
                                              zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                }
                                break; // break switch zeCfgInv->action
                            }

                            case ZeroExport_Cfg_Inverter_Action::doRestart: {
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                                Log.debug(DebugPrint::Function::ZeroExport,
                                          "loop(): cfg: %d, state: %d, inv: %d, action : doRestart", zeCfg.id,
                                          (uint8_t)zeCfg.state, zeCfgInv->id);
    #endif /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                                if (this->app->setControlRequest(iv, static_cast<uint8_t>(HmSubControlCmd::Restart))) {
                                    zeCfgInv->waitAck = 120;
                                    zeCfgInv->action  = ZeroExport_Cfg_Inverter_Action::waitForAck;
                                    Log.debug(DebugPrint::Function::ZeroExport,
                                              "loop(): cfg: %d, state: %d, inv: %d, action: doRestart -> waitForAck",
                                              zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                }
                                break; // break switch zeCfgInv->action
                            }

                            case ZeroExport_Cfg_Inverter_Action::doActivePowerContr: {
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                                Log.debug(DebugPrint::Function::ZeroExport,
                                          "loop(): cfg: %d, state: %d, inv: %d, action: doActivePowerContr(%dW)",
                                          zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id,
                                          static_cast<uint16_t>(std::round(zeCfgInv->limitNew)));
    #endif /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                                // Turn Off
                                if ((iv->checkProducing()) &&
                                    ((zeCfgInv->limitNew == zeCfgInv->powerMin) ||
                                     (zeCfgInv->limitNew == (zeCfgInv->MaxPower / 100 * 2)))) {
                                    zeCfgInv->countTurnOnOff--;
                                    if (zeCfgInv->countTurnOnOff < -5) {
                                        zeCfgInv->countTurnOnOff = 0;

                                        if (this->app->setControlRequest(
                                                iv, static_cast<uint8_t>(HmSubControlCmd::TurnOff))) {
                                            zeCfgInv->waitAck = 120;
                                            zeCfgInv->action  = ZeroExport_Cfg_Inverter_Action::waitForAck;
                                            Log.debug(DebugPrint::Function::ZeroExport,
                                                      "loop(): cfg: %d, state: % d, inv: %d, action: doTurnOff -> "
                                                      "waitForAck ",
                                                      zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                        }

                                        // zeCfgInv->waitAck        = 60;
                                        // zeCfgInv->action         = ZeroExport_Cfg_Inverter_Action::doTurnOff;
                                        // Log.info(DebugPrint::Function::ZeroExport,
                                        //          "loop: cfg: %d, state: %d, inv: %d, action : doTurnOff ", zeCfg.id,
                                        //          (uint8_t)zeCfg.state, zeCfgInv->id);
                                        break; // break switch zeCfgInv->action
                                    }
                                }
                                // Turn On
                                if ((!iv->checkProducing()) && (zeCfgInv->limitNew > zeCfgInv->powerMin) &&
                                    (zeCfgInv->limitNew > (zeCfgInv->MaxPower / 100 * 2))) {
                                    zeCfgInv->countTurnOnOff++;
                                    if (zeCfgInv->countTurnOnOff > 5) {
                                        zeCfgInv->countTurnOnOff = 0;

                                        if (this->app->setControlRequest(
                                                iv, static_cast<uint8_t>(HmSubControlCmd::TurnOn))) {
                                            zeCfgInv->waitAck = 120;
                                            zeCfgInv->action  = ZeroExport_Cfg_Inverter_Action::waitForAck;
                                            Log.debug(
                                                DebugPrint::Function::ZeroExport,
                                                "loop(): cfg: %d, state: %d, inv: %d, action: doTurnOn -> waitForAck",
                                                zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                        }

                                        // zeCfgInv->waitAck        = 60;
                                        // zeCfgInv->action         = ZeroExport_Cfg_Inverter_Action::doTurnOn;
                                        // Log.info(DebugPrint::Function::ZeroExport,
                                        //          "loop: cfg: %d, state: %d, inv: %d, action: doTurnOn", zeCfg.id,
                                        //          (uint8_t)zeCfg.state, zeCfgInv->id);
                                        break; // break switch zeCfgInv->action
                                    }
                                }
                                // Check Limit
                                if (zeCfgInv->limitNew == zeCfgInv->limit) {
                                    zeCfgInv->action = ZeroExport_Cfg_Inverter_Action::doNone;
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                                    Log.debug(DebugPrint::Function::ZeroExport,
                                              "loop(): cfg: %d, state: %d, inv: %d, action: doActivePowerContr(%dW) -> "
                                              "doNone",
                                              zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id,
                                              static_cast<uint16_t>(std::round(zeCfgInv->limitNew)));
    #endif                                 /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                                    break; // break switch zeCfgInv->action
                                }
                                // Set Limit
                                iv->powerLimitSetPoint = {static_cast<uint16_t>(std::round(zeCfgInv->limitNew * 10.0)),
                                                          AbsolutNonPersistent};
                                if (this->app->setControlRequest(
                                        iv, static_cast<uint8_t>(HmSubControlCmd::ActivePowerContr))) {
                                    zeCfgInv->waitAck = 60;
                                    zeCfgInv->action  = ZeroExport_Cfg_Inverter_Action::waitForAck;
                                    Log.debug(DebugPrint::Function::ZeroExport,
                                              "ze: loop: cfg: %d, state: %d, inv: %d, action: doActivePowerContr (%dW) "
                                              "-> waitForAck",
                                              zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id,
                                              static_cast<uint16_t>(std::round(zeCfgInv->limitNew)));
                                }
                                break; // break switch zeCfgInv->action
                            }

                            case ZeroExport_Cfg_Inverter_Action::doNone:
                            default: {
                                zeCfgInv->action = ZeroExport_Cfg_Inverter_Action::doNone;
                                Log.debug(DebugPrint::Function::ZeroExport,
                                          "loop(): cfg: %d, state: %d, inv: %d, action: doNone", zeCfg.id,
                                          (uint8_t)zeCfg.state, zeCfgInv->id);
                                break; // break switch zeCfgInv->action
                            }
                        }
                        return true; // continue loopThroughInverters
                    });

                    zeCfg.nextState = ZeroExport_State::Done;

                    break; // break switch zeCfg.state Action
                }

                case ZeroExport_State::Limit: {
                    int32_t y     = 0;
                    std::string s = "";
                    switch (zeCfg.pmTarget) {
                        case Powermeter_DataField::PowerL1:
                            y = zeCfg.y.L1;
                            s = "L1";
                            break; // break switch zeCfg.pmTarget PowerL1
                        case Powermeter_DataField::PowerL2:
                            y = zeCfg.y.L2;
                            s = "L2";
                            break; // break switch zeCfg.pmTarget PowerL2
                        case Powermeter_DataField::PowerL3:
                            y = zeCfg.y.L3;
                            s = "L3";
                            break; // break switch zeCfg.pmTarget PowerL3
                        case Powermeter_DataField::PowerSum:
                        default:
                            y = zeCfg.y.Sum;
                            s = "Sum";
                            break; // break switch zeCfg.pmTarget PowerSum
                    }

                    if (y > zeCfg.powerTolerance) {
                        Log.debug(DebugPrint::Function::ZeroExport,
                                  "loop(): cfg: %d, state: %d, %s Stellgröße y > %d (increase)", zeCfg.id,
                                  (uint8_t)zeCfg.state, s.c_str(), zeCfg.powerTolerance);
                        zeCfg.loopThroughInvertersSorted(
                            [this, &zeCfg, &y](ZeroExport_Cfg_Inverter* zeCfgInv) {
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                                Log.verbose(DebugPrint::Function::ZeroExport, "loop(): cfg: %d, state : %d, inv : %d ",
                                            zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
    #endif /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                                if (!zeCfgInv->enabled) {
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                                    Log.verbose(DebugPrint::Function::ZeroExport,
                                                "loop(): cfg: %d, state: %d, inv: %d, not enabled ", zeCfg.id,
                                                (uint8_t)zeCfg.state, zeCfgInv->id);
    #endif                                       /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                                    return true; // continue loopThroughInverters
                                }
                                if (zeCfgInv->MaxPower == 0) {
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                                    Log.verbose(DebugPrint::Function::ZeroExport,
                                                "loop(): cfg: %d, state: %d, inv: %d, no data -> not ready ", zeCfg.id,
                                                (uint8_t)zeCfg.state, zeCfgInv->id);
    #endif                                       /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                                    return true; // continue loopThroughInverters
                                }
                                if (zeCfgInv->waitAck > 0) {
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                                    Log.verbose(DebugPrint::Function::ZeroExport,
                                                "loop(): cfg: %d, state: %d, inv: %d, waitAck(% d) ", zeCfg.id,
                                                (uint8_t)zeCfg.state, zeCfgInv->id, zeCfgInv->waitAck);
    #endif                                       /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                                    return true; // continue loopThroughInverters
                                }
                                if (zeCfgInv->action != ZeroExport_Cfg_Inverter_Action::doNone) {
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                                    Log.verbose(DebugPrint::Function::ZeroExport,
                                                "loop(): cfg: %d, state: %d, inv: %d, action != doNone", zeCfg.id,
                                                (uint8_t)zeCfg.state, zeCfgInv->id);
    #endif                                       /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                                    return true; // continue loopThroughInverters
                                }
                                uint16_t max = zeCfgInv->powerMax;
                                if (max > zeCfgInv->MaxPower) {
                                    max = zeCfgInv->MaxPower;
                                }
                            //                             // if (max > zeCfgInv->powerMaxTemperature) {
                            //                             //     max = zeCfgInv->powerMaxTemperature;
                            //                             // }
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                                Log.verbose(DebugPrint::Function::ZeroExport,
                                            "loop(): cfg: %d, invId: %d, powerMax: %dW, MaxPower: %dW", zeCfg.id,
                                            zeCfgInv->id, zeCfgInv->powerMax, zeCfgInv->MaxPower);
    #endif /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                                if ((zeCfgInv->limit + y) <= max) {
                                    zeCfgInv->limitNew = zeCfgInv->limit + y;
                                    y                  = 0;
                                } else {
                                    zeCfgInv->limitNew = max;
                                    y                  = y - (max - zeCfgInv->limit);
                                    // zeCfgInv->limitProzent = 100 / zeCfgInv->MaxPower * max;
                                    zeCfgInv->limitProzent = 100;
                                }
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                                Log.verbose(DebugPrint::Function::ZeroExport,
                                            "loop(): cfg: %d, invId: %d, limit: %d, limitNew: %d, y: %d", zeCfg.id,
                                            zeCfgInv->id, zeCfgInv->limit, zeCfgInv->limitNew, y);
    #endif /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                                zeCfgInv->action = ZeroExport_Cfg_Inverter_Action::doActivePowerContr;
                                Log.verbose(DebugPrint::Function::ZeroExport,
                                            "loop(): cfg: %d, invId: %d, set limit %dW", zeCfg.id, zeCfgInv->id,
                                            zeCfgInv->limitNew);
                                zeCfg.nextState = ZeroExport_State::Action;
                                if (y < zeCfg.powerTolerance)
                                    return false; // break loopThroughInverters, work is done
                                return true;      // continue loopThroughInverters
                            },
                            zeCfg.prioFunction, true);
                    }

                    if (y < -zeCfg.powerTolerance) {
                        Log.debug(DebugPrint::Function::ZeroExport,
                                  "loop(): cfg: %d, state: %d, %s Stellgröße y < -%d (reduce)", zeCfg.id,
                                  (uint8_t)zeCfg.state, s.c_str(), zeCfg.powerTolerance);
                        zeCfg.loopThroughInvertersSorted(
                            [this, &zeCfg, &y](ZeroExport_Cfg_Inverter* zeCfgInv) {
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                                Log.verbose(DebugPrint::Function::ZeroExport, "loop(): cfg: %d, state: %d, inv: %d",
                                            zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
    #endif /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                                if (!zeCfgInv->enabled) {
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                                    Log.verbose(DebugPrint::Function::ZeroExport,
                                                "loop(): cfg: %d, state: %d, inv: %d, not enabled", zeCfg.id,
                                                (uint8_t)zeCfg.state, zeCfgInv->id);
    #endif                                       /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                                    return true; // continue loopThroughInverters
                                }
                                if (zeCfgInv->MaxPower == 0) {
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                                    Log.verbose(DebugPrint::Function::ZeroExport,
                                                "loop(): cfg: %d, state: %d, inv: %d, no data -> not ready ", zeCfg.id,
                                                (uint8_t)zeCfg.state, zeCfgInv->id);
    #endif                                       /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                                    return true; // continue loopThroughInverters
                                }
                                if (zeCfgInv->waitAck > 0) {
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                                    Log.verbose(DebugPrint::Function::ZeroExport,
                                                "loop(): cfg: %d, state: %d, inv: %d, waitAck (%d)", zeCfg.id,
                                                (uint8_t)zeCfg.state, zeCfgInv->id, zeCfgInv->waitAck);
    #endif                                       /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                                    return true; // continue loopThroughInverters
                                }
                                if (zeCfgInv->action != ZeroExport_Cfg_Inverter_Action::doNone) {
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                                    Log.verbose(DebugPrint::Function::ZeroExport,
                                                "loop(): cfg: %d, state: %d, inv: %d, action != doNone ", zeCfg.id,
                                                (uint8_t)zeCfg.state, zeCfgInv->id);
    #endif                                       /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                                    return true; // continue loopThroughInverters
                                }
                                uint16_t min = zeCfgInv->powerMin;
                                if (min < zeCfgInv->MaxPower / 100 * 2) {
                                    min = zeCfgInv->MaxPower / 100 * 2;
                                }
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                                Log.verbose(DebugPrint::Function::ZeroExport,
                                            "loop(): cfg: %d, invId: %d, powerMin: %dW, MinPower: %dW", zeCfg.id,
                                            zeCfgInv->id, zeCfgInv->powerMin, (zeCfgInv->MaxPower / 100 * 2));
    #endif /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                                if ((zeCfgInv->limit + y) >= min) {
                                    zeCfgInv->limitNew = zeCfgInv->limit + y;
                                    y                  = 0;
                                } else {
                                    zeCfgInv->limitNew = min;
                                    y                  = y + (zeCfgInv->limit - min);
                                    // zeCfgInv->limitProzent = 100 / zeCfgInv->MaxPower * min;
                                    zeCfgInv->limitProzent = 0;
                                }
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                                Log.verbose(DebugPrint::Function::ZeroExport,
                                            "loop(): cfg: %d, invId: %d, limit: %d, limitNew: %d, y: %d", zeCfg.id,
                                            zeCfgInv->id, zeCfgInv->limit, zeCfgInv->limitNew, y);
    #endif /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                                zeCfgInv->action = ZeroExport_Cfg_Inverter_Action::doActivePowerContr;
                                Log.verbose(DebugPrint::Function::ZeroExport,
                                            "loop(): cfg: %d, invId: %d, set limit %dW", zeCfg.id, zeCfgInv->id,
                                            zeCfgInv->id, zeCfgInv->limitNew);
                                zeCfg.nextState = ZeroExport_State::Action;
                                if (y > -zeCfg.powerTolerance)
                                    return false; // break loopThroughInverters, work is done
                                return true;      // continue loopThroughInverters
                            },
                            zeCfg.prioFunction, false);
                    }

                    if (zeCfg.nextState == ZeroExport_State::Limit) {
                        zeCfg.nextState = ZeroExport_State::Done;
                    }
                    break; // break switch zeCfg.state Limit
                }

                case ZeroExport_State::Calc: {
                    // Führungsgröße w in Watt
                    ZeroExport_PowerData w = {0, 0, 0, 0};
                    w.Sum                  = zeCfg.setPoint;
                    w.L1                   = zeCfg.setPoint;
                    w.L2                   = zeCfg.setPoint;
                    w.L3                   = zeCfg.setPoint;
                    Log.debug(DebugPrint::Function::ZeroExport,
                              "loop(): cfg: %d, state: %d, Führungsgröße w (Sum: %dW, L1: %dW, L2: %dW, L3: %dW)",
                              zeCfg.id, (uint8_t)zeCfg.state, w.Sum, w.L1, w.L2, w.L3);

                    // Regelgröße x in Watt
                    ZeroExport_PowerData x = {0, 0, 0, 0};
                    switch (zeCfg.pmFunction) {
                        case ZeroExport_PowerFunction::GetPowerMin:
                            x.Sum = zeCfg.getPowerMin(Powermeter_DataField::PowerSum);
                            x.L1  = zeCfg.getPowerMin(Powermeter_DataField::PowerL1);
                            x.L2  = zeCfg.getPowerMin(Powermeter_DataField::PowerL2);
                            x.L3  = zeCfg.getPowerMin(Powermeter_DataField::PowerL3);
                            break;
                        case ZeroExport_PowerFunction::GetPowerMax:
                            x.Sum = zeCfg.getPowerMax(Powermeter_DataField::PowerSum);
                            x.L1  = zeCfg.getPowerMax(Powermeter_DataField::PowerL1);
                            x.L2  = zeCfg.getPowerMax(Powermeter_DataField::PowerL2);
                            x.L3  = zeCfg.getPowerMax(Powermeter_DataField::PowerL3);
                            break;
                        case ZeroExport_PowerFunction::GetPowerAvg:
                            x.Sum = zeCfg.getPowerAvg(Powermeter_DataField::PowerSum);
                            x.L1  = zeCfg.getPowerAvg(Powermeter_DataField::PowerL1);
                            x.L2  = zeCfg.getPowerAvg(Powermeter_DataField::PowerL2);
                            x.L3  = zeCfg.getPowerAvg(Powermeter_DataField::PowerL3);
                            break;
                        case ZeroExport_PowerFunction::GetPower:
                        default:
                            x.Sum = zeCfg.getPower(Powermeter_DataField::PowerSum);
                            x.L1  = zeCfg.getPower(Powermeter_DataField::PowerL1);
                            x.L2  = zeCfg.getPower(Powermeter_DataField::PowerL2);
                            x.L3  = zeCfg.getPower(Powermeter_DataField::PowerL3);
                            break;
                    }
                    Log.debug(DebugPrint::Function::ZeroExport,
                              "loop(): cfg: %d, state: %d, Regelgröße x (Sum: %dW, L1: %dW, L2: %dW, L3: %dW)",
                              zeCfg.id, (uint8_t)zeCfg.state, x.Sum, x.L1, x.L2, x.L3);

                    // Regelabweichung e in Watt
                    ZeroExport_PowerData e = {0, 0, 0, 0};
                    e.Sum                  = w.Sum - x.Sum;
                    e.L1                   = w.L1 - x.L1;
                    e.L2                   = w.L2 - x.L2;
                    e.L3                   = w.L3 - x.L3;
                    zeCfg.e.Sum            = e.Sum;
                    zeCfg.e.L1             = e.L1;
                    zeCfg.e.L2             = e.L2;
                    zeCfg.e.L3             = e.L3;
                    Log.debug(DebugPrint::Function::ZeroExport,
                              "loop(): cfg: %d, state: %d, Regelabweichung e (Sum: %dW, L1: %dW, L2: %dW, L3: %dW)",
                              zeCfg.id, (uint8_t)zeCfg.state, e.Sum, e.L1, e.L2, e.L3);

                    // Keine Regelung innerhalb der Toleranzgrenzen
                    if ((e.Sum < zeCfg.powerTolerance) && (e.Sum > -zeCfg.powerTolerance))
                        e.Sum = 0;
                    if ((e.L1 < zeCfg.powerTolerance) && (e.L1 > -zeCfg.powerTolerance))
                        e.L1 = 0;
                    if ((e.L2 < zeCfg.powerTolerance) && (e.L2 > -zeCfg.powerTolerance))
                        e.L2 = 0;
                    if ((e.L3 < zeCfg.powerTolerance) && (e.L3 > -zeCfg.powerTolerance))
                        e.L3 = 0;
                    if ((e.Sum == 0) && (e.L1 == 0) && (e.L2 == 0) && (e.L3 == 0)) {
                        Log.debug(DebugPrint::Function::ZeroExport,
                                  "loop(): cfg: %d, state: %d, Deviation from the rule is within tolerance limits, "
                                  "skip regulation ",
                                  zeCfg.id, (uint8_t)zeCfg.state);
                        zeCfg.nextState = ZeroExport_State::None;
                        break;
                    }

                    // Regelparameter
                    float Kp          = zeCfg.Kp;
                    float Ki          = zeCfg.Ki;
                    float Kd          = zeCfg.Kd;
                    unsigned long Ta  = Tsp - zeCfg.lastRefresh;
                    zeCfg.lastRefresh = Tsp;
                    if (Ta == 0) {
                        Ta = 1;
                        Log.debug(DebugPrint::Function::ZeroExport,
                                  "loop(): cfg: %d, state: %d, Ta was 0, set to 1 to avoid division by zero", zeCfg.id,
                                  (uint8_t)zeCfg.state);
                    }
                    Log.debug(DebugPrint::Function::ZeroExport,
                              "loop(): cfg: %d, state: %d, Regelparameter (Kp: %.1f%, Ki: %.1f%, Kd: %.1f%, Ta: %dms)",
                              zeCfg.id, (uint8_t)zeCfg.state, Kp, Ki, Kd, Ta);
                    if (Kd > 0) {
                        Log.debug(DebugPrint::Function::ZeroExport,
                                  "loop(): cfg: %d, state: %d, eOld.Sum: %dW, eOld.L1: %dW, eOld.L2: %dW, eOld.L3: %dW",
                                  zeCfg.id, (uint8_t)zeCfg.state, zeCfg.eOld.Sum, zeCfg.eOld.L1, zeCfg.eOld.L2,
                                  zeCfg.eOld.L3);
                    }
                    if (Ki > 0) {
                        zeCfg.eSum.Sum += e.Sum;
                        zeCfg.eSum.L1 += e.L1;
                        zeCfg.eSum.L2 += e.L2;
                        zeCfg.eSum.L3 += e.L3;
                        // Begrenzung eSum
                        if (zeCfg.eSum.Sum > (3 * Max_eSum))
                            zeCfg.eSum.Sum = (3 * Max_eSum);
                        if (zeCfg.eSum.Sum < -(3 * Max_eSum))
                            zeCfg.eSum.Sum = -(3 * Max_eSum);
                        if (zeCfg.eSum.L1 > Max_eSum)
                            zeCfg.eSum.L1 = Max_eSum;
                        if (zeCfg.eSum.L1 < -Max_eSum)
                            zeCfg.eSum.L1 = -Max_eSum;
                        if (zeCfg.eSum.L2 > Max_eSum)
                            zeCfg.eSum.L2 = Max_eSum;
                        if (zeCfg.eSum.L2 < -Max_eSum)
                            zeCfg.eSum.L2 = -Max_eSum;
                        if (zeCfg.eSum.L3 > Max_eSum)
                            zeCfg.eSum.L3 = Max_eSum;
                        if (zeCfg.eSum.L3 < -Max_eSum)
                            zeCfg.eSum.L3 = -Max_eSum;
                        Log.debug(
                            DebugPrint::Function::ZeroExport,
                            "loop(): cfg: %d, state: %d, eSum.Sum: %dW, eSum.L1: %dW, eSum.L2: %dW, eSum.L3 : %dW ",
                            zeCfg.id, (uint8_t)zeCfg.state, zeCfg.eSum.Sum, zeCfg.eSum.L1, zeCfg.eSum.L2,
                            zeCfg.eSum.L3);
                    }

                    // Regler P
                    ZeroExport_PowerData yP = {0, 0, 0, 0};
                    if (Kp > 0) {
                        yP.Sum = Kp * -0.01 * e.Sum;
                        yP.L1  = Kp * -0.01 * e.L1;
                        yP.L2  = Kp * -0.01 * e.L2;
                        yP.L3  = Kp * -0.01 * e.L3;
                        Log.debug(DebugPrint::Function::ZeroExport,
                                  "loop(): cfg: %d, state: %d, Stellgröße yP (Sum: %dW, L1: %dW, L2: %dW, L3 : %dW)",
                                  zeCfg.id, (uint8_t)zeCfg.state, yP.Sum, yP.L1, yP.L2, yP.L3);
                    }

                    // Regler I
                    ZeroExport_PowerData yI = {0, 0, 0, 0};
                    if (Ki > 0) {
                        yI.Sum = Ki * -0.001 * Ta * zeCfg.eSum.Sum;
                        yI.L1  = Ki * -0.001 * Ta * zeCfg.eSum.L1;
                        yI.L2  = Ki * -0.001 * Ta * zeCfg.eSum.L2;
                        yI.L3  = Ki * -0.001 * Ta * zeCfg.eSum.L3;
                        Log.debug(DebugPrint::Function::ZeroExport,
                                  "loop(): cfg: %d, state: %d, Stellgröße yI (Sum: %dW, L1: %dW, L2: %dW, L3 : %dW)",
                                  zeCfg.id, (uint8_t)zeCfg.state, yI.Sum, yI.L1, yI.L2, yI.L3);
                    }

                    // Regler D
                    ZeroExport_PowerData yD = {0, 0, 0, 0};
                    if (Kd > 0) {
                        yD.Sum         = Kd * -0.001 * (e.Sum - zeCfg.eOld.Sum) / Ta;
                        yD.L1          = Kd * -0.001 * (e.L1 - zeCfg.eOld.L1) / Ta;
                        yD.L2          = Kd * -0.001 * (e.L2 - zeCfg.eOld.L2) / Ta;
                        yD.L3          = Kd * -0.001 * (e.L3 - zeCfg.eOld.L3) / Ta;
                        zeCfg.eOld.Sum = e.Sum;
                        zeCfg.eOld.L1  = e.L1;
                        zeCfg.eOld.L2  = e.L2;
                        zeCfg.eOld.L3  = e.L3;
                        Log.debug(DebugPrint::Function::ZeroExport,
                                  "loop(): cfg: %d, state: %d, Stellgröße yD (Sum: %dW, L1: %dW, L2: %dW, L3 : %dW)",
                                  zeCfg.id, (uint8_t)zeCfg.state, yD.Sum, yD.L1, yD.L2, yD.L3);
                    }

                    // Stellgröße y in W
                    ZeroExport_PowerData y = {0, 0, 0, 0};
                    y.Sum                  = yP.Sum + yI.Sum + yD.Sum;
                    y.L1                   = yP.L1 + yI.L1 + yD.L1;
                    y.L2                   = yP.L2 + yI.L2 + yD.L2;
                    y.L3                   = yP.L3 + yI.L3 + yD.L3;
                    // Begrenzung yMin (Toleranz)
                    // if ((y.Sum < zeCfg.powerTolerance) && (y.Sum > -zeCfg.powerTolerance))
                    //     y.Sum = 0;
                    // if ((y.L1 < zeCfg.powerTolerance) && (y.L1 > -zeCfg.powerTolerance))
                    //     y.L1 = 0;
                    // if ((y.L2 < zeCfg.powerTolerance) && (y.L2 > -zeCfg.powerTolerance))
                    //     y.L2 = 0;
                    // if ((y.L3 < zeCfg.powerTolerance) && (y.L3 > -zeCfg.powerTolerance))
                    //     y.L3 = 0;
                    // Begrenzung yMax
                    // if (y.Sum > 300000)
                    //     y.Sum = 300000;
                    // if (y.Sum < -300000)
                    //     y.Sum = -300000;
                    // if (y.L1 > 100000)
                    //     y.L1 = 100000;
                    // if (y.L1 < -100000)
                    //     y.L1 = -100000;
                    // if (y.L2 > 100000)
                    //     y.L2 = 100000;
                    // if (y.L2 < -100000)
                    //     y.L2 = -100000;
                    // if (y.L3 > 100000)
                    //     y.L3 = 100000;
                    // if (y.L3 < -100000)
                    //     y.L3 = -100000;
                    zeCfg.y.Sum = y.Sum;
                    zeCfg.y.L1  = y.L1;
                    zeCfg.y.L2  = y.L2;
                    zeCfg.y.L3  = y.L3;
                    Log.debug(DebugPrint::Function::ZeroExport,
                              "loop(): cfg: %d, state: %d, Stellgröße y (Sum: %dW, L1: %dW, L2: %dW, L3: %dW)",
                              zeCfg.id, (uint8_t)zeCfg.state, y.Sum, y.L1, y.L2, y.L3);

                    zeCfg.nextState = ZeroExport_State::Limit;
                    break; // break switch zeCfg.state Calc
                }

                case ZeroExport_State::None:
                default: {
                    if (!zeCfg.enabled) {
                        return true; // continue forEachCfg
                    }

                    //                 // Log.debug(DebugPrint::Function::ZeroExport, "ze: loop: cfg: %d, state:
                    //                 None", zeCfg.id);
                    //                 // bool init = false;
                    //                 // zeCfg.loopThroughInverters([this, &zeCfg, &init](ZeroExport_Cfg_Inverter
                    //                 *zeCfgInv) {

                    //                 //     if (!zeCfgInv->enabled) {
                    //                 //         return true; // continue loopThroughInverters
                    //                 //     }

                    //                 //     Inverter *iv = this->sys->findInverterById(zeCfgInv->id);
                    //                 //     if (iv == nullptr) {
                    //                 //         return true; // continue loopThroughInverters
                    //                 //     }

                    //                 // #warning("TODO: Ignore offline Inverters")
                    //                 // if (!iv->checkAvailable()) {
                    //                 //     zeCfgInv->waitAck = 255;
                    //                 // }

                    //                 //                 if (iv->info.powerCapacity > 0) {
                    //                 //                     // Info: Es dauert bis info.powerCapacity des
                    //                 Inverters verfügbar ist.
                    //                 //                     zeCfgInv->MaxPower = iv->info.powerCapacity;
                    //                 //                     Log.info(DebugPrint::Function::ZeroExport,
                    //                 //                              "loop: cfg: %d, inv: %d, powerCapacity from
                    //                 inverter info: %dW",
                    //                 //                              zeCfg.id, zeCfgInv->id, zeCfgInv->MaxPower);
                    //                 //                 }
                    //                 // #if defined(ENABLE_UTIL_RTCMEMORY)
                    //                 //                 else {
                    //                 //                     RTCmemory::instance().read([&zeCfg, &zeCfgInv,
                    //                 iv](const RTCstorage& data)
                    //                 {
                    //                 //                         if (iv->getIndex() < MaxRtcStorageInverter) {
                    //                 //                             zeCfgInv->MaxPower =
                    //                 data.ivMaxCapacity[iv->getIndex()];
                    //                 //                             Log.info(DebugPrint::Function::ZeroExport,
                    //                 //                                      "loop: cfg: %d, inv: %d,
                    //                 powerCapacity from RTCmemory: %dW",
                    //                 //                                      zeCfg.id, zeCfgInv->id,
                    //                 zeCfgInv->MaxPower);
                    //                 //                         }
                    //                 //                     });
                    //                 //                 }
                    //                 // #endif /*ENABLE_UTIL_RTCMEMORY*/

                    //                 //     if (iv->info.powerCapacity == 0) {
                    //                 //         init = true;
                    //                 //         Log.info(DebugPrint::Function::ZeroExport, "loop: cfg: %d, wait
                    //                 for inverter: %d",
                    //                 //         zeCfg.id, zeCfgInv->id);
                    //                 //     }
                    //                 //     return true; // continue loopThroughInverters
                    //                 // });

                    // if (zeCfg.pmIsChanged && !init) {
                    if (zeCfg.pmIsChanged) {
                        Log.verbose(DebugPrint::Function::ZeroExport, "loop(): cfg: %d, state: None->Calc", zeCfg.id);
                        zeCfg.nextState = ZeroExport_State::Calc;
                        //                     zeCfg.pmIsBlocked = true;
                    }
                    break; // break switch zeCfg.state None | default
                }
            }

            Log.verbose(DebugPrint::Function::ZeroExport, "loop(): cfg: %d, state: %d -> %d", zeCfg.id,
                        static_cast<uint8_t>(zeCfg.state), static_cast<uint8_t>(zeCfg.nextState));
            zeCfg.state = zeCfg.nextState;
        } while (zeCfg.state != ZeroExport_State::None);

        return true; // continue forEachCfg
    });

    // //     // Batteryprotection
    // //     if (CfgGroup->batEnabled == true) {
    // //         BatteryCfg *batCfg = this->bat->findCfgById(CfgGroup->batId);
    // //         if(batCfg == nullptr) {
    // //             // TODO: Switch WR off. Alarm.
    // // //            CfgGroup->enabled = false;
    // //             CfgGroup->mainSwitch = false;
    // //             Log.error(DebugPrint::Function::ZeroExport, "loop: iv: %d bat: %d not found.",
    // CfgGroupInv->id,
    // //             batCfg->id); return;
    // //         }
    // //         if(batCfg->enabled != true) {
    // //             // TODO: Errorhandling
    // //             CfgGroup->mainSwitch = false;
    // //             Log.error(DebugPrint::Function::ZeroExport, "loop: iv: %d bat: %d disabled.",
    // CfgGroupInv->id,
    // //             batCfg->id); return;
    // //         }
    // //         CfgGroup->mainSwitch = batCfg->mainSwitch;
    // //     } else {
    // //         CfgGroup->mainSwitch = true;
    // //     }

    // //     Log.info(DebugPrint::Function::ZeroExport, "loop: iv: %d bat: %d", CfgGroupInv->id,
    // //     (uint8_t)CfgGroup->mainSwitch);

    return 0;
}

void ZeroExport::tickSecond() {
    if ((!this->isInitialized) || (!this->cfg->enabled)) {
        return; // skip ze diabled or not enabled
    }

    forEachCfg([](ZeroExport_Cfg& zeCfg) {
        if (!zeCfg.enabled) {
            return true; // continue forEachCfg, skip group
        }

        zeCfg.loopThroughInverters([&zeCfg](ZeroExport_Cfg_Inverter* zeCfgInv) {
            if (zeCfgInv == nullptr) {
                return true; // continue loopThroughInverters, skip nullptr inverter
            }

            if (!zeCfgInv->enabled) {
                return true; // continue loopThroughInverters, skip disabled inverter
            }

            // Finish doActivePowerContr or doPowerOn or doPowerOff or doReboot
            if (zeCfgInv->waitAck > 0) {
                zeCfgInv->waitAck--;
                Log.debug(DebugPrint::Function::ZeroExport, "ticSecond(): cfg: %d, invId: %d, waitAck: %d", zeCfg.id,
                          zeCfgInv->id, zeCfgInv->waitAck);
                if (zeCfgInv->waitAck == 0) {
                    // zeCfgInv->limit        = zeCfgInv->limitNew;
                    // zeCfgInv->limitProzent = (uint8_t)((uint16_t)100 / zeCfgInv->MaxPower * zeCfgInv->limit);
                    zeCfgInv->action = ZeroExport_Cfg_Inverter_Action::doNone;

                    Log.debug(DebugPrint::Function::ZeroExport,
                              "tickSecond(): cfg: %d, invId: %d, waitAck: %d (manuACK)", zeCfg.id, zeCfgInv->id,
                              zeCfgInv->waitAck);
                    // Log.info(DebugPrint::Function::ZeroExport,
                    //          "tickSecond(): cfg: %d, invId: %d, manuACK waitAck: %d, limit: %d, "
                    //          "limitProzent: %d, Action: %d",
                    //          zeCfg.id, zeCfgInv->id, zeCfgInv->waitAck, zeCfgInv->limit, zeCfgInv->limitProzent,
                    //          zeCfgInv->action);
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

void ZeroExport::eventAckSetLimit(Inverter* iv) {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip ze diabled or not enabled

    forEachCfg([this, iv](ZeroExport_Cfg& zeCfg) {
        if (!zeCfg.enabled)
            return true; // continue forEachCfg, skip group

        zeCfg.loopThroughInverters([this, iv, &zeCfg](ZeroExport_Cfg_Inverter* zeCfgInv) {
            if (zeCfgInv == nullptr)
                return true; // continue loopThroughInverters, skip nullptr inverter

            if (iv->getIndex() != (uint8_t)zeCfgInv->id)
                return true; // continue loopThroughInverters, skip wrong inverter

            if (!zeCfgInv->enabled)
                return true; // continue loopThroughInverters, skip disabled inverter

            // Finish doActivePowerContr
            zeCfgInv->waitAck = 0;
            zeCfgInv->limit   = zeCfgInv->limitNew;
            if (zeCfgInv->MaxPower > 0) {
                zeCfgInv->limitProzent = (uint8_t)((uint16_t)100 * zeCfgInv->limit / zeCfgInv->MaxPower);
            } else {
                zeCfgInv->limitProzent = 0;
            }
            zeCfgInv->action = ZeroExport_Cfg_Inverter_Action::doNone;
            if (zeCfg.pmIsBlocked) {
                zeCfg.pmIsBlocked = false;
            }
            Log.debug(DebugPrint::Function::ZeroExport,
                      "eventAckSetLimit(): cfg: %d, invId: %d, invACK waitAck: %d, limit: %d, limitProzent: %d, "
                      "Action: %d",
                      zeCfg.id, zeCfgInv->id, zeCfgInv->waitAck, zeCfgInv->limit, zeCfgInv->limitProzent,
                      zeCfgInv->action);

            return true; // continue loopThroughInverters
        });

        return true; // continue forEachCfg
    });
}

void ZeroExport::eventAckSetPower(Inverter* iv) {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip ze diabled or not enabled

    forEachCfg([this, iv](ZeroExport_Cfg& zeCfg) {
        if (!zeCfg.enabled)
            return true; // continue forEachCfg, skip group

        zeCfg.loopThroughInverters([this, iv, &zeCfg](ZeroExport_Cfg_Inverter* zeCfgInv) {
            if (zeCfgInv == nullptr)
                return true; // continue loopThroughInverters, skip nullptr inverter

            if (iv->getIndex() != (uint8_t)zeCfgInv->id)
                return true; // continue loopThroughInverters, skip wrong inverter

            if (!zeCfgInv->enabled)
                return true; // continue loopThroughInverters, skip disabled inverter

            // Finish doPowerOn or do PowerOff
            zeCfgInv->waitAck = 0;
            zeCfgInv->action  = ZeroExport_Cfg_Inverter_Action::doNone;
            Log.debug(DebugPrint::Function::ZeroExport,
                      "eventAckSetPower: cfg: %d, invId: %d, invACK waitAck: %d, limit: %d, limitProzent: %d, "
                      "Action: %d",
                      zeCfg.id, zeCfgInv->id, zeCfgInv->waitAck, zeCfgInv->limit, zeCfgInv->limitProzent,
                      zeCfgInv->action);

            // // After doPowerOn or doPowerOff do doActivePowerContr powerMin
            zeCfgInv->limit        = zeCfgInv->powerMin;
            iv->powerLimitSetPoint = {static_cast<uint16_t>(std::round(zeCfgInv->limitNew * 10.0)),
                                      AbsolutNonPersistent};
            if (this->app->setControlRequest(iv, static_cast<uint8_t>(HmSubControlCmd::ActivePowerContr))) {
                zeCfgInv->waitAck = 60;
                zeCfgInv->action  = ZeroExport_Cfg_Inverter_Action::waitForAck;
                Log.debug(DebugPrint::Function::ZeroExport,
                          "doPowerOn(): cfg: %d, state: %d, inv: %d, action: doActivePowerContr(%dW) "
                          "-> waitForAck ",
                          zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id,
                          static_cast<uint16_t>(std::round(zeCfgInv->limitNew)));
            }

            return true; // continue loopThroughInverters
        });

        return true; // continue forEachCfg
    });
}

void ZeroExport::eventAckSetReboot(Inverter* iv) {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip ze diabled or not enabled

    forEachCfg([this, iv](ZeroExport_Cfg& zeCfg) {
        if (!zeCfg.enabled)
            return true; // continue forEachCfg, skip group

        zeCfg.loopThroughInverters([this, iv, &zeCfg](ZeroExport_Cfg_Inverter* zeCfgInv) {
            if (zeCfgInv == nullptr)
                return true; // continue loopThroughInverters, skip nullptr inverter

            if (iv->getIndex() != (uint8_t)zeCfgInv->id)
                return true; // continue loopThroughInverters, skip wrong inverter

            if (!zeCfgInv->enabled)
                return true; // continue loopThroughInverters, skip disabled inverter

            // Finish doReboot
            zeCfgInv->waitAck = 0;
            zeCfgInv->action  = ZeroExport_Cfg_Inverter_Action::doNone;
            Log.debug(DebugPrint::Function::ZeroExport,
                      "eventAckSetReboot(): cfg: %d, invId: %d, doReboot invACK waitAck: %d, limit: %d, "
                      "limitProzent: %d, Action: %d",
                      zeCfg.id, zeCfgInv->id, zeCfgInv->waitAck, zeCfgInv->limit, zeCfgInv->limitProzent,
                      zeCfgInv->action);

            // After doReboot do doActivePowerContr powerMin
            zeCfgInv->limit        = zeCfgInv->powerMin;
            iv->powerLimitSetPoint = {static_cast<uint16_t>(std::round(zeCfgInv->limitNew * 10.0)),
                                      AbsolutNonPersistent};
            if (this->app->setControlRequest(iv, static_cast<uint8_t>(HmSubControlCmd::ActivePowerContr))) {
                zeCfgInv->waitAck = 60;
                zeCfgInv->action  = ZeroExport_Cfg_Inverter_Action::waitForAck;
                Log.debug(DebugPrint::Function::ZeroExport,
                          "eventAckSetReboot(): cfg: %d, state: %d, inv: %d, action: doActivePowerContr(%dW) "
                          "-> waitForAck ",
                          zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id,
                          static_cast<uint16_t>(std::round(zeCfgInv->limitNew)));
            }

            return true; // continue loopThroughInverters
        });

        return true; // continue forEachCfg
    });
}

void ZeroExport::eventInverterDataUpdate(const uint8_t index, const AhoyLib::InverterField field,
                                         const DataManagement::DataPoint point) {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip when not initialized or not enabled

    Inverter* iv = this->sys->findInverterById(index);
    if (nullptr == iv)
        return; // skip when inverter not found

    forEachCfg([this, iv, field, point](ZeroExport_Cfg& zeCfg) {
        if (!zeCfg.enabled)
            return true; // continue forEachCfg

        zeCfg.loopThroughInverters([this, iv, &zeCfg, field, point](ZeroExport_Cfg_Inverter* zeCfgInv) {
            if (zeCfgInv == nullptr)
                return true; // continue loopThroughInverters

            if (!zeCfgInv->enabled)
                return true; // continue loopThroughInverters

            if (zeCfgInv->id != iv->getIndex())
                return true; // continue loopThroughInverters

            if (iv->info.powerCapacity > 0) {
                // Info: Es dauert bis info.powerCapacity des Inverters verfügbar ist.
                zeCfgInv->MaxPower = iv->info.powerCapacity;
            }

            switch (field) {
                case AhoyLib::InverterField::Temperature:
                    //     zeCfgInv->temperature = (int16_t)point.value;
                    //     Log.debug(DebugPrint::Function::ZeroExport, "ze: eventInverterDataUpdate:
                    //     cfg: %d, field: %d, value: %d", zeCfg.id, (uint8_t)field,
                    //     (int16_t)point.value); if (zeCfgInv->temperature > zeCfgInv->temperatureMax)
                    //     {
                    //         if (zeCfgInv->powerMaxTemperatureProzent > 0) {
                    //             zeCfgInv->powerMaxTemperatureProzent--;
                    //         }
                    //     }
                    //     if (zeCfgInv->temperature < zeCfgInv->temperatureMax) {
                    //         if (zeCfgInv->powerMaxTemperatureProzent < 100) {
                    //             zeCfgInv->powerMaxTemperatureProzent++;
                    //         }
                    //     }
                    //     zeCfgInv->powerMaxTemperature = zeCfgInv->MaxPower *
                    //     zeCfgInv->powerMaxTemperatureProzent / 100;
                    //     Log.debug(DebugPrint::Function::ZeroExport, "ze: eventInverterDataUpdate:
                    //     cfg: %d, iv: %d, powerMaxTemperature: %d", zeCfg.id, zeCfgInv->id,
                    //     zeCfgInv->powerMaxTemperature);
                    break;
                case AhoyLib::InverterField::Power:
                    //                     zeCfgInv->power = (uint16_t)point.value;
                    //                     Log.debug(DebugPrint::Function::ZeroExport, "ze:
                    //                     eventInverterDataUpdate: cfg: %d, iv: %d, power: %d",
                    //                     zeCfg.id, zeCfgInv->id, zeCfgInv->power);
                    // // Fallschirm
                    // if ((zeCfgInv->limit <= (zeCfgInv->power - 100)) || (zeCfgInv->limit >=
                    // (zeCfgInv->power + 100)))
                    // {
                    //     zeCfgInv->limit = zeCfgInv->power;
                    // }
                    break;
                case AhoyLib::InverterField::ActivePowerControl:
                    //                     // zeCfgInv->limitProzent = (uint16_t)point.value;
                    //                     // Log.debug(DebugPrint::Function::ZeroExport, "ze:
                    //                     eventInverterDataUpdate: cfg: %d, iv: %d, limitProzent: %d",
                    //                     zeCfg.id, zeCfgInv->id, zeCfgInv->limitProzent);
                    //                     // if (zeCfgInv->MaxPower > 0) {
                    //                     //     zeCfgInv->limit =
                    //                     (uint8_t)((uint16_t)zeCfgInv->MaxPower / (uint16_t)100 *
                    //                     (uint16_t)point.value);
                    //                     //     Log.debug(DebugPrint::Function::ZeroExport, "ze:
                    //                     eventInverterDataUpdate: cfg: %d, iv: %d, limit: %d",
                    //                     zeCfg.id, zeCfgInv->id, zeCfgInv->limit);
                    //                     // }
                    // zeCfgInv->limit = zeCfgInv->limitNew;
                    // if (zeCfgInv->MaxPower > 0)
                    //     zeCfgInv->limitProzent = (uint8_t)((uint16_t)100 / zeCfgInv->MaxPower *
                    //     zeCfgInv->limit);
                    break;
                case AhoyLib::InverterField::Voltage:
    #if defined(ENABLE_PLUGIN_BATTERY)
                    if (zeCfg.batType == Battery_DataField::Hoymiles) {
                        zeCfg.batValue = (bool)point.value;
                        Log.debug(DebugPrint::Function::ZeroExport,
                                  "ze: eventInverterDataUpdate: cfg: %d, field: %d, value: %d", zeCfg.id,
                                  (uint8_t)field, (int16_t)point.value);
                        if (zeCfg.batValue > zeCfg.batValueOn) {
                            zeCfg.batSwitch = true;
                            Log.debug(DebugPrint::Function::ZeroExport,
                                      "ze: eventInverterDataUpdate: cfg: %d, switch: true", zeCfg.id);
                        }
                        if (zeCfg.batValue < zeCfg.batValueOff) {
                            zeCfg.batSwitch = false;
                            Log.debug(DebugPrint::Function::ZeroExport,
                                      "ze: eventInverterDataUpdate: cfg: %d, switch: false", zeCfg.id);
                        }
                    }
                    //                     zeCfgInv->dcVoltage = point.value;
                    //                     Log.debug(DebugPrint::Function::ZeroExport, "ze:
                    //                     eventInverterDataUpdate: cfg: %d, iv: %d, uDC: %.1f",
                    //                     zeCfg.id, zeCfgInv->id, zeCfgInv->dcVoltage);
                    break;
    #endif /*ENABLE_PLUGIN_BATTERY*/
                default:
                    break;
            }

            return false; // break loopThroughInveters
        });

        return true; // continue forEachCfg
    });
}

void ZeroExport::eventPowermeterDataUpdate(const uint8_t index, const Powermeter_DataField field,
                                           const DataManagement::DataPoint& point) {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip when not initialized or not enabled

    bool InUse[ZeroExport_Cfg::pmBufferFieldsMax];
    memset(&InUse, false, ZeroExport_Cfg::pmBufferFieldsMax);

    if (static_cast<int>(field) >= ZeroExport_Cfg::pmBufferFieldsMax)
        return;

    forEachCfg([this, index, field, point, &InUse](ZeroExport_Cfg& zeCfg) {
        if (!zeCfg.enabled)
            return true; // continue forEachCfg

        if (zeCfg.pmId != index)
            return true; // continue forEachCfg

        // if (InUse[static_cast<int>(field)] != true) {
        zeCfg.setPower(field, (int16_t)point.value);
        //     Log.debug(DebugPrint::Function::ZeroExport, "eventPowermeterUpdate(): cfg: %d, field: %d, value: %d",
        //               zeCfg.id, (uint8_t)field, (int16_t)point.value);
        // } else {
        //     Log.error(DebugPrint::Function::ZeroExport,
        //               "eventPowermeterUpdate(): cfg: %d, powermeter already in use, Cfg ignored.", zeCfg.id);
        // }

        switch (field) {
            case Powermeter_DataField::PowerL1:
            case Powermeter_DataField::PowerL2:
            case Powermeter_DataField::PowerL3:
                InUse[static_cast<int>(field)] = true;
                break;
            case Powermeter_DataField::PowerSum:
            default:
                InUse[static_cast<int>(Powermeter_DataField::PowerSum)] = true;
                InUse[static_cast<int>(Powermeter_DataField::PowerL1)]  = true;
                InUse[static_cast<int>(Powermeter_DataField::PowerL2)]  = true;
                InUse[static_cast<int>(Powermeter_DataField::PowerL3)]  = true;
                break;
        }

        return true; // continue forEachCfg
    });
}

    #if defined(ENABLE_PLUGIN_BATTERY)
void ZeroExport::eventBatteryDataUpdate(const uint8_t index, const Battery_DataField field,
                                        const DataManagement::DataPoint& point) {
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
                    Log.debug(DebugPrint::Function::ZeroExport,
                              "ze: eventBatteryDataUpdate: cfg: %d, field: %d, value: %d", zeCfg.id, (uint8_t)field,
                              (int16_t)point.value);
                    if (zeCfg.batValue > zeCfg.batValueOn) {
                        zeCfg.batSwitch = true;
                        Log.debug(DebugPrint::Function::ZeroExport, "ze: eventBatteryDataUpdate: cfg: %d, switch: true",
                                  zeCfg.id);
                    }
                    if (zeCfg.batValue < zeCfg.batValueOff) {
                        zeCfg.batSwitch = false;
                        Log.debug(DebugPrint::Function::ZeroExport,
                                  "ze: eventBatteryDataUpdate: cfg: %d, switch: false", zeCfg.id);
                    }
                }
                break;
            case Battery_DataField::MqttSoC:
                if (zeCfg.batType == Battery_DataField::MqttSoC) {
                    zeCfg.batValue = (bool)point.value;
                    Log.debug(DebugPrint::Function::ZeroExport,
                              "ze: eventBatteryDataUpdate: cfg: %d, field: %d, value: %d", zeCfg.id, (uint8_t)field,
                              (int16_t)point.value);
                    if (zeCfg.batValue > zeCfg.batValueOn) {
                        zeCfg.batSwitch = true;
                        Log.debug(DebugPrint::Function::ZeroExport, "ze: eventBatteryDataUpdate: cfg: %d, switch: true",
                                  zeCfg.id);
                    }
                    if (zeCfg.batValue < zeCfg.batValueOff) {
                        zeCfg.batSwitch = false;
                        Log.debug(DebugPrint::Function::ZeroExport,
                                  "ze: eventBatteryDataUpdate: cfg: %d, switch: false", zeCfg.id);
                    }
                }
                break;
            default:
                break;
        }

        return true; // continue forEachCfg
    });
}
    #endif /*ENABLE_PLUGIN_BATTERY*/

    #if defined(ENABLE_MQTT)
bool ZeroExport::onMqttMessage(const std::string& topic, const std::string& payload) {
    if (!this->isInitialized)
        return false;

    bool result = true;

    // LokalerTopic "topic": ???/ze ist für ZeroExport
    // if (!onMqttMessageZeroExport(topic, payload))
    //     result = false;

    return result;
}
    #endif

void ZeroExport::mqttSubscribe(String gr, String payload) {
    #if defined(ENABLE_MQTT)
    mqttPublish(gr, payload);
    this->mqtt->subscribe(gr.c_str(), PubMqtt::QOS_2);
    #endif
}

void ZeroExport::mqttPublish(String gr, String payload, bool retain) {
    #if defined(ENABLE_MQTT)
    this->mqtt->publish(gr.c_str(), payload.c_str(), retain);
    #endif
}

    #if defined(ENABLE_MQTT)
bool ZeroExport::onMqttMessageZeroExport(const std::string& topic, const std::string& payload) {
    std::string baseTopic = std::string(this->mqttTopic) + "/ze/ctrl";

    if (topic.compare(0, baseTopic.length(), baseTopic) == 0) {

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

                const auto topicGroup = parseTopicIndex(msgTopicParts[1]);
                if (!topicGroup)
                    return false; // no valid group

                ZeroExport_Cfg* grp = this->findCfgById(*topicGroup);
                if (grp == nullptr) {
                    // TODO: Log
                    return false;
                }

                if (msgTopicParts.size() == 3) {

                    // /groups/?/enabled
                    if (msgTopicParts[2] == "enabled") {
                        if (getBoolProperty(payload, &grp->enabled, sizeof(&grp->enabled))) {
                            Log.info(DebugPrint::Function::ZeroExport, "mqtt set group %u enabled = %u", grp->id,
                                     grp->enabled);
                            return true;
                        }
                    }

                    // /groups/?/sleep
                    if (msgTopicParts[2] == "sleep") {
                        if (getBoolProperty(payload, &grp->sleep, sizeof(&grp->sleep))) {
                            Log.info(DebugPrint::Function::ZeroExport, "mqtt set group %u sleep = %u", grp->id,
                                     grp->sleep);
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
                                Log.info(DebugPrint::Function::ZeroExport, "mqtt set group %u advanced setPoint = %d",
                                         grp->id, grp->setPoint);
                                return true;
                            }
                        }
                        // /groups/?/advanced/powerTolerance
                        if (msgTopicParts[3] == "powerTolerance") {
                            if (getIntProperty(payload, &grp->powerTolerance, sizeof(&grp->powerTolerance))) {
                                Log.info(DebugPrint::Function::ZeroExport,
                                         "mqtt set group %u advanced powerTolerance = %d", grp->id,
                                         grp->powerTolerance);
                                return true;
                            }
                        }
                        // /groups/?/advanced/powerMax
                        if (msgTopicParts[3] == "powerMax") {
                            if (getIntProperty(payload, &grp->powerMax, sizeof(&grp->powerMax))) {
                                Log.info(DebugPrint::Function::ZeroExport, "mqtt set group %u advanced powerMax = %d",
                                         grp->id, grp->powerMax);
                                return true;
                            }
                        }
                    }
                }

                if (msgTopicParts.size() >= 5) {

                    // /groups/?/inverter/*
                    if (msgTopicParts[2] == "inverter") {

                        const auto topicInverter = parseTopicIndex(msgTopicParts[3]);
                        if (!topicInverter)
                            return false; // no valid Inverter

                        ZeroExport_Cfg_Inverter* iv = grp->findInverterById(*topicInverter);
                        if (iv == nullptr) {
                            // TODO: Log
                            return false;
                        }

                        if (msgTopicParts.size() == 5) {

                            // /groups/?/inverter/?/enabled
                            if (msgTopicParts[4] == "enabled") {
                                if (getBoolProperty(payload, &iv->enabled, sizeof(&iv->enabled))) {
                                    Log.info(DebugPrint::Function::ZeroExport,
                                             "matt set group %u inverter %u enabled = %u", grp->id, iv->id,
                                             iv->enabled);
                                    return true;
                                }
                            }

                            // /groups/?/inverter/?/powerMin
                            if (msgTopicParts[4] == "powerMin") {
                                if (getIntProperty(payload, &iv->powerMin, sizeof(&iv->powerMin))) {
                                    Log.info(DebugPrint::Function::ZeroExport,
                                             "matt set group %u inverter %u powerMin = %u", grp->id, iv->id,
                                             iv->powerMin);
                                    return true;
                                }
                            }

                            // /groups/?/inverter/?/powerMax
                            if (msgTopicParts[4] == "powerMax") {
                                if (getIntProperty(payload, &iv->powerMax, sizeof(&iv->powerMax))) {
                                    Log.info(DebugPrint::Function::ZeroExport,
                                             "matt set group %u inverter %u powerMax = %u", grp->id, iv->id,
                                             iv->powerMax);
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
    #endif

std::optional<uint8_t> ZeroExport::parseTopicIndex(std::string_view token) {
    uint8_t value = 0;
    const auto [ptr, ec] = std::from_chars(token.data(), token.data() + token.size(), value, 10);
    if (ec != std::errc{} || ptr != token.data() + token.size())
        return std::nullopt;
    return value;
}

#endif /*ENABLE_PLUGIN_ZEROEXPORT*/
