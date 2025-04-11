//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __DEFINES_H__
#define __DEFINES_H__

#include <cstdint>
#include "config/config.h"

//-------------------------------------
// VERSION
//-------------------------------------
#define VERSION_MAJOR       0
#define VERSION_MINOR       9
#define VERSION_PATCH       0
#define VERSION_DEV         114
//-------------------------------------
typedef struct {
    uint8_t ch;
    uint8_t len;
    int8_t rssi;
    uint8_t packet[MAX_RF_PAYLOAD_SIZE];
    uint16_t millis;
} packet_t;

// Power Distribution Logic (PDL) is available from Firmware verison 1.01.12
// the commands are backward compatible to older verisons, which act the same
// before adding PDL feature to Ahoy
static constexpr uint16_t PDL = 0x0002;

typedef enum {
    AbsolutNonPersistent  = 0x0000, // | PDL,
    RelativNonPersistent  = 0x0001, // | PDL,
    AbsolutPersistent     = 0x0100, // | PDL,
    RelativPersistent     = 0x0101  // | PDL
} PowerLimitControlType;

union serial_u {
    uint64_t u64;
    uint8_t  b[8];
};

enum {
    DISP_TYPE_T0_NONE           = 0,
    DISP_TYPE_T1_SSD1306_128X64 = 1,
    DISP_TYPE_T2_SH1106_128X64  = 2,
    DISP_TYPE_T3_PCD8544_84X48  = 3,
    DISP_TYPE_T4_SSD1306_128X32 = 4,
    DISP_TYPE_T5_SSD1306_64X48  = 5,
    DISP_TYPE_T6_SSD1309_128X64 = 6,
    DISP_TYPE_T10_EPAPER        = 10
};

typedef struct {
    uint32_t rxFail;
    uint32_t rxFailNoAnswer;
    uint32_t rxSuccess;
    uint32_t frmCnt;
    uint32_t txCnt;
    uint32_t retransmits;
    uint16_t ivLoss;   // lost frames (from GetLossRate)
    uint16_t ivSent;   // sent frames (from GetLossRate)
    uint16_t dtuLoss;  // current DTU lost frames (since last GetLossRate)
    uint16_t dtuSent;  // current DTU sent frames (since last GetLossRate)
} statistics_t;

#endif /*__DEFINES_H__*/
