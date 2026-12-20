//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __DEFINES_HPP__
    #define __DEFINES_HPP__

    #include <cstdint>

    #include "config/config.h"

typedef struct {
        uint8_t ch;
        uint8_t len;
        int8_t rssi;
        uint8_t packet[MAX_RF_PAYLOAD_SIZE];
        uint16_t millis;
} packet_t;

// Power Distribution Logic (PDL) is available from Firmware verison 1.01.12

typedef enum {
    AbsolutNonPersistent = 0x0000,
    RelativNonPersistent = 0x0001,
    AbsolutPersistent    = 0x0100,
    RelativPersistent    = 0x0101,
    AbsolutPersistentPDL = 0x0002,
    RelativPersistentPDL = 0x0003
} PowerLimitControlType;

union serial_u {
        uint64_t u64;
        uint8_t b[8];
};

enum {
    DISP_TYPE_T0_NONE           = 0,
    DISP_TYPE_T1_SSD1306_128X64 = 1,
    DISP_TYPE_T2_SH1106_128X64  = 2,
    //    DISP_TYPE_T3_PCD8544_84X48  = 3,
    //    DISP_TYPE_T4_SSD1306_128X32 = 4,
    //    DISP_TYPE_T5_SSD1306_64X48  = 5,
    DISP_TYPE_T6_SSD1309_128X64 = 6,
    DISP_TYPE_T7_SSD1309_128X64 = 7,
    DISP_TYPE_T8_SSD1309_128X64 = 8,
    DISP_TYPE_T9_EPAPER         = 9,
    DISP_TYPE_T10_EPAPER        = 10,
    DISP_TYPE_T11_SHARP         = 11,
    DISP_TYPE_T12_EPAPER        = 12
};

typedef struct {
        uint32_t rxFail;
        uint32_t rxFailNoAnswer;
        uint32_t rxSuccess;
        uint32_t frmCnt;
        uint32_t txCnt;
        uint32_t retransmits;
        uint16_t ivLoss;  // lost frames (from GetLossRate)
        uint16_t ivSent;  // sent frames (from GetLossRate)
        uint16_t dtuLoss; // current DTU lost frames (since last GetLossRate)
        uint16_t dtuSent; // current DTU sent frames (since last GetLossRate)
} statistics_t;

enum class tristate : uint8_t { Invalid = 0, False = 1, True = 2 };

inline bool toBool(tristate v) { return v == tristate::True; }

inline bool isTrue(tristate v) { return v == tristate::True; }

inline tristate toTristate(bool v) { return v ? tristate::True : tristate::False; }

#endif /*__DEFINES_HPP__*/
