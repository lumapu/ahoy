//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __WIFI_AP_H__
#define __WIFI_AP_H__

#include "NetworkConfig.h"

class WifiAp {
    public:
        WifiAp();
        virtual ~WifiAp() = default;

        void setup(const NetworkConfig *config);
        void loop();

        void enable();
        void disable(bool force);
        bool isEnabled() const;

    private:
        const NetworkConfig *config;
        DNSServer dns;
        IPAddress ip;
        bool enabled;
        uint8_t lastClientCnt;
        bool shouldDisable;
        uint32_t lastDnsProcess;
};

#endif /*__WIFI_AP_H__*/
