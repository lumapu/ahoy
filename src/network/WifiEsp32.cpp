//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "WifiEsp32.h"

WifiEsp32::WifiEsp32() {
}

void WifiEsp32::begin() {
    this->ap.enable();
    DPRINTLN(DBG_INFO, "WifiEsp32::begin");

    if(strlen(this->config.stationSSID) == 0)
        return; // no station wifi defined

    WiFi.disconnect(); // clean up
    WiFi.setHostname(this->config.deviceName);
    #if !defined(AP_ONLY)
        WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
        WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
        setStaticIp();

        if(this->config.stationPwd[0] == '\0')
            return;
        WiFi.begin(this->config.stationSSID, this->config.stationPwd, WIFI_ALL_CHANNEL_SCAN);
        this->wifiConnecting = true;

        DPRINT(DBG_INFO, "connect to network '");
        DBGPRINTLN(this->config.stationSSID);
    #endif
}

String WifiEsp32::getIp(void) {
    return WiFi.localIP().toString();
}

String WifiEsp32::getMac(void) {
    return WiFi.macAddress();
}

void WifiEsp32::OnEvent(WiFiEvent_t event) {
    switch(event) {
        case ARDUINO_EVENT_WIFI_SCAN_DONE:
            begin();
            break;

        case SYSTEM_EVENT_STA_CONNECTED:
            if(NetworkState::CONNECTED != this->status) {
                this->status = NetworkState::CONNECTED;
                this->wifiConnecting = false;
            }
            break;

        case SYSTEM_EVENT_STA_GOT_IP:
            this->status = NetworkState::GOT_IP;
            welcome(WiFi.localIP().toString(), "WiFi");
            if(this->ap.isEnabled())
                this->ap.disable(false);

            if(!this->connected) {
                this->connected = true;
                MDNS.begin(this->config.deviceName);
                this->onNetworkCB(true);
            }
            break;

        case ARDUINO_EVENT_WIFI_STA_LOST_IP:
            [[fallthrough]];
        case ARDUINO_EVENT_WIFI_STA_STOP:
            [[fallthrough]];
        case SYSTEM_EVENT_STA_DISCONNECTED:
            this->status = NetworkState::DISCONNECTED;
            if(this->connected) {
                this->connected = false;
                this->onNetworkCB(false);
                MDNS.end();
                begin();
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