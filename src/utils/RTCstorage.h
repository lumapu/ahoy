//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __RTCSTORAGE_HPP__
    #define __RTCSTORAGE_HPP__

    #if defined(ENABLE_UTIL_RTCMEMORY)

        #define UTIL_RTCSTORAGE_VERSION 1 // 0-65535

        #include <Arduino.h>
        #include <array>
        #include <cstring>

        #include "defines.h"

        #include "plugins/history/History_Type.hpp"

// Plugins - ZeroExport
static constexpr uint8_t MaxRtcStorageInverter = 10;

// Plugins - Battery
static constexpr uint8_t MaxRtcStorageBattery = 10;

// Plugins - History
static constexpr uint8_t MaxRtcHistoryYieldHourSamples = 24;
static constexpr uint16_t MaxRtcHistoryPowerSamples    = 256;

struct RTCstorage {
        // ACHTUNG: Die Variablen müssen hier initialisiert werden,
        //          damit das RTC nicht automatisch gelöscht wird.
        //          Eine Initialisierung erfolgt nicht.
        uint32_t magic   = 0;
        uint16_t version = 0;
        uint32_t crc     = 0;

        // Plugins - ZeroExport
        std::array<uint16_t, MaxRtcStorageInverter> ivMaxCapacity {};

        // Plugins - Battery
        std::array<tristate, MaxRtcStorageBattery> state {};

        // Plugins - History
        #if defined(ENABLE_PLUGIN_HISTORY)
        Storage_graphPower graphPower {};
        Storage_graphYield graphYield {};
        #endif /*ENABLE_PLUGIN_HISTORY*/
};

    #endif /*ENABLE_UTIL_RTCMEMORY*/

#endif /*__RTCSTORAGE_HPP__*/
