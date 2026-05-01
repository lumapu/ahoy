//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_UTIL_RTCMEMORY)

#ifndef __UTIL_RTCSTORAGE_H__
#define __UTIL_RTCSTORAGE_H__

#pragma once

#define UTIL_RTCSTORAGE_VERSION    1

#include <Arduino.h>
#include <array>
#include <cstring>

#include "defines.h"

static constexpr uint8_t MaxRtcStorageInverter = 10;
static constexpr uint8_t MaxRtcStorageBattery = 10;
static constexpr uint8_t MaxRtcHistoryYieldHourSamples = 24;
static constexpr uint16_t MaxRtcHistoryPowerSamples = 256;

struct RTCstorage {
    uint32_t magic = 0;
    uint16_t version = 0;
    uint32_t crc = 0;

    // Plugins - ZeroExport
    std::array<uint16_t, MaxRtcStorageInverter> ivMaxCapacity {};

    // Plugins - Battery
    std::array<tristate, MaxRtcStorageBattery> state {};

    // Plugins - History
    std::array<uint16_t, MaxRtcHistoryPowerSamples> historyPowerDay {};
    std::array<uint16_t, MaxRtcHistoryYieldHourSamples> historyYieldHour {};
    uint8_t historyYieldHourDayKey = 0;
};

#endif /*__UTIL_RTCSTORAGE_H__*/

#endif /*ENABLE_UTIL_RTCMEMORY*/
