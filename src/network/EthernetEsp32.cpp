//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "EthernetEsp32.h"

#if defined(ETHERNET)

EthernetEsp32::EthernetEsp32()
    : mode { Mode::WIRELESS }
{}

void EthernetEsp32::begin() {
    this->mode = Mode::WIRELESS;
    this->ap.enable();
    WifiEsp32::begin();

    if(!this->config.ethEnabled)
        return;

    this->ethSpi.begin(this->config.pinout->miso, this->config.pinout->mosi, this->config.pinout->sck, this->config.pinout->cs, this->config.pinout->irq, this->config.pinout->rst);
    ETH.setHostname(this->config.deviceName);
}

String EthernetEsp32::getIp(void) {
    if(Mode::WIRELESS == this->mode)
        return WifiEsp32::getIp();
    else
        return ETH.localIP().toString();
}

String EthernetEsp32::getMac(void) {
    if(Mode::WIRELESS == this->mode)
        return WifiEsp32::getMac();
    else
        return this->ethSpi.macAddress();
}

bool EthernetEsp32::isWiredConnection() {
    return (Mode::WIRED == this->mode);
}

void EthernetEsp32::OnEvent(WiFiEvent_t event) {
    WifiEsp32::OnEvent(event);

    switch(event) {
        case ARDUINO_EVENT_ETH_CONNECTED:
            this->mode = Mode::WIRED; // needed for static IP
            [[fallthrough]];
        case SYSTEM_EVENT_STA_CONNECTED:
            this->wifiConnecting = false;
            if(NetworkState::CONNECTED != this->status) {
                if(ARDUINO_EVENT_ETH_CONNECTED == event)
                    WiFi.disconnect();

                this->status = NetworkState::CONNECTED;
                NETWORK_PRINTLN_INFO("Network connected");
                setStaticIp();
            }
            break;

        case SYSTEM_EVENT_STA_GOT_IP:
            this->status = NetworkState::GOT_IP;
            if(this->ap.isEnabled())
                this->ap.disable(false);

            this->mode = Mode::WIRELESS;
            if(!this->connected) {
                this->connected = true;
                NETWORK_PRINT_INFO(WiFi.localIP().toString());
                NETWORK_PRINT_INFO(" ");
                NETWORK_PRINTLN_INFO("(Station WiFi)");
                MDNS.begin(this->config.deviceName);
                this->onNetworkCB(true);
            }
            break;

        case ARDUINO_EVENT_ETH_GOT_IP:
            this->status = NetworkState::GOT_IP;
            this->mode = Mode::WIRED;
            if(!this->connected) {
                this->ap.disable(false);
                this->connected = true;
                NETWORK_PRINT_INFO(ETH.localIP().toString());
                NETWORK_PRINT_INFO(" ");
                NETWORK_PRINTLN_INFO("(Station Ethernet)");
                MDNS.begin(this->config.deviceName);
                this->onNetworkCB(true);
                WiFi.disconnect();
            }
            break;

        case ARDUINO_EVENT_ETH_STOP:
            [[fallthrough]];
        case ARDUINO_EVENT_ETH_DISCONNECTED:
            this->status = NetworkState::DISCONNECTED;
            if(this->connected) {
                this->mode = Mode::WIRELESS;
                this->connected = false;
                this->onNetworkCB(false);
                MDNS.end();
                WifiEsp32::begin();
            }
            break;

        case ARDUINO_EVENT_WIFI_STA_LOST_IP:
            [[fallthrough]];
        case ARDUINO_EVENT_WIFI_STA_STOP:
            [[fallthrough]];
        case SYSTEM_EVENT_STA_DISCONNECTED:
            this->status = NetworkState::DISCONNECTED;
            if(this->connected && (Mode::WIRELESS == this->mode)) {
                this->connected = false;
                this->onNetworkCB(false);
                MDNS.end();
                WifiEsp32::begin();
            }
            break;

        default:
            break;
    }
}

void EthernetEsp32::setStaticIp() {
    setupIp([this](IPAddress ip, IPAddress gateway, IPAddress mask, IPAddress dns1, IPAddress dns2) -> void {
        if(Mode::WIRELESS == this->mode)
            WiFi.config(ip, gateway, mask, dns1, dns2);
        else
            ETH.config(ip, gateway, mask, dns1, dns2);
    });
}

#endif /*ETHERNET_W5500*/