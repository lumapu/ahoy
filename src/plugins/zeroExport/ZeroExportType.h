//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_ZEROEXPORT)

#ifndef __ZEROEXPORT_TYPE_H__
#define __ZEROEXPORT_TYPE_H__

#include <cstdint>

// enum class Inverter_DataField : uint8_t {
//     Power = 1,
//     Limit,
//     dcVoltage,
//     All = 0xFF
// };

enum class ZeroExport_State : uint8_t {
    None = 0,
    Init = 1,
    Run,
    Calc,
    Limit,
//    LimitWaitAck,
//    Restart,
//    RestartWaitAck,
//    Power,
//    PowerWaitAck
//    All = 0xFF
};

enum class ZeroExport_PowerFunction : uint8_t {
    GetPower = 0,
    GetPowerMin,
    GetPowerMax,
    GetPowerAvg
};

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

#endif /*__ZEROEXPORT_TYPE_H__*/

#endif /*ENABLE_PLUGIN_ZEROEXPORT*/