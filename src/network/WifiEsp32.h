//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __WIFIESP32_HPP__
    #define __WIFIESP32_HPP__

    #if defined(ESP32)

        #include <functional>
        #include <AsyncUDP.h>
        #include "network/Network.h"

class WifiEsp32 : public AhoyNetwork {
    public:
        WifiEsp32();
        virtual ~WifiEsp32() = default;

        virtual void begin() override;

        virtual String getIp() override;
        virtual String getMac() override;
        virtual uint32_t getWifiConnectCount() override;

    protected:
        virtual void OnEvent(WiFiEvent_t event) override;
        virtual void setStaticIp() override;
        void armReconnectTimer();
        void cancelReconnectTimer();

        bool wifiWasConnected;
        uint32_t connectCnt;
        uint8_t idTimerWifiReconnect;
};

    #endif /*ESP32*/

#endif /*__WIFIESP32_HPP__*/
