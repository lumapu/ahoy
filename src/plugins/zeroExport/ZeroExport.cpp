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
    , subscriber {
          [this](const uint8_t index, const AhoyLib::InverterCategory category, const AhoyLib::InverterField field,
                 const DataManagement::DataPoint& point) { eventInverterDataUpdate(index, category, field, point); },
          [this](const uint8_t index, const Powermeter_DataField field, const DataManagement::DataPoint& point) {
              eventPowermeterDataUpdate(index, field, point);
          }}

    #if defined(ENABLE_MQTT)
    , mqttTopic {}
    , mqtt {nullptr}
    #endif

    , isInitialized {false}

    , nextExec {millis() + 10000}
    , idTimerSecond {Scheduler::InvalidTimerId}

    , cfgs {} {
}

    #if defined(ENABLE_MQTT)
void ZeroExport::setup(SettingZeroExport* cfg, const std::string mqttTopic, PubMqtt* mqtt) {
    setup(cfg);

    this->mqttTopic = mqttTopic;
    this->mqtt      = mqtt;
}
    #endif /*ENABLE_MQTT*/

void ZeroExport::setup(SettingZeroExport* cfg) {
    Log.info(DebugPrint::Function::ZeroExport, "setup:");

    this->cfg = cfg;

    forEachCfg([this](ZeroExport_Cfg& zeCfg) {
        setup_cfg(zeCfg);

        return true; // continue forEachCfg
    });

    Timer.cancelTimer(this->idTimerSecond);
    this->idTimerSecond = Timer.everySec([this]() { tickSecond(); }, "ZeroExport");

    this->isInitialized = true;

    Log.info(DebugPrint::Function::ZeroExport, "setup: done");
}

void ZeroExport::setup_cfg(ZeroExport_Cfg& zeCfg) {
    if (!zeCfg.enabled)
        return;

    zeCfg.pid[0].setup(zeCfg.setPoint, zeCfg.powerTolerance, zeCfg.Kp, zeCfg.Ki, zeCfg.Kd);
    zeCfg.pid[1].setup(zeCfg.setPoint, zeCfg.powerTolerance, zeCfg.Kp, zeCfg.Ki, zeCfg.Kd);
    zeCfg.pid[2].setup(zeCfg.setPoint, zeCfg.powerTolerance, zeCfg.Kp, zeCfg.Ki, zeCfg.Kd);
    zeCfg.pid[3].setup(zeCfg.setPoint, zeCfg.powerTolerance, zeCfg.Kp, zeCfg.Ki, zeCfg.Kd);

    zeCfg.loopThroughInverters([this, &zeCfg](ZeroExport_Cfg_Inverter* zeCfgInv) {
        this->subscriber.addInverter(zeCfgInv->getId());
        return true; // continue loopThroughInverters
    });
}

