//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __ZEROEXPORT_TYPE_HPP__
    #define __ZEROEXPORT_TYPE_HPP__

    #if defined(ENABLE_PLUGIN_ZEROEXPORT)

        #include <cstdint>

enum class ZeroExport_State : uint8_t {
    None = 0,
    // Init = 1,
    // Run,
    Calc,
    Limit,
    Action,
    Done
};

enum class ZeroExport_PowerFunction : uint8_t { GetPower = 0, GetPowerMin, GetPowerMax, GetPowerAvg };

enum class ZeroExport_PowerTarget : uint8_t { Sum = 0, L1, L2, L3 };

typedef struct {
        int32_t Sum;
        int32_t L1;
        int32_t L2;
        int32_t L3;
} ZeroExport_PowerData;

typedef struct {
        ZeroExport_PowerData minPower;
        ZeroExport_PowerData minProz;
        ZeroExport_PowerData minId;
        ZeroExport_PowerData maxPower;
        ZeroExport_PowerData maxProz;
        ZeroExport_PowerData maxId;
} ZeroExport_PowerDataMinMaxId;

enum class ZeroExport_Cfg_Inverter_Action : uint8_t {
    doNone = 0,
    doRestart,
    doTurnOn,
    doTurnOff,
    doActivePowerContr,
    waitForAck
};

enum class SortFilter : uint8_t { LimitProzent = 0, Priorize, BattSoC };

    #endif /*ENABLE_PLUGIN_ZEROEXPORT*/

#endif /*__ZEROEXPORT_TYPE_HPP__*/
