//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __HISTORY_TYPE_HPP__
    #define __HISTORY_TYPE_HPP__

    #if defined(ENABLE_PLUGIN_HISTORY)

        #include <array>

// ACHTUNG: Wenn graphPowerDataLength oder graphYieldDataLength geändert wird, muss die Version des RTCstorage geändert
// werden.
constexpr static uint16_t graphPowerDataLength = 288;
constexpr static uint16_t graphYieldDataLength = 24;

struct Storage_graphPower {
        // ACHTUNG: Wenn dieses Struct geändert wird, muss die Version des RTCstorage geändert werden.
        std::array<uint32_t, (graphPowerDataLength)> data;

        void reset() { data.fill(0); }
};

struct Storage_graphYield {
        // ACHTUNG: Wenn dieses Struct geändert wird, muss die Version des RTCstorage geändert werden.
        std::array<uint32_t, (graphYieldDataLength)> consFc;
        std::array<uint32_t, (graphYieldDataLength)> solarFc;
        std::array<uint32_t, (graphYieldDataLength)> cons;
        std::array<uint32_t, (graphYieldDataLength)> solar;

        void reset() {
            consFc.fill(0);
            solarFc.fill(0);
            cons.fill(0);
            solar.fill(0);
        }
};

    #endif /*ENABLE_PLUGIN_HISTORY*/

#endif /*__HISTORY_TYPE_HPP__*/