uint32_t ZeroExport::loop() {
    if ((!this->isInitialized) || (!this->cfg->enabled)) {
        return 0; // skip when not initialized or not enabled
    }

    uint32_t Tsp = millis();
    if (static_cast<int32_t>(Tsp - this->nextExec) < 0) {
        return 0; // skip when it is to fast
    }
    this->nextExec = Tsp + 1000;

    if (this->cfg->debug) {
        Log.verbose(DebugPrint::Function::ZeroExport, "loop():");
    }

    this->cleanDeferredCfgDeletes();

    forEachCfg([this, Tsp](ZeroExport_Cfg& zeCfg) {
        // enabled
        if (!zeCfg.enabled) {
            Log.debug(DebugPrint::Function::ZeroExport, "loop(): cfg(%d) disabled", zeCfg.id);
            return true; // continue forEachCfg
        }

        // pid
        zeCfg.pid[0].loop();
        zeCfg.pid[1].loop();
        zeCfg.pid[2].loop();
        zeCfg.pid[3].loop();

        // sort inv
        int64_t y = 0;
        y += zeCfg.pid[0].getY();
        y += zeCfg.pid[1].getY();
        y += zeCfg.pid[2].getY();
        y += zeCfg.pid[3].getY();

        bool invSort = false;
        if (y > 0) {
            invSort = true;
        }
        Log.debug(DebugPrint::Function::ZeroExport, "loop(): invSort = %s", invSort ? "true" : "false");

        if ((y > -zeCfg.powerTolerance) && (y < zeCfg.powerTolerance)) {
            Log.debug(DebugPrint::Function::ZeroExport, "loop(): cfg(%d) -tol < y < tol", zeCfg.id);
            return true; // continue forEachCfg
        }

        zeCfg.loopThroughInvertersSorted(
            [this, &zeCfg, Tsp](ZeroExport_Cfg_Inverter* zeCfgInv) {
                if (!zeCfgInv->enabled) {
                    Log.debug(DebugPrint::Function::ZeroExport, "loop(): cfg(%d) inv(%d) not enabled", zeCfg.id,
                              zeCfgInv->id);
                    return true; // continue loopThroughInverters
                }

                Inverter* iv = this->sys->findInverterById(zeCfgInv->id);
                if (iv == nullptr) {
                    Log.debug(DebugPrint::Function::ZeroExport, "loop(): cfg(%d) inv(%d) iv(nullptr)", zeCfg.id,
                              zeCfgInv->id);
                    return true; // continue loopThroughInverters
                }

                if (!iv->enable) {
                    Log.debug(DebugPrint::Function::ZeroExport, "loop(): cfg(%d) inv(%d) iv(%s) not enabled", zeCfg.id,
                              zeCfgInv->id, iv->name.c_str());
                    return true; // continue loopThroughInverters
                }

                if (!iv->checkAvailable()) {
                    Log.info(DebugPrint::Function::ZeroExport, "loop(): cfg(%d) inv(%d) iv(%s) not available", zeCfg.id,
                             zeCfgInv->id, iv->name.c_str());
                    return true; // continue loopThroughInverters
                }

                if ((zeCfgInv->MaxPower == 0) && (iv->info.powerCapacity > 0))
                    zeCfgInv->MaxPower = iv->info.powerCapacity;

                int32_t y = 0;

                if ((uint8_t)zeCfgInv->invPmTarget >= ZeroExport_Cfg::pmBufferFieldsMax)
                    return true; // continue loopThroughInverters

                y = zeCfg.pid[(uint8_t)zeCfgInv->invPmTarget].getY();

                // Begrenzung yMin (Toleranz)
                if ((y > -zeCfg.powerTolerance) && (y < zeCfg.powerTolerance)) {
                    Log.info(DebugPrint::Function::ZeroExport, "loop(): cfg(%d) inv(%d) iv(%s) skip(y < Tolerance)",
                             zeCfg.id, zeCfgInv->id, iv->name.c_str());
                    return true; // continue loopThroughInverters
                }

                Log.info(DebugPrint::Function::ZeroExport, "loop(): cfg(%d) inv(%d) Stellgroesse (y = %d W)", zeCfg.id,
                         zeCfgInv->id, y);

                // increment Power
                if (y > 0) {

    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                    Log.info(DebugPrint::Function::ZeroExport, "loop(): cfg: %d, state: %d, inv: %d", zeCfg.id,
                             (uint8_t)zeCfg.state, zeCfgInv->id);
    #endif /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/

                    if (zeCfgInv->MaxPower == 0) {
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                        Log.info(DebugPrint::Function::ZeroExport,
                                 "loop(): cfg: %d, state: %d, inv: %d, no data -> not ready ", zeCfg.id,
                                 (uint8_t)zeCfg.state, zeCfgInv->id);
    #endif                           /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                        return true; // continue loopThroughInverters
                    }

                    if (zeCfgInv->waitAck > 0) {
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                        Log.debug(DebugPrint::Function::ZeroExport, "loop(): cfg: %d, state: %d, inv: %d, waitAck(%d) ",
                                  zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id, zeCfgInv->waitAck);
    #endif                           /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                        return true; // continue loopThroughInverters
                    }

                    // Pmin
                    uint16_t min = zeCfgInv->powerMin;
                    if (min < zeCfgInv->MaxPower / 100 * 2) {
                        min = zeCfgInv->MaxPower / 100 * 2;
                    }

                    // Turn On
                    if ((!iv->checkProducing()) && (y > min)) {
                        zeCfgInv->countTurnOnOff++;
                        if (zeCfgInv->countTurnOnOff > 5) {
                            zeCfgInv->countTurnOnOff = 0;
                            if (zeCfgInv->turnOff) {
                                if (this->app->setControlRequest(iv, static_cast<uint8_t>(HmSubControlCmd::TurnOn))) {
                                    zeCfgInv->waitAck = 120;
                                    Log.debug(DebugPrint::Function::ZeroExport,
                                              "loop(): cfg: %d, state: %d, inv: %d, action: doTurnOn -> waitForAck",
                                              zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                }
                            }
                            return true; // continue loopThroughInverters
                        }
                    }

                    if (!iv->checkProducing()) {
                        Log.debug(DebugPrint::Function::ZeroExport, "loop() cfg(%d) inv(%d) iv() checkProducing",
                                  zeCfg.id, zeCfgInv->id);
                        return true; // continue loopThroughInverters
                    }

                    uint16_t max = zeCfgInv->MaxPower / 100 * zeCfgInv->powerMaxTempPercent;
                    if (max > zeCfgInv->powerMax) {
                        max = zeCfgInv->powerMax;
                    }
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                    Log.debug(DebugPrint::Function::ZeroExport,
                              "loop(): cfg: %d, invId: %d, powerMax: %dW, MaxPower: %dW", zeCfg.id, zeCfgInv->id,
                              zeCfgInv->powerMax, zeCfgInv->MaxPower);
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
                    Log.info(DebugPrint::Function::ZeroExport,
                             "loop(): cfg: %d, invId: %d, limit: %d, limitNew: %d, y: %d", zeCfg.id, zeCfgInv->id,
                             zeCfgInv->limit, zeCfgInv->limitNew, y);
    #endif /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/

                    // Check Limit
                    if (zeCfgInv->limitNew == zeCfgInv->limit) {
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                        Log.debug(DebugPrint::Function::ZeroExport,
                                  "loop(): cfg: %d, state: %d, inv: %d, action: doActivePowerContr(%dW) ->"
                                  " doNone ",
                                  zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id,
                                  static_cast<uint16_t>(std::round(zeCfgInv->limitNew)));
    #endif                           /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                        return true; // continue loopThroughInverters
                    }

                    // Set Limit
                    iv->powerLimitSetPoint = {static_cast<uint16_t>(std::round(zeCfgInv->limitNew * 10.0)),
                                              AbsolutNonPersistent};
                    if (this->app->setControlRequest(iv, static_cast<uint8_t>(HmSubControlCmd::ActivePowerContr))) {
                        zeCfgInv->waitAck = 60;
                        Log.debug(
                            DebugPrint::Function::ZeroExport,
                            "ze: loop: cfg: %d, state: %d, inv: %d, action: doActivePowerContr(%dW) -> waitForAck",
                            zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id,
                            static_cast<uint16_t>(std::round(zeCfgInv->limitNew)));
                        zeCfgInv->limit = zeCfgInv->limitNew;
                    }

                    zeCfg.pid[(uint8_t)zeCfgInv->invPmTarget].setY(y);

                    if (y < zeCfg.powerTolerance)
                        return false; // break loopThroughInverters, work is done

                    return true; // continue loopThroughInverters
                }

                // decrement Power
                if (y < 0) {

    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                    Log.info(DebugPrint::Function::ZeroExport, "loop(): cfg: %d, state: %d, inv: %d", zeCfg.id,
                             (uint8_t)zeCfg.state, zeCfgInv->id);
    #endif /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/

                    if (zeCfgInv->MaxPower == 0) {
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                        Log.info(DebugPrint::Function::ZeroExport,
                                 "loop(): cfg: %d, state: %d, inv: %d, no data -> not ready ", zeCfg.id,
                                 (uint8_t)zeCfg.state, zeCfgInv->id);
    #endif                           /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                        return true; // continue loopThroughInverters
                    }

                    if (zeCfgInv->waitAck > 0) {
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                        Log.debug(DebugPrint::Function::ZeroExport, "loop(): cfg: %d, state: %d, inv: %d, waitAck(%d) ",
                                  zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id, zeCfgInv->waitAck);
    #endif                           /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                        return true; // continue loopThroughInverters
                    }

                    // Pmin
                    uint16_t min = zeCfgInv->MaxPower / 100 * 2;
                    if (min < zeCfgInv->powerMin) {
                        min = zeCfgInv->powerMin;
                    }

                    // Turn Off
                    if ((iv->checkProducing()) && (y < -(zeCfgInv->limit - min))) {
                        zeCfgInv->countTurnOnOff--;
                        if (zeCfgInv->countTurnOnOff < -5) {
                            zeCfgInv->countTurnOnOff = 0;
                            if (zeCfgInv->turnOff) {
                                if (this->app->setControlRequest(iv, static_cast<uint8_t>(HmSubControlCmd::TurnOff))) {
                                    zeCfgInv->waitAck = 120;
                                    Log.debug(DebugPrint::Function::ZeroExport,
                                              "loop(): cfg: %d, state: %d, inv: %d, action: doTurnOff -> "
                                              "waitForAck ",
                                              zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id);
                                }
                            }
                            return true; // continue loopThroughInverters
                        }
                    }

                    if (!iv->checkProducing()) {
                        Log.debug(DebugPrint::Function::ZeroExport, "loop() cfg(%d) inv(%d) iv() checkProducing",
                                  zeCfg.id, zeCfgInv->id);
                        return true; // continue loopThroughInverters
                    }

                    uint16_t max = zeCfgInv->MaxPower / 100 * zeCfgInv->powerMaxTempPercent;
                    if (max > zeCfgInv->powerMax) {
                        max = zeCfgInv->powerMax;
                    }
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                    Log.debug(DebugPrint::Function::ZeroExport,
                              "loop(): cfg: %d, invId: %d, powerMin: %dW, MinPower: %dW", zeCfg.id, zeCfgInv->id,
                              zeCfgInv->powerMin, (zeCfgInv->MaxPower / 100 * 2));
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
                    Log.info(DebugPrint::Function::ZeroExport,
                             "loop(): cfg: %d, invId: %d, limit: %d, limitNew: %d, y: %d", zeCfg.id, zeCfgInv->id,
                             zeCfgInv->limit, zeCfgInv->limitNew, y);
    #endif /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/

                    // Check Limit
                    if (zeCfgInv->limitNew == zeCfgInv->limit) {
    #ifdef ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS
                        Log.debug(DebugPrint::Function::ZeroExport,
                                  "loop(): cfg: %d, state: %d, inv: %d, action: doActivePowerContr(%dW) ->"
                                  " doNone ",
                                  zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id,
                                  static_cast<uint16_t>(std::round(zeCfgInv->limitNew)));
    #endif                           /*ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS*/
                        return true; // continue loopThroughInverters
                    }

                    // Set Limit
                    iv->powerLimitSetPoint = {static_cast<uint16_t>(std::round(zeCfgInv->limitNew * 10.0)),
                                              AbsolutNonPersistent};
                    if (this->app->setControlRequest(iv, static_cast<uint8_t>(HmSubControlCmd::ActivePowerContr))) {
                        zeCfgInv->waitAck = 60;
                        Log.debug(
                            DebugPrint::Function::ZeroExport,
                            "ze: loop: cfg: %d, state: %d, inv: %d, action: doActivePowerContr(%dW) -> waitForAck",
                            zeCfg.id, (uint8_t)zeCfg.state, zeCfgInv->id,
                            static_cast<uint16_t>(std::round(zeCfgInv->limitNew)));
                        zeCfgInv->limit = zeCfgInv->limitNew;
                    }

                    zeCfg.pid[(uint8_t)zeCfgInv->invPmTarget].setY(y);

                    if (y > -zeCfg.powerTolerance)
                        return false; // break loopThroughInverters, work is done

                    return true; // continue loopThroughInverters
                }

                return true; // continue loopThroughInverters
            },
            zeCfg.prioFunction, invSort //
        );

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

    forEachCfg([this](ZeroExport_Cfg& zeCfg) {
        if (!zeCfg.enabled) {
            return true; // continue forEachCfg, skip group
        }

        zeCfg.loopThroughInverters([this, &zeCfg](ZeroExport_Cfg_Inverter* zeCfgInv) {
            if (zeCfgInv == nullptr) {
                return true; // continue loopThroughInverters, skip nullptr inverter
            }

            if (!zeCfgInv->enabled) {
                return true; // continue loopThroughInverters, skip disabled inverter
            }

            // Finish doActivePowerContr or doPowerOn or doPowerOff or doReboot
            if (zeCfgInv->waitAck > 0) {
                zeCfgInv->waitAck--;
                Log.debug(DebugPrint::Function::ZeroExport, "ticSecond(): cfg(%d) inv(%d) waitAck(%d)", zeCfg.id,
                          zeCfgInv->id, zeCfgInv->waitAck);
                if (zeCfgInv->waitAck == 0) {

                    if (zeCfgInv->error < 2) {
                        zeCfgInv->error++;

                        // Max
                        uint16_t max = zeCfgInv->powerMax;
                        // clamp to 100%
                        if (max > zeCfgInv->MaxPower) {
                            max = zeCfgInv->MaxPower;
                        }

                        // Min
                        uint16_t min = zeCfgInv->powerMin;
                        // clamp to 2%
                        if (min < zeCfgInv->MaxPower / 100 * 2) {
                            min = zeCfgInv->MaxPower / 100 * 2;
                        }

                        if ((zeCfgInv->limit < (min + zeCfg.powerTolerance)) ||
                            (zeCfgInv->limit > (max - zeCfg.powerTolerance))) {
                            // set limit again

                            Inverter* iv = this->sys->findInverterById(zeCfgInv->getId());
                            if (nullptr == iv)
                                return true; // skip when inverter not found

                            iv->powerLimitSetPoint = {static_cast<uint16_t>(std::round(zeCfgInv->limitNew * 10.0)),
                                                      AbsolutNonPersistent};
                            if (this->app->setControlRequest(iv,
                                                             static_cast<uint8_t>(HmSubControlCmd::ActivePowerContr))) {
                                zeCfgInv->waitAck = 60;
                                Log.debug(DebugPrint::Function::ZeroExport,
                                          "eventAckSetPower(): cfg(%d) inv(%d) iv(%s) -> doActivePowerContr(%dW) -> "
                                          "waitForAck",
                                          zeCfg.id, zeCfgInv->id, iv->name.c_str());
                                zeCfgInv->limit = zeCfgInv->limitNew;
                            }
                        }
                    }

                    Log.debug(DebugPrint::Function::ZeroExport, "tickSecond(): cfg(%d) inv(%d) waitAck(%d) manual ACK",
                              zeCfg.id, zeCfgInv->id, zeCfgInv->waitAck);
                }
            }

            return true; // continue loopThroughInverters
        });

        return true; // continue forEachCfg
    });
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
            if (zeCfgInv->MaxPower > 0) {
                zeCfgInv->limitProzent = (uint8_t)((uint16_t)100 * zeCfgInv->limit / zeCfgInv->MaxPower);
            } else {
                zeCfgInv->limitProzent = 0;
            }

            if (zeCfgInv->error > 0)
                zeCfgInv->error = 0;

            Log.debug(DebugPrint::Function::ZeroExport,
                      "eventAckSetLimit(): cfg(%d) inv(%d) iv(%s) ACK limit(%d) limitProzent(%d)", zeCfg.id,
                      zeCfgInv->id, iv->name.c_str(), zeCfgInv->limit, zeCfgInv->limitProzent);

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
            Log.debug(DebugPrint::Function::ZeroExport, "eventAckSetPower(): cfg(%d) inv(%d) iv(%s) ACK", zeCfg.id,
                      zeCfgInv->id, iv->name.c_str());

            // After doPowerOn or doPowerOff do doActivePowerContr powerMin
            uint16_t min = zeCfgInv->powerMin;
            if (min < zeCfgInv->MaxPower / 100 * 2) {
                min = zeCfgInv->MaxPower / 100 * 2;
            }
            zeCfgInv->limitNew = min;

            iv->powerLimitSetPoint = {static_cast<uint16_t>(std::round(zeCfgInv->limitNew * 10.0)),
                                      AbsolutNonPersistent};
            if (this->app->setControlRequest(iv, static_cast<uint8_t>(HmSubControlCmd::ActivePowerContr))) {
                zeCfgInv->waitAck = 60;
                Log.debug(DebugPrint::Function::ZeroExport,
                          "eventAckSetPower(): cfg(%d) inv(%d) iv(%s) -> doActivePowerContr(%dW) -> waitForAck",
                          zeCfg.id, zeCfgInv->id, iv->name.c_str());
                zeCfgInv->limit = zeCfgInv->limitNew;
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
            Log.debug(DebugPrint::Function::ZeroExport, "eventAckSetReboot(): cfg(%d) inv(%d) iv(%s) ACK", zeCfg.id,
                      zeCfgInv->id, iv->name.c_str());

            // After doReboot do doActivePowerContr powerMin
            uint16_t min = zeCfgInv->powerMin;
            if (min < zeCfgInv->MaxPower / 100 * 2) {
                min = zeCfgInv->MaxPower / 100 * 2;
            }
            zeCfgInv->limitNew     = min;
            iv->powerLimitSetPoint = {static_cast<uint16_t>(std::round(zeCfgInv->limitNew * 10.0)),
                                      AbsolutNonPersistent};
            if (this->app->setControlRequest(iv, static_cast<uint8_t>(HmSubControlCmd::ActivePowerContr))) {
                zeCfgInv->waitAck = 60;
                Log.debug(DebugPrint::Function::ZeroExport,
                          "eventAckSetReboot(): cfg(%d) inv(%d) iv(%s) -> doActivePowerContr(%dW) -> waitForAck",
                          zeCfg.id, zeCfgInv->id, iv->name.c_str(), zeCfgInv->limitNew);
                zeCfgInv->limit = zeCfgInv->limitNew;
            }

            return true; // continue loopThroughInverters
        });

        return true; // continue forEachCfg
    });
}

