//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once
#include <cstdint>
#include <string>
#include "IPAddress.h"

struct MockWiFi {
        bool hostByNameResult    = true;
        uint32_t resolvedAddress = 0x0A000001;
        int hostByNameCalls      = 0;
        std::string lastHost;

        bool hostByName(const char* host, IPAddress& out) {
            ++hostByNameCalls;
            lastHost = host ? host : "";
            if (!hostByNameResult)
                return false;
            out = IPAddress(resolvedAddress);
            return true;
        }

        void reset() { *this = MockWiFi {}; }
};

inline MockWiFi WiFi;
