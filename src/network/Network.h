//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __NETWORK_H__
#define __NETWORK_H__

#include "../core/Component.hpp"
#include "NetworkConfig.h"
#include "WifiAp.h"
#include "AsyncJson.h"
#include <WiFi.h>

class Network : public Component {
    public: /*types*/
        typedef std::function<void(bool)> OnNetworkCB;

    public:
        Network();
        virtual ~Network() = default;

        void setup(NetworkConfig&& config, OnNetworkCB onNetworkCB);
        void updateWifiCredentials(const char stationSSID[], const char stationPwd[]);
        virtual void loop();

        bool isConnected() const;
        bool isApActive();
        void disableAP(bool force);

        void scan(void);
        bool getAvailNetworks(JsonObject obj);

    public:
        virtual void begin() = 0;
        virtual String getIp() = 0;
        virtual String getMac() = 0;
        virtual uint32_t getWifiConnectCount() = 0;

        virtual bool getWasInCh12to14();
        virtual bool isWiredConnection();
        static void welcome(String ip, String info);

    protected:
        virtual void setStaticIp() = 0;
        virtual void OnEvent(WiFiEvent_t event) = 0;

        void setupIp(std::function<void(IPAddress ip, IPAddress gateway, IPAddress mask, IPAddress dns1, IPAddress dns2)> cb);
        void sortRSSI(int *sort, int n);

    protected:
        enum class NetworkState : uint8_t {
            DISCONNECTED,
            CONNECTED,
            GOT_IP,
            SCAN_READY, // ESP8266
            CONNECTING // ESP8266
        };


    protected:
        NetworkConfig config;
        bool connected;
        bool scanActive;
        bool wifiConnecting;
        bool scanFlag;
        bool initialScanDone;

        OnNetworkCB onNetworkCB;

        NetworkState status;

        WifiAp ap;

        #if defined(ESP8266)
            WiFiEventHandler wifiConnectHandler, wifiDisconnectHandler, wifiGotIPHandler;
        #endif
};

#endif /*__NETWORK_H__*/
