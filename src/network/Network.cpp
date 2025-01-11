//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "Network.h"

Network::Network()
    : connected { false }
    , scanActive { false }
    , wifiConnecting { false }
    , scanFlag { true }
    , initialScanDone{ false }
    , status { NetworkState::DISCONNECTED }
{
    //NETWORK_SERIAL_SETUP();
}

void Network::setup(NetworkConfig&& config, OnNetworkCB onNetworkCB) {
    this->config = std::move(config);
    this->onNetworkCB = onNetworkCB;

    ap.setup(&this->config);

    #if defined(ESP32)
    WiFi.onEvent([this](WiFiEvent_t event, arduino_event_info_t info) -> void {
        OnEvent(event);
    });
    #else
    wifiConnectHandler = WiFi.onStationModeConnected(
        [this](const WiFiEventStationModeConnected& event) -> void {
        OnEvent((WiFiEvent_t)SYSTEM_EVENT_STA_CONNECTED);
    });
    wifiGotIPHandler = WiFi.onStationModeGotIP(
        [this](const WiFiEventStationModeGotIP& event) -> void {
        OnEvent((WiFiEvent_t)SYSTEM_EVENT_STA_GOT_IP);
    });
    wifiDisconnectHandler = WiFi.onStationModeDisconnected(
        [this](const WiFiEventStationModeDisconnected& event) -> void {
        OnEvent((WiFiEvent_t)SYSTEM_EVENT_STA_DISCONNECTED);
    });
    #endif
}

void Network::loop() {
    if(this->scanFlag) {
        this->scanFlag = false;
        if(!this->initialScanDone) {
            if('\0' == this->config.stationSSID[0])
                scan();
            this->initialScanDone = true;
        }
    }

    if(this->ap.isEnabled())
        this->ap.loop();
}

bool Network::isConnected() const {
    return ((this->status == NetworkState::CONNECTED) || (this->status == NetworkState::GOT_IP));
}

bool Network::isApActive() {
    return this->ap.isEnabled();
}

void Network::disableAP(bool force) {
    this->ap.disable(force);
}


bool Network::getAvailNetworks(JsonObject obj) {
    int n = WiFi.scanComplete();
    if (WIFI_SCAN_RUNNING == n)
        return false;

    if(n > 0) {
        JsonArray nets = obj.createNestedArray(F("networks"));
        int sort[n];
        sortRSSI(&sort[0], n);
        for (int i = 0; i < n; ++i) {
            nets[i][F("ssid")] = WiFi.SSID(sort[i]);
            nets[i][F("rssi")] = WiFi.RSSI(sort[i]);
        }
    }
    this->scanActive = false;

    return true;
}

void Network::scan(void) {
    if(this->scanActive)
        return;
    this->scanActive = true;
    if(this->wifiConnecting) {
        this->wifiConnecting = false;
        WiFi.disconnect();
    }
    WiFi.scanDelete();
    WiFi.scanNetworks(true, true);
}

bool Network::getWasInCh12to14() {
    return false;
}

bool Network::isWiredConnection() {
    return false;
}

void Network::OnEvent(WiFiEvent_t event) {
    switch(event) {
        case SYSTEM_EVENT_STA_CONNECTED:
            [[fallthrough]];
        case ARDUINO_EVENT_ETH_CONNECTED:
            if(NetworkState::CONNECTED != this->status) {
                this->status = NetworkState::CONNECTED;
                NETWORK_PRINTLN_INFO("Network connected");
            }
            break;

        case SYSTEM_EVENT_STA_GOT_IP:
            [[fallthrough]];
        case ARDUINO_EVENT_ETH_GOT_IP:
            this->status = NetworkState::GOT_IP;
            break;

        case ARDUINO_EVENT_WIFI_STA_LOST_IP:
            [[fallthrough]];
        case ARDUINO_EVENT_WIFI_STA_STOP:
            [[fallthrough]];
        case SYSTEM_EVENT_STA_DISCONNECTED:
            [[fallthrough]];
        case ARDUINO_EVENT_ETH_STOP:
            [[fallthrough]];
        case ARDUINO_EVENT_ETH_DISCONNECTED:
            this->status = NetworkState::DISCONNECTED;
            break;

        default:
            break;
    }
}

void Network::setupIp(std::function<void(IPAddress ip, IPAddress gateway, IPAddress mask, IPAddress dns1, IPAddress dns2)> cb) {
    /*if(this->config.staticIp != nullptr) {
        if(this->config.staticIp->ip[0] != 0) {
            IPAddress ip(this->config.staticIp->ip);
            IPAddress mask(this->config.staticIp->mask);
            IPAddress dns1(this->config.staticIp->dns1);
            IPAddress dns2(this->config.staticIp->dns2);
            IPAddress gateway(this->config.staticIp->gateway);
            cb(ip, gateway, mask, dns1, dns2);
        }
    }*/
}

void Network::sortRSSI(int *sort, int n) {
    for (int i = 0; i < n; i++)
        sort[i] = i;
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            if (WiFi.RSSI(sort[j]) > WiFi.RSSI(sort[i]))
                std::swap(sort[i], sort[j]);
}