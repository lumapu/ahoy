//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __WIFI_ESP32_H__
#define __WIFI_ESP32_H__

#if defined(ESP32)
#include <functional>
#include <AsyncUDP.h>
#include "Network.h"

class WifiEsp32 : public Network {
    public:
        WifiEsp32();
        virtual ~WifiEsp32() = default;

        virtual void begin() override;

        virtual String getIp(void) override;
        virtual String getMac(void) override;

    protected:
        virtual void OnEvent(WiFiEvent_t event) override;
        virtual void setStaticIp() override;
};

#endif /*ESP32*/
#endif /*__WIFI_ESP32_H__*/
