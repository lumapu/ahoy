//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __NETWORK_HPP__
    #define __NETWORK_HPP__

    #include "core/Component.hpp"

    #include "network/NetworkConfig.h"
    #include "network/WifiAp.h"

    #include <WiFi.h>
    #include <AsyncJson.h>
    #include <atomic>

class AhoyNetwork : public Component {
    public: /*types*/
        typedef std::function<void(bool)> OnNetworkCB;

    public:
        AhoyNetwork();
        virtual ~AhoyNetwork() = default;

        void setup(NetworkConfig&& config, OnNetworkCB onNetworkCB);
        void updateWifiCredentials(const char stationSSID[], const char stationPwd[]);
        virtual uint32_t loop();

        bool isConnected() const;
        bool isApActive();
        void disableAP(bool force);
        void prepareReboot() { this->rebootPending.store(true); }

        void scan(void);
        bool getAvailNetworks(JsonObject obj);

    public:
        virtual void begin()                   = 0;
        virtual String getIp()                 = 0;
        virtual String getMac()                = 0;
        virtual uint32_t getWifiConnectCount() = 0;

        virtual bool getWasInCh12to14();
        virtual bool isWiredConnection();
        static void welcome(String ip, String info);

    protected:
        virtual void setStaticIp()              = 0;
        virtual void OnEvent(WiFiEvent_t event) = 0;

        void setupIp(
            std::function<void(IPAddress ip, IPAddress gateway, IPAddress mask, IPAddress dns1, IPAddress dns2)> cb);
        void sortRSSI(int* sort, int n);

    protected:
        enum class NetworkState : uint8_t {
            DISCONNECTED,
            CONNECTED,
            GOT_IP,
            SCAN_READY, // ESP8266
            CONNECTING  // ESP8266
        };

    protected:
        std::atomic<bool> rebootPending {false};
        NetworkConfig config;
        bool connected;
        bool scanActive;
        bool wifiConnecting;
        bool scanFlag;
        bool initialScanDone;
        uint8_t idTimerNetwork;

        OnNetworkCB onNetworkCB;

        NetworkState status;

        WifiAp ap;

    #if defined(ESP8266)
        WiFiEventHandler wifiConnectHandler, wifiDisconnectHandler, wifiGotIPHandler;
    #endif
};

#endif /*__NETWORK_HPP__*/
