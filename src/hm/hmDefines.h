//-----------------------------------------------------------------------------
// 2025 Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __HM_DEFINES_H__
#define __HM_DEFINES_H__

#include "../utils/DebugPrint.hpp"
#include <cstdint>

typedef enum {
    InverterDevInform_Simple = 0,  // 0x00
    InverterDevInform_All    = 1,  // 0x01
    GridOnProFilePara        = 2,  // 0x02
    HardWareConfig           = 3,  // 0x03
    SimpleCalibrationPara    = 4,  // 0x04
    SystemConfigPara         = 5,  // 0x05
    RealTimeRunData_Debug    = 11, // 0x0b
    RealTimeRunData_Reality  = 12, // 0x0c
    RealTimeRunData_A_Phase  = 13, // 0x0d
    RealTimeRunData_B_Phase  = 14, // 0x0e
    RealTimeRunData_C_Phase  = 15, // 0x0f
    AlarmData                = 17, // 0x11, Alarm data - all unsent alarms
    AlarmUpdate              = 18, // 0x12, Alarm data - all pending alarms
    RecordData               = 19, // 0x13
    InternalData             = 20, // 0x14
    GetLossRate              = 21, // 0x15
    GetSelfCheckState        = 30, // 0x1e
    InitDataState            = 0xff
} InfoCmdType;

typedef enum {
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
} DevControlCmdType;

// inverter generations
enum {IV_MI = 0, IV_HM, IV_HMS, IV_HMT, IV_UNKNOWN};
const char* const generationNames[] = {"MI", "HM", "HMS", "HMT", "UNKNOWN"};

const char* const fields[] = {"U_DC", "I_DC", "P_DC", "YieldDay", "YieldWeek", "YieldTotal",
        "U_AC", "U_AC_1N", "U_AC_2N", "U_AC_3N", "U_AC_12", "U_AC_23", "U_AC_31", "I_AC",
        "I_AC_1", "I_AC_2", "I_AC_3", "P_AC", "F_AC", "Temp", "PF_AC", "Efficiency", "Irradiation","Q_AC",
        "ALARM_MES_ID","FWVersion","FWBuildYear","FWBuildMonthDay","FWBuildHourMinute","BootloaderVersion",
        "active_PowerLimit", "HWPartNumber", "HWVersion", "GridProfileCode",
        "GridProfileVersion", /*"reactivePowerLimit","Powerfactor",*/ "LastAlarmCode", "MaxPower", "MaxTemp", "NumOnline"};
const char* const notAvail = "n/a";

// mqtt discovery device classes
enum {DEVICE_CLS_NONE = 0, DEVICE_CLS_CURRENT, DEVICE_CLS_ENERGY, DEVICE_CLS_PWR, DEVICE_CLS_VOLTAGE, DEVICE_CLS_FREQ, DEVICE_CLS_TEMP};
const char* const deviceClasses[] = {0, "current", "energy", "power", "voltage", "frequency", "temperature"};
enum {STATE_CLS_NONE = 0, STATE_CLS_MEASUREMENT, STATE_CLS_TOTAL_INCREASING};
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

enum {INV_TYPE_1CH = 0, INV_TYPE_2CH, INV_TYPE_4CH, INV_TYPE_6CH};
enum {INV_RADIO_TYPE_UNKNOWN = 0, INV_RADIO_TYPE_NRF, INV_RADIO_TYPE_CMT};


#define DURATION_ONEFRAME       50 // timeout parameter for each expected frame (ms)
//#define DURATION_RESERVE  {90,120} // timeout parameter to still wait after last expected frame (ms)
#define DURATION_TXFRAME        85 // timeout parameter for first transmission and first expected frame (time to first channel switch from tx start!) (ms)
#define DURATION_LISTEN_MIN      5 // time to stay at least on a listening channel (ms)
#define DURATION_PAUSE_LASTFR   45 // how long to pause after last frame (ms)

#define LIMIT_FAST_IV           85 // time limit to qualify an inverter as very fast answering inverter
#define LIMIT_VERYFAST_IV       70 // time limit to qualify an inverter as very fast answering inverter
#define LIMIT_FAST_IV_MI        35 // time limit to qualify a MI type inverter as fast answering inverter
#define LIMIT_VERYFAST_IV_MI    25 // time limit to qualify a MI type inverter as very fast answering inverter
#define RETRIES_FAST_IV         12 // how often shall a message be automatically retransmitted by the nRF (fast answering inverter)
#define RETRIES_VERYFAST_IV      9 // how often shall a message be automatically retransmitted by the nRF (very fast answering inverter)

typedef struct {
    uint32_t hwPart;
    uint16_t maxPower;
} devInfo_t;

// https://github.com/lumapu/ahoy/issues/1111
// Hardware number:
// 0xAABBCCDD
//   ^^ ------- always 10 (for MI, HM, HMS, HMT)
//     ^ ------ 0 = MI
//              1 = HM
//              1, 2 = HMS (version)
//              3 = HMT
//      ^ ----- 0 = 1 Input
//              1 = 2 Inputs
//              2 = 4 Inputs
//              3 = 6 Inputs
//       ^ ---- 0 = smallest with x inputs
//              7 = biggest with x inputs

const devInfo_t devInfo[] = {
    // MI 2nd gen; only 0x001311 is tested,
    //                  others (starting with MI-250) according to https://github.com/lumapu/ahoy/issues/1111#issuecomment-1698100571
    { 0x000111,  250 },
    { 0x000311,  300 },
    { 0x000411,  350 },
    { 0x001111,  500 },
    { 0x001311,  600 },
    { 0x001321,  600 },
    { 0x001421,  700 },
    { 0x001411,  700 },
    { 0x002111, 1000 },
    { 0x002311, 1200 },
    { 0x002511, 1500 },
    { 0x002411, 1500 },

    // MI 3rd gen
    { 0x100000,  250 },
    { 0x100010,  300 },
    { 0x100020,  350 },
    { 0x100030,  400 },
    { 0x100100,  500 },
    { 0x100110,  600 },
    { 0x100120,  700 },
    { 0x100130,  800 },
    { 0x100200, 1000 },
    { 0x100210, 1200 },
    { 0x100230, 1500 },

    // HM
    { 0x101010,  300 },
    { 0x101020,  350 },
    { 0x101030,  400 },
    { 0x101040,  400 },
    { 0x101110,  600 }, // [TSOL800(DE) ..20, HWv=2.66], [HM-600 ..20, HWv=2.66]
    { 0x101120,  700 },
    { 0x101130,  800 },
    { 0x101140,  800 },
    { 0x101200, 1000 },
    { 0x101210, 1200 },
    { 0x101230, 1500 },

    // HMS
    { 0x102021,  350 },
    { 0x102041,  400 },
    { 0x101051,  450 },
    { 0x101071,  500 },
    { 0x102111,  600 },
    { 0x101120,  700 },
    { 0x102141,  800 },
    { 0x101151,  900 },
    { 0x102171, 1000 },
    { 0x102241, 1600 },
    { 0x101251, 1800 },
    { 0x102251, 1800 },
    { 0x101271, 2000 }, // v1 grey backplane, 14A
    { 0x102271, 2000 }, // v2 black backplane, 16A

    // HMT
    { 0x103241, 1600 }, // -4T
    { 0x103251, 1800 }, // -4T
    { 0x103271, 2000 }, // -4T
    { 0x103311, 1800 }, // -6T
    { 0x103331, 2250 }  // -6T
};

#define MI_REQ_CH1 0x09
#define MI_REQ_CH2 0x11
#define MI_REQ_4CH 0x36

#endif /*__HM_DEFINES_H__*/
