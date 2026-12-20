//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __WIFIDNSRESOLVER_HPP__
    #define __WIFIDNSRESOLVER_HPP__

    #include <WiFi.h>
    #include "utils/HttpClient/platform/IDnsResolver.hpp"

class WiFiDnsResolver : public IDnsResolver {
    public:
        bool resolve(const std::string& host, uint32_t& outIpv4) override {
            IPAddress addr;
            if (!WiFi.hostByName(host.c_str(), addr))
                return false;
            outIpv4 = static_cast<uint32_t>(addr);
            return true;
        }
};

#endif /*__WIFIDNSRESOLVER_HPP__*/
