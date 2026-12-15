//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __HMDEFINES_HPP__
    #define __HMDEFINES_HPP__

    #include "utils/DebugPrint.hpp"
    #include <cstdint>

    #define ALL_FRAMES 0x80
    #define SINGLE_FRAME 0x81

enum class HmSubCmd : uint8_t {
    InverterDevInform_Simple = 0, // 0x00
    InverterDevInform_All    = 1, // 0x01
    GridOnProFilePara        = 2, // 0x02
    HardWareConfig           = 3, // 0x03
    SimpleCalibrationPara    = 4, // 0x04
    SystemConfigPara         = 5, // 0x05
    // GetRFVersion             = 6,  // 0x06, is not part of 'status and data' aka TX_REQ_INFO, but used for better
    // integration SetGridProfile           = 10, // 0x0a, is not part of 'status and data' aka TX_REQ_INFO, but used
    // for better integration
    RealTimeRunData_Debug   = 11, // 0x0b
    RealTimeRunData_Reality = 12, // 0x0c
    RealTimeRunData_A_Phase = 13, // 0x0d
    RealTimeRunData_B_Phase = 14, // 0x0e
    RealTimeRunData_C_Phase = 15, // 0x0f
    AlarmData               = 17, // 0x11, Alarm data - all unsent alarms
    AlarmUpdate             = 18, // 0x12, Alarm data - all pending alarms
    RecordData              = 19, // 0x13
    InternalData            = 20, // 0x14
    GetLossRate             = 21, // 0x15
    GetSelfCheckState       = 30, // 0x1e
    InitDataState           = 0xff
};

enum class HmPacketId : uint8_t {
    GetIvRFVersion = 0x06,
    // GetDtuRFVersion  = 0x07,
    WriteGridProfile = 0x0A,
    FirmwareDownload = 0x0E,
    StatusAndCommand = 0x15,
    SeedExchange     = 0x35,
    ConfigExchange   = 0x36,
    Unknown          = 0x41,
    ControlCommand   = 0x51,
    IvRssi           = 0x53,
    ChannelChange    = 0x56,

    Undefined = 0xff,
};

enum class HmSubControlCmd : uint8_t {
    TurnOn                  = 0,  // 0x00
    TurnOff                 = 1,  // 0x01
    Restart                 = 2,  // 0x02
    Lock                    = 3,  // 0x03
    Unlock                  = 4,  // 0x04
    ActivePowerContr        = 11, // 0x0b
    ReactivePowerContr      = 12, // 0x0c
    PFSet                   = 13, // 0x0d
    CleanState_LockAndAlarm = 20, // 0x14
    SelfInspection          = 40, // 0x28, self-inspection of grid-connected protection files
    Init                    = 0xff
};

static constexpr uint8_t PayloadChunkSize = 16;

// inverter generations
enum { IV_MI = 0, IV_HM, IV_HMS, IV_HMT, IV_MIT, IV_UNKNOWN };
const char* const generationNames[] = {"MI", "HM", "HMS", "HMT", "MIT", "UNKNOWN"};

const char* const fields[] = {"U_DC",
                              "I_DC",
                              "P_DC",
                              "YieldDay",
                              "YieldWeek",
                              "YieldTotal",
                              "U_AC",
                              "U_AC_1N",
                              "U_AC_2N",
                              "U_AC_3N",
                              "U_AC_12",
                              "U_AC_23",
                              "U_AC_31",
                              "I_AC",
                              "I_AC_1",
                              "I_AC_2",
                              "I_AC_3",
                              "P_AC",
                              "F_AC",
                              "Temp",
                              "PF_AC",
                              "Efficiency",
                              "Irradiation",
                              "Q_AC",
                              "ALARM_MES_ID",
                              "FWVersion",
                              "FWBuildYear",
                              "FWBuildMonthDay",
                              "FWBuildHourMinute",
                              "BootloaderVersion",
                              "active_PowerLimit",
                              "HWPartNumber",
                              "HWVersion",
                              "GridProfileCode",
                              "GridProfileVersion",
                              /*"reactivePowerLimit","Powerfactor",*/ "LastAlarmCode",
                              "MaxPower",
                              "MaxTemp",
                              "NumOnline"};
