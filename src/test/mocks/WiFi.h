//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once
#include <Arduino.h>

class WiFiClass {
    public:
        String macAddress() { return String("AA:BB:CC:DD:EE:FF"); }
        int32_t RSSI() { return -65; }
};
extern WiFiClass WiFi;