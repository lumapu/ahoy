//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ESP32)
    #include "network/WifiEsp32.h"
    #include <esp_wifi.h>
    #include "utils/Scheduler.hpp"

WifiEsp32::WifiEsp32()
    : wifiWasConnected {false}
    , connectCnt {0}
    , idTimerWifiReconnect {Scheduler::InvalidTimerId} {}

void WifiEsp32::cancelReconnectTimer() {
    // A cancelled scheduler slot can immediately be reused by another component.
    Timer.cancelTimer(this->idTimerWifiReconnect);
    this->idTimerWifiReconnect = Scheduler::InvalidTimerId;
}

void WifiEsp32::armReconnectTimer() {
    cancelReconnectTimer();
    this->idTimerWifiReconnect = Timer.every([this]() { begin(); }, 30, "WiFi Reconnect");
}

void WifiEsp32::begin() {
    if (this->rebootPending.load())
        return;
    if (!this->wifiWasConnected) // enable wifi AP only if there was no connection to STA since boot
        this->ap.enable();

    armReconnectTimer();

    if (this->config.stationSSID.length() == 0)
        return; // no station wifi defined

    WiFi.disconnect(); // clean up
    WiFi.setHostname(this->config.deviceName.c_str());
    #if !defined(AP_ONLY)
    WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
    WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
    setStaticIp();

    if (this->config.stationPwd.empty())
        return;
    // Configure first, then set native IDF retries before connecting.
    WiFi.begin(this->config.stationSSID.c_str(), this->config.stationPwd.c_str(), 0, nullptr, false);
    wifi_config_t wifiConfig = {};
    if (esp_wifi_get_config(WIFI_IF_STA, &wifiConfig) == ESP_OK) {
        wifiConfig.sta.failure_retry_cnt = 3;
        esp_wifi_set_config(WIFI_IF_STA, &wifiConfig);
    }
    esp_wifi_connect();
    WiFi.setAutoReconnect(true);
    WiFi.persistent(false);
    this->wifiConnecting = true;

    Log.info(DebugPrint::Function::System, "connect to network '%s'", this->config.stationSSID.c_str());
    #endif
}

String WifiEsp32::getIp(void) { return WiFi.localIP().toString(); }

String WifiEsp32::getMac(void) { return WiFi.macAddress(); }

uint32_t WifiEsp32::getWifiConnectCount() { return this->connectCnt; }

void WifiEsp32::OnEvent(WiFiEvent_t event) {
    switch (event) {
        case ARDUINO_EVENT_WIFI_SCAN_DONE:
            begin();
            break;

        case ARDUINO_EVENT_WIFI_STA_CONNECTED:
            if (NetworkState::DISCONNECTED == this->status) {
                this->status           = NetworkState::CONNECTED;
                this->wifiConnecting   = false;
                this->wifiWasConnected = true;
                this->connectCnt++;
                // Association can succeed while DHCP is still unavailable.
                // Give address acquisition a full retry interval.
                armReconnectTimer();
            }
            break;

        case ARDUINO_EVENT_WIFI_STA_GOT_IP:
            cancelReconnectTimer();
            Log.info(DebugPrint::Function::System, "WiFi connected: BSSID=%s RSSI=%d dBm channel=%d",
                     WiFi.BSSIDstr().c_str(), WiFi.RSSI(), WiFi.channel());
            this->status = NetworkState::GOT_IP;
            welcome(WiFi.localIP().toString(), "WiFi");
            if (this->ap.isEnabled())
                this->ap.disable(false);

            if (!this->connected) {
                this->connected = true;
                MDNS.begin(this->config.deviceName.c_str());
                this->onNetworkCB(true);
            }
            break;

        case ARDUINO_EVENT_WIFI_STA_LOST_IP:
            [[fallthrough]];
        case ARDUINO_EVENT_WIFI_STA_STOP:
            [[fallthrough]];
        case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
            this->status = NetworkState::DISCONNECTED;
            if (this->connected) {
                this->connected = false;
                this->onNetworkCB(false);
                MDNS.end();
                cancelReconnectTimer();
                this->idTimerWifiReconnect = Timer.once(
                    [this]() {
                        // Scheduler releases a one-shot slot before invoking its callback.
                        this->idTimerWifiReconnect = Scheduler::InvalidTimerId;
                        begin();
                    },
                    1, "WiFi Reconnect");
            }
            break;

        default:
            break;
    }
}

void WifiEsp32::setStaticIp() {
    setupIp([this](IPAddress ip, IPAddress gateway, IPAddress mask, IPAddress dns1, IPAddress dns2) -> void {
        WiFi.config(ip, gateway, mask, dns1, dns2);
    });
}

#endif /*ESP32*/