const char* const notAvail = "n/a";

// mqtt discovery device classes
enum {
    DEVICE_CLS_NONE = 0,
    DEVICE_CLS_CURRENT,
    DEVICE_CLS_ENERGY,
    DEVICE_CLS_PWR,
    DEVICE_CLS_VOLTAGE,
    DEVICE_CLS_FREQ,
    DEVICE_CLS_TEMP
};
const char* const deviceClasses[] = {0, "current", "energy", "power", "voltage", "frequency", "temperature"};
enum { STATE_CLS_NONE = 0, STATE_CLS_MEASUREMENT, STATE_CLS_TOTAL_INCREASING };
const char* const stateClasses[] = {0, "measurement", "total_increasing"};
/*typedef struct {
    uint8_t    fieldId;      // field id
    uint8_t    deviceClsId;  // device class
    uint8_t    stateClsId;   // state class
} byteAssign_fieldDeviceClass;
const byteAssign_fieldDeviceClass deviceFieldAssignment[] = {
    {FLD_UDC, DEVICE_CLS_VOLTAGE, STATE_CLS_MEASUREMENT},
    {FLD_IDC, DEVICE_CLS_CURRENT, STATE_CLS_MEASUREMENT},
    {FLD_PDC, DEVICE_CLS_PWR,     STATE_CLS_MEASUREMENT},
    {FLD_YD,  DEVICE_CLS_ENERGY,  STATE_CLS_TOTAL_INCREASING},
    {FLD_YW,  DEVICE_CLS_ENERGY,  STATE_CLS_TOTAL_INCREASING},
    {FLD_YT,  DEVICE_CLS_ENERGY,  STATE_CLS_TOTAL_INCREASING},
    {FLD_UAC, DEVICE_CLS_VOLTAGE, STATE_CLS_MEASUREMENT},
    {FLD_IAC, DEVICE_CLS_CURRENT, STATE_CLS_MEASUREMENT},
    {FLD_PAC, DEVICE_CLS_PWR,     STATE_CLS_MEASUREMENT},
    {FLD_F,   DEVICE_CLS_FREQ,    STATE_CLS_MEASUREMENT},
    {FLD_T,   DEVICE_CLS_TEMP,    STATE_CLS_MEASUREMENT},
    {FLD_PF,  DEVICE_CLS_NONE,    STATE_CLS_NONE},
    {FLD_EFF, DEVICE_CLS_NONE,    STATE_CLS_NONE},
    {FLD_IRR, DEVICE_CLS_NONE,    STATE_CLS_NONE}
};
#define DEVICE_CLS_ASSIGN_LIST_LEN     (sizeof(deviceFieldAssignment) / sizeof(byteAssign_fieldDeviceClass))
*/

enum { INV_TYPE_1CH = 0, INV_TYPE_2CH, INV_TYPE_4CH, INV_TYPE_6CH };
enum { INV_RADIO_TYPE_UNKNOWN = 0, INV_RADIO_TYPE_NRF, INV_RADIO_TYPE_CMT };

    // #define DURATION_RESERVE  {90,120} // timeout parameter to still wait after last expected frame (ms)
    #define DURATION_LISTEN_MIN 5    // time to stay at least on a listening channel (ms)
    #define DURATION_PAUSE_LASTFR 45 // how long to pause after last frame (ms)

    #define LIMIT_FAST_IV 85        // time limit to qualify an inverter as very fast answering inverter
    #define LIMIT_VERYFAST_IV 70    // time limit to qualify an inverter as very fast answering inverter
    #define LIMIT_FAST_IV_MI 35     // time limit to qualify a MI type inverter as fast answering inverter
    #define LIMIT_VERYFAST_IV_MI 25 // time limit to qualify a MI type inverter as very fast answering inverter
    #define RETRIES_FAST_IV                                                                                            \
        12 // how often shall a message be automatically retransmitted by the nRF (fast answering inverter)
    #define RETRIES_VERYFAST_IV                                                                                        \
        9 // how often shall a message be automatically retransmitted by the nRF (very fast answering inverter)

    #define MI_REQ_CH1 0x09
    #define MI_REQ_CH2 0x11
    #define MI_REQ_4CH 0x36

#endif /*__HMDEFINES_HPP__*/
