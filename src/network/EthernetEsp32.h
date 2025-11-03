//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __ETHERNET_H__
#define __ETHERNET_H__

#if defined(ETHERNET)
#include <functional>
#include <AsyncUDP.h>
#include <ETH.h>
#include "EthernetEsp32Spi.h"
#include "Network.h"
#include "WifiEsp32.h"

class EthernetEsp32 : public WifiEsp32 {
    private:
        enum class Mode {
            WIRED,
            WIRELESS
        };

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
#endif /*__ETHERNET_H__*/
