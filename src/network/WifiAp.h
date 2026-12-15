//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __WIFIAP_HPP__
    #define __WIFIAP_HPP__

    #include "network/NetworkConfig.h"

class WifiAp {
    public:
        WifiAp();
        virtual ~WifiAp() = default;

        void setup(const NetworkConfig* config);
        void loop();

        void enable();
        void disable(bool force);
        bool isEnabled() const;

    private:
        const NetworkConfig* config;
        DNSServer dns;
        IPAddress ip;
        bool enabled;
        uint8_t lastClientCnt;
        bool shouldDisable;
        uint32_t lastDnsProcess;
};

#endif /*__WIFIAP_HPP__*/
