//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __ETHERNETESP32_HPP__
    #define __ETHERNETESP32_HPP__

    #if defined(ETHERNET)
        #include <functional>
        #include <AsyncUDP.h>
        #include <ETH.h>
        #include "network/EthernetEsp32Spi.h"
        #include "network/Network.h"
        #include "network/WifiEsp32.h"

class EthernetEsp32 : public WifiEsp32 {
    private:
        enum class Mode { WIRED, WIRELESS };

    public:
        EthernetEsp32();
        virtual ~EthernetEsp32() = default;

        virtual void begin() override;
        virtual String getIp() override;
        virtual String getMac() override;
        virtual uint32_t getWifiConnectCount() override;
        virtual bool isWiredConnection();

    private:
        virtual void OnEvent(WiFiEvent_t event) override;
        virtual void setStaticIp() override;

    private:
        EthernetEsp32Spi ethSpi;
        Mode mode;
};

    #endif /*ETHERNET*/

#endif /*__ETHERNETESP32_HPP__*/
