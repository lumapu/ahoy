//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __WIFIESP8266_HPP__
    #define __WIFIESP8266_HPP__

    #if defined(ESP8266)

        #include <functional>
        #include <list>
        #include <WiFiUdp.h>
        #include "network/Network.h"
        #include <ESPAsyncWebServer.h>

class WifiEsp8266 : public AhoyNetwork {
    private: /*types*/
        constexpr static uint8_t Timeout     = 20;
        constexpr static uint8_t ScanTimeout = 10;

    public:
        WifiEsp8266()
            : cnt {0}
            , scanCnt {0}
            , secTicker {1000, true}
            , wasInCh12to14 {false}
            , initialScanDone {false} {}
        virtual ~WifiEsp8266() = default;

        void begin() override {
            this->ap.enable();

            WiFi.setHostname(this->config.deviceName);
            mBSSIDList.clear();
        }

        void loop() override {
            AhoyNetwork::loop();
            this->cnt++;

            if (!this->secTicker.isTimeout())
                return;
            this->secTicker.startTimeMonitor(1000);

            switch (this->status) {
                case NetworkState::DISCONNECTED:
                    if (this->connected) {
                        this->connected      = false;
                        this->wifiConnecting = false;
                        this->onNetworkCB(false);
                        this->ap.enable();
                        MDNS.end();
                    }

        #if !defined(AP_ONLY)

                    if (strlen(this->config.stationSSID) != 0) {
                        if (!this->scanActive) {
                            DBGPRINT(F("scanning APs with SSID "));
                            DBGPRINTLN(String(this->config.stationSSID));
                            this->scanCnt    = 0;
                            this->cnt        = 0;
                            this->scanActive = true;
                            WiFi.scanNetworks(true, true, 0U, ([this]() {
                                                  if (this->config.ssidHidden)
                                                      return (uint8_t*)NULL;
                                                  return (uint8_t*)(this->config.stationSSID);
                                              })());
                        } else if (getBSSIDs()) {
                            this->status = NetworkState::SCAN_READY;
                            DBGPRINT(F("connect to network '"));
                            Serial.flush();
                            DBGPRINTLN(this->config.stationSSID);
                        }
                    }
        #endif
                    break;

                case NetworkState::SCAN_READY:
                    this->status = NetworkState::CONNECTING;
                    DBGPRINT(F("try to connect to BSSID:"));
                    uint8_t bssid[6];
                    for (int j = 0; j < 6; j++) {
                        bssid[j] = mBSSIDList.front();
                        mBSSIDList.pop_front();
                        DBGPRINT(" " + String(bssid[j], HEX));
                    }
                    DBGPRINTLN("");
                    setStaticIp();
                    WiFi.begin(this->config.stationSSID, this->config.stationPwd, 0, &bssid[0]);
                    this->wifiConnecting = true;
                    break;

                case NetworkState::CONNECTING:
                    if (isTimeout(Timeout)) {
                        WiFi.disconnect();
                        this->wifiConnecting = false;
                        this->status = mBSSIDList.empty() ? NetworkState::DISCONNECTED : NetworkState::SCAN_READY;
                    }
                    break;

                case NetworkState::CONNECTED:
                    break;

                case NetworkState::GOT_IP:
                    if (!this->connected) {
                        this->ap.disable(true);
                        this->connected = true;
                        welcome(WiFi.localIP().toString(), F("Station"));
                        MDNS.begin(this->config.deviceName);
                        MDNSResponder::hMDNSService hRes = MDNS.addService(NULL, "http", "tcp", 80);
                        MDNS.addServiceTxt(hRes, "path", "/");
                        MDNS.announce();
                        this->onNetworkCB(true);
                    }

                    MDNS.update();

                    if (WiFi.channel() > 11)
                        this->wasInCh12to14 = true;
                    break;
            }
        }

        String getIp(void) override { return WiFi.localIP().toString(); }

        String getMac(void) override { return WiFi.macAddress(); }

        bool getsWasInCh12to14() { return this->wasInCh12to14; }

    private:
        void OnEvent(WiFiEvent_t event) {
            // empty
        }

        void setStaticIp() override {
            setupIp([this](IPAddress ip, IPAddress gateway, IPAddress mask, IPAddress dns1, IPAddress dns2) -> bool {
                return WiFi.config(ip, gateway, mask, dns1, dns2);
            });
        }

        bool getBSSIDs() {
            bool result = false;
            int n       = WiFi.scanComplete();
            if (n < 0) {
                if (++this->scanCnt < 20)
                    return false;
            }
            if (n > 0) {
                mBSSIDList.clear();
                int sort[n];
                sortRSSI(&sort[0], n);
                for (int i = 0; i < n; i++) {
                    DBGPRINT("BSSID " + String(i) + ":");
                    uint8_t* bssid = WiFi.BSSID(sort[i]);
                    for (int j = 0; j < 6; j++) {
                        DBGPRINT(" " + String(bssid[j], HEX));
                        mBSSIDList.push_back(bssid[j]);
                    }
                    DBGPRINTLN("");
                }
                result = true;
            }
            this->scanActive = false;
            WiFi.scanDelete();
            return result;
        }

        bool isTimeout(uint8_t timeout) { return ((this->cnt % timeout) == 0); }

    private:
        uint8_t cnt;
        uint8_t scanCnt;
        TimeMonitor secTicker;
        std::list<uint8_t> mBSSIDList;
        bool wasInCh12to14;
        bool initialScanDone;
};

    #endif /*ESP8266*/

#endif /*__WIFIESP8266_HPP__*/