void ZeroExport::eventInverterDataUpdate(const uint8_t index, const AhoyLib::InverterCategory category,
                                         const AhoyLib::InverterField field, const DataManagement::DataPoint point) {
    if ((!this->isInitialized) || (!this->cfg->enabled))
        return; // skip when not initialized or not enabled

    Inverter* iv = this->sys->findInverterById(index);
    if (nullptr == iv)
        return; // skip when inverter not found

    forEachCfg([this, iv, category, field, point](ZeroExport_Cfg& zeCfg) {
        if (!zeCfg.enabled)
            return true; // continue forEachCfg

        zeCfg.loopThroughInverters([this, iv, &zeCfg, category, field, point](ZeroExport_Cfg_Inverter* zeCfgInv) {
            if (zeCfgInv == nullptr)
                return true; // continue loopThroughInverters

            if (!zeCfgInv->enabled)
                return true; // continue loopThroughInverters

            if (zeCfgInv->id != iv->getIndex())
                return true; // continue loopThroughInverters

            switch (category) {
                case AhoyLib::InverterCategory::AcChannel:
                    switch (field) {
                        case AhoyLib::InverterField::Power:
                            //                     zeCfgInv->power = (uint16_t)point.value;
                            Log.debug(DebugPrint::Function::ZeroExport,
                                      "eventInverterDataUpdate(): cfg(%d) inv(%d) power(%d W)", zeCfg.id, zeCfgInv->id,
                                      zeCfgInv->power);
                            // // Fallschirm
                            // if ((zeCfgInv->limit <= (zeCfgInv->power - 100)) || (zeCfgInv->limit >=
                            // (zeCfgInv->power + 100)))
                            // {
                            //     zeCfgInv->limit = zeCfgInv->power;
                            // }
                            break;
                        case AhoyLib::InverterField::Voltage:
                            break;
                        default:
                            return true; // continue loopThroughInverters
                            break;
                    }
                    break;
                case AhoyLib::InverterCategory::Status:
                    switch (field) {
                        case AhoyLib::InverterField::ActivePowerControl:
                            //                     // zeCfgInv->limitProzent = (uint16_t)point.value;
                            Log.debug(DebugPrint::Function::ZeroExport,
                                      "eventInverterDataUpdate(): cfg(%d) inv(%d) limitProzent(%d %%)", zeCfg.id,
                                      zeCfgInv->id, zeCfgInv->limitProzent);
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
                        case AhoyLib::InverterField::Temperature:
                            zeCfgInv->temperature = point.value;
                            Log.debug(DebugPrint::Function::ZeroExport,
                                      "eventInverterDataUpdate(): cfg(%d) inv(%d) field(%d) value(%0.1f tempC)",
                                      zeCfg.id, zeCfgInv->id, (uint8_t)field, point.value);
                            //     if (zeCfgInv->temperature > zeCfgInv->temperatureMax)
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
                        default:
                            return true; // continue loopThroughInverters
                            break;
                    }
                    break;
                case AhoyLib::InverterCategory::DcChannel1:
                    switch (field) {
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
    #endif /*ENABLE_PLUGIN_BATTERY*/
                            break;
                        default:
                            return true; // continue loopThroughInverters
                            break;
                    }
                    break;
                default:
                    return true; // continue loopThroughInverters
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

    if ((uint8_t)field >= ZeroExport_Cfg::pmBufferFieldsMax)
        return;

    forEachCfg([this, index, field, point](ZeroExport_Cfg& zeCfg) {
        if (!zeCfg.enabled)
            return true; // continue forEachCfg

        if (zeCfg.pmId != index)
            return true; // continue forEachCfg

        zeCfg.setPower(field, (int32_t)point.value);

        if (zeCfg.pmValues == 0)
            zeCfg.pmValues = 1;
        if (zeCfg.pmValues > ZeroExport_Cfg::pmBufferValuesMax)
            zeCfg.pmValues = ZeroExport_Cfg::pmBufferValuesMax;
        if (zeCfg.getPowerNewValues(field) < zeCfg.pmValues)
            return false; // skip forEachCfg - done

        switch (zeCfg.pmFunction) {
            case ZeroExport_PowerFunction::GetPowerMin:
                zeCfg.pid[(uint8_t)field].setX(zeCfg.getPowerMin(field));
                break;
            case ZeroExport_PowerFunction::GetPowerMax:
                zeCfg.pid[(uint8_t)field].setX(zeCfg.getPowerMax(field));
                break;
            case ZeroExport_PowerFunction::GetPowerAvg:
                zeCfg.pid[(uint8_t)field].setX(zeCfg.getPowerAvg(field));
                break;
            case ZeroExport_PowerFunction::GetPower:
            default:
                zeCfg.pid[(uint8_t)field].setX(zeCfg.getPower(field));
                break;
        }

        return false; // skip forEachCfg - done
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
    if (!onMqttMessageZeroExport(topic, payload))
        result = false;

    return result;
}
    #endif /*ENABLE_MQTT*/

void ZeroExport::mqttSubscribe(String gr, String payload) {
    #if defined(ENABLE_MQTT)
    mqttPublish(gr, payload);
    this->mqtt->subscribe(gr.c_str(), PubMqtt::QOS_2);
    #endif /*ENABLE_MQTT*/
}

void ZeroExport::mqttPublish(String gr, String payload, bool retain) {
    #if defined(ENABLE_MQTT)
    this->mqtt->publish(gr.c_str(), payload.c_str(), retain);
    #endif /*ENABLE_MQTT*/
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

            // /cfgs/?/*
            if (msgTopicParts[0] == "cfgs") {

                const auto topicCfg = parseTopicIndex(msgTopicParts[1]);
                if (!topicCfg)
                    return false; // no valid group

                ZeroExport_Cfg* cfg = this->findCfgById(*topicCfg);
                if (cfg == nullptr) {
                    // TODO: Log
                    return false;
                }

                if (msgTopicParts.size() == 3) {

                    // /cfgs/?/enabled
                    if (msgTopicParts[2] == "enabled") {
                        if (getBoolProperty(payload, &cfg->enabled, sizeof(&cfg->enabled))) {
                            Log.info(DebugPrint::Function::ZeroExport, "mqtt set cfg %u enabled = %u", cfg->id,
                                     cfg->enabled);
                            setup_cfg(*cfg);
                            return true;
                        }
                    }

                    // /cfgs/?/sleep
                    if (msgTopicParts[2] == "sleep") {
                        if (getBoolProperty(payload, &cfg->sleep, sizeof(&cfg->sleep))) {
                            Log.info(DebugPrint::Function::ZeroExport, "mqtt set cfg %u sleep = %u", cfg->id,
                                     cfg->sleep);
                            setup_cfg(*cfg);
                            return true;
                        }
                    }
                }

                if (msgTopicParts.size() == 4) {

                    // /cfgs/?/advanced/*
                    if (msgTopicParts[2] == "advanced") {

                        // /cfgs/?/advanced/setPoint
                        if (msgTopicParts[3] == "setPoint") {
                            if (getIntProperty(payload, &cfg->setPoint, sizeof(&cfg->setPoint))) {
                                setup_cfg(*cfg);
                                Log.info(DebugPrint::Function::ZeroExport, "mqtt set cfg %u advanced setPoint = %d ",
                                         cfg->id, cfg->setPoint);
                                return true;
                            }
                        }
                        // /cfgs/?/advanced/powerTolerance
                        if (msgTopicParts[3] == "powerTolerance") {
                            if (getIntProperty(payload, &cfg->powerTolerance, sizeof(&cfg->powerTolerance))) {
                                setup_cfg(*cfg);
                                Log.info(DebugPrint::Function::ZeroExport,
                                         "mqtt set cfg %u advanced powerTolerance = %d", cfg->id, cfg->powerTolerance);
                                return true;
                            }
                        }
                        // /cfgs/?/advanced/powerMax
                        if (msgTopicParts[3] == "powerMax") {
                            if (getIntProperty(payload, &cfg->powerMax, sizeof(&cfg->powerMax))) {
                                Log.info(DebugPrint::Function::ZeroExport, "mqtt set cfg %u advanced powerMax = %d",
                                         cfg->id, cfg->powerMax);
                                return true;
                            }
                        }
                    }
                }

                if (msgTopicParts.size() >= 5) {

                    // /cfgs/?/inverter/*
                    if (msgTopicParts[2] == "inverter") {

                        const auto topicInverter = parseTopicIndex(msgTopicParts[3]);
                        if (!topicInverter)
                            return false; // no valid Inverter

                        ZeroExport_Cfg_Inverter* iv = cfg->findInverterById(*topicInverter);
                        if (iv == nullptr) {
                            // TODO: Log
                            return false;
                        }

                        if (msgTopicParts.size() == 5) {

                            // /cfgs/?/inverter/?/enabled
                            if (msgTopicParts[4] == "enabled") {
                                if (getBoolProperty(payload, &iv->enabled, sizeof(&iv->enabled))) {
                                    setup_cfg(*cfg);
                                    Log.info(DebugPrint::Function::ZeroExport,
                                             "matt set group %u inverter %u enabled = %u", cfg->id, iv->id,
                                             iv->enabled);
                                    return true;
                                }
                            }

                            // /cfgs/?/inverter/?/powerMin
                            if (msgTopicParts[4] == "powerMin") {
                                if (getIntProperty(payload, &iv->powerMin, sizeof(&iv->powerMin))) {
                                    setup_cfg(*cfg);
                                    Log.info(DebugPrint::Function::ZeroExport,
                                             "matt set group %u inverter %u powerMin = %u", cfg->id, iv->id,
                                             iv->powerMin);
                                    return true;
                                }
                            }

                            // /cfgs/?/inverter/?/powerMax
                            if (msgTopicParts[4] == "powerMax") {
                                if (getIntProperty(payload, &iv->powerMax, sizeof(&iv->powerMax))) {
                                    setup_cfg(*cfg);
                                    Log.info(DebugPrint::Function::ZeroExport,
                                             "matt set group %u inverter %u powerMax = %u", cfg->id, iv->id,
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
    #endif /*ENABLE_MQTT*/

    #if defined(ENABLE_MQTT)
std::optional<uint8_t> ZeroExport::parseTopicIndex(std::string_view token) {
    uint8_t value        = 0;
    const auto [ptr, ec] = std::from_chars(token.data(), token.data() + token.size(), value, 10);
    if (ec != std::errc {} || ptr != token.data() + token.size())
        return std::nullopt;
    return value;
}
    #endif /*ENABLE_MQTT*/

#endif /*ENABLE_PLUGIN_ZEROEXPORT*/
