//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __NETWORKCONFIG_HPP__
    #define __NETWORKCONFIG_HPP__

    #include <Arduino.h>
    #include <utility>
    #include <cstdint>
    #include <cstring>

    #if defined(ESP32)
        #include <ESPAsyncWebServer.h>
        #include <WiFiType.h>
        #include <ESPmDNS.h>
    #else
        #include <ESP8266WiFi.h>
        #include <ESP8266mDNS.h>
        #include <ESPAsyncUDP.h>

enum {
    SYSTEM_EVENT_STA_CONNECTED = 1,
    ARDUINO_EVENT_ETH_CONNECTED,
    SYSTEM_EVENT_STA_GOT_IP,
    ARDUINO_EVENT_ETH_GOT_IP,
    ARDUINO_EVENT_WIFI_STA_LOST_IP,
    ARDUINO_EVENT_WIFI_STA_STOP,
    SYSTEM_EVENT_STA_DISCONNECTED,
    ARDUINO_EVENT_ETH_STOP,
    ARDUINO_EVENT_ETH_DISCONNECTED
};
    #endif
    #include <DNSServer.h>
    #include "utils/DebugPrint.hpp"

class NetworkConfig {
    public: /* types */
        struct StaticIp {
                uint8_t ip[4];
                uint8_t mask[4];
                uint8_t dns1[4];
                uint8_t dns2[4];
                uint8_t gateway[4];
        };

    #if defined(ETHERNET)
        struct EthPinout {
                int8_t cs;
                int8_t sck;
                int8_t miso;
                int8_t mosi;
                int8_t irq;
                int8_t rst;
                EthPinout() {}
                EthPinout(int8_t cs, int8_t sck, int8_t miso, int8_t mosi, int8_t irq, int8_t rst = -1)
                    : cs {cs}
                    , sck {sck}
                    , miso {miso}
                    , mosi {mosi}
                    , irq {irq}
                    , rst {rst} {}
        };
    #else
        #define EthPinout int
    #endif

    public:
        NetworkConfig();
        NetworkConfig(const std::string deviceName, const std::string apPwd, const std::string stationSSID,
                      const std::string stationPwd, bool ssidHidden, StaticIp* staticIp = nullptr,
                      bool ethEnabled = false, EthPinout* pinout = nullptr);
        NetworkConfig(const NetworkConfig&) = delete;
        NetworkConfig(NetworkConfig&& other);

        ~NetworkConfig();

        void updateWifiCredentials(const std::string stationSSID, const std::string stationPwd);

        NetworkConfig& operator=(const NetworkConfig&) = delete;
        NetworkConfig& operator=(NetworkConfig&& other) {
            this->swap(other);
            return *this;
        }

    private:
        void swap(NetworkConfig& other);

    public:
        std::string deviceName;
        std::string apPwd;
        std::string stationSSID;
        std::string stationPwd;
        bool ssidHidden;
        StaticIp* staticIp;
    #if defined(ETHERNET)
        bool ethEnabled;
        EthPinout* pinout;
    #endif
};

#endif /*__NETWORKCONFIG_HPP__*/
