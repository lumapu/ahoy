//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __DISPLAY_DATA_HPP__
    #define __DISPLAY_DATA_HPP__

    #include "utils/helper.h"

    #if defined(ENABLE_PLUGIN_DISPLAY)

struct DisplayData {
        float totalPower      = 0.0f; // indicate current power (W)
        float totalYieldDay   = 0.0f; // indicate day yield (Wh)
        float totalYieldTotal = 0.0f; // indicate total yield (kWh)
        uint32_t utcTs        = 0; // indicate absolute timestamp (localized utc unix time). 0 = time is not synchonized
        uint32_t pGraphStartTime = 0;         // localized starttime for power graph (e.g. sunRise)
        uint32_t pGraphEndTime   = 0;         // localized endttime for power graph (e.g. sunSet)
        uint8_t nrProducing      = 0;         // indicate number of producing inverters
        bool WifiSymbol          = false;     // indicate if WiFi is connected
        bool RadioSymbol         = false;     // indicate if radio module is connecting and working
        bool MQTTSymbol          = false;     // indicate if MQTT is connected
        int8_t WifiRSSI          = SCHAR_MIN; // indicate RSSI value for WiFi
        int8_t RadioRSSI         = SCHAR_MIN; // indicate RSSI value for radio
        IPAddress ipAddress;                  // indicate ip adress of ahoy
};

    #endif /*ENABLE_PLUGIN_DISPLAY*/

#endif /*__DISPLAY_DATA_HPP__*/
