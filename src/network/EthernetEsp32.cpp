//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ETHERNET)

    #include "network/EthernetEsp32.h"
    #include "utils/Scheduler.hpp"

EthernetEsp32::EthernetEsp32()
    : mode {Mode::WIRELESS} {}

void EthernetEsp32::begin() {
    this->mode = Mode::WIRELESS;
    WifiEsp32::begin();

    if (!this->config.ethEnabled)
        return;

    this->ethSpi.begin(this->config.pinout->miso, this->config.pinout->mosi, this->config.pinout->sck,
                       this->config.pinout->cs, this->config.pinout->irq, this->config.pinout->rst);
    ETH.setHostname(this->config.deviceName.c_str());
    setStaticIp();
}

String EthernetEsp32::getIp(void) {
    if (Mode::WIRELESS == this->mode)
        return WifiEsp32::getIp();
    else
        return ETH.localIP().toString();
}

String EthernetEsp32::getMac(void) {
    if (Mode::WIRELESS == this->mode)
        return WifiEsp32::getMac();
    else
        return this->ethSpi.macAddress();
}

uint32_t EthernetEsp32::getWifiConnectCount() {
    if (isWiredConnection())
        return 0;
    else
        return this->connectCnt;
}

bool EthernetEsp32::isWiredConnection() { return (Mode::WIRED == this->mode); }

void EthernetEsp32::OnEvent(WiFiEvent_t event) {
    // While Ethernet is the active interface, WiFi STA disconnect events are
    // expected (e.g. after WiFi.disconnect()) and must not trigger the base
    // WiFi reconnect/AP fallback logic.
    bool forwardToWifi = true;
    if (Mode::WIRED == this->mode) {
        switch (event) {
            case ARDUINO_EVENT_WIFI_STA_LOST_IP:
            case ARDUINO_EVENT_WIFI_STA_STOP:
            case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
                forwardToWifi = false;
                break;

            default:
                break;
        }
    }

    if (forwardToWifi)
        WifiEsp32::OnEvent(event);

    switch (event) {
        case ARDUINO_EVENT_ETH_CONNECTED:
            this->mode = Mode::WIRED; // needed for static IP
            [[fallthrough]];
        case ARDUINO_EVENT_WIFI_STA_CONNECTED:
            this->wifiConnecting = false;
            if (NetworkState::CONNECTED != this->status) {
                if (ARDUINO_EVENT_ETH_CONNECTED == event)
                    WiFi.disconnect();
                Timer.cancelTimer(this->idTimerWifiReconnect);

                this->status = NetworkState::CONNECTED;
            }
            break;

        case ARDUINO_EVENT_WIFI_STA_GOT_IP:
            this->status = NetworkState::GOT_IP;
            if (this->ap.isEnabled())
                this->ap.disable(false);

            this->mode = Mode::WIRELESS;
            if (!this->connected) {
                this->connected = true;
                welcome(WiFi.localIP().toString(), "WiFi");
                MDNS.begin(this->config.deviceName.c_str());
                this->onNetworkCB(true);
            }
            break;

        case ARDUINO_EVENT_ETH_GOT_IP:
            this->status = NetworkState::GOT_IP;
            this->mode   = Mode::WIRED;

            // Ethernet is online. Stop the WiFi reconnect ticker that was
            // created during startup, otherwise it re-enables the AP every 30s.
            Timer.cancelTimer(this->idTimerWifiReconnect);

            if (this->ap.isEnabled()) {
                Log.info(DebugPrint::Function::System, "Ethernet got IP - disabling AP");
                this->ap.disable(true);
            }

            if (!this->connected) {
                this->connected = true;
                welcome(ETH.localIP().toString(), "Ethernet");
                MDNS.begin(this->config.deviceName.c_str());
                this->onNetworkCB(true);
                WiFi.disconnect();
            }
            break;

        case ARDUINO_EVENT_ETH_STOP:
            [[fallthrough]];
        case ARDUINO_EVENT_ETH_DISCONNECTED:
            this->status = NetworkState::DISCONNECTED;
            if (this->connected) {
                this->mode      = Mode::WIRELESS;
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
        case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
            this->status = NetworkState::DISCONNECTED;
            if (this->connected && (Mode::WIRELESS == this->mode)) {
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
        if (!this->config.ethEnabled)
            WiFi.config(ip, gateway, mask, dns1, dns2);
        else
            ETH.config(ip, gateway, mask, dns1, dns2);
    });
}

#endif /*ETHERNET*/
