//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "network/Network.h"
#include "utils/Scheduler.hpp"

AhoyNetwork::AhoyNetwork()
    : Component(Type::Network)
    , connected {false}
    , scanActive {false}
    , wifiConnecting {false}
    , scanFlag {true}
    , initialScanDone {false}
    , idTimerNetwork {Scheduler::InvalidTimerId}
    , status {NetworkState::DISCONNECTED} {
    // NETWORK_SERIAL_SETUP();
}

void AhoyNetwork::setup(NetworkConfig&& config, OnNetworkCB onNetworkCB) {
    this->config      = std::move(config);
    this->onNetworkCB = onNetworkCB;

    ap.setup(&this->config);

#if defined(ESP32)
    WiFi.onEvent([this](WiFiEvent_t event, arduino_event_info_t info) -> void {
        if (this->rebootPending.load())
            return;
        OnEvent(event);
    });
#else
    wifiConnectHandler = WiFi.onStationModeConnected([this](const WiFiEventStationModeConnected& event) -> void {
        OnEvent((WiFiEvent_t)SYSTEM_EVENT_STA_CONNECTED);
    });
    wifiGotIPHandler   = WiFi.onStationModeGotIP(
        [this](const WiFiEventStationModeGotIP& event) -> void { OnEvent((WiFiEvent_t)SYSTEM_EVENT_STA_GOT_IP); });
    wifiDisconnectHandler =
        WiFi.onStationModeDisconnected([this](const WiFiEventStationModeDisconnected& event) -> void {
            OnEvent((WiFiEvent_t)SYSTEM_EVENT_STA_DISCONNECTED);
        });
#endif
}

void AhoyNetwork::updateWifiCredentials(const char stationSSID[], const char stationPwd[]) {
    this->config.updateWifiCredentials(std::string(stationSSID), std::string(stationPwd));
    Timer.cancelTimer(this->idTimerNetwork);
    this->idTimerNetwork = Timer.once([this]() { begin(); }, 1, "Network");
}

uint32_t AhoyNetwork::loop() {
    if (this->scanFlag) {
        this->scanFlag = false;
        if (!this->initialScanDone) {
            if ('\0' == this->config.stationSSID[0])
                scan();
            this->initialScanDone = true;
        }
    }

    if (this->ap.isEnabled())
        this->ap.loop();

    return 0;
}

bool AhoyNetwork::isConnected() const {
    // TODO: pruefen, ob das wirklich funktioniert
    return ((this->status == NetworkState::CONNECTED) || (this->status == NetworkState::GOT_IP));
}

bool AhoyNetwork::isApActive() { return this->ap.isEnabled(); }

void AhoyNetwork::disableAP(bool force) { this->ap.disable(force); }

bool AhoyNetwork::getAvailNetworks(JsonObject obj) {
    int n = WiFi.scanComplete();
    if (WIFI_SCAN_RUNNING == n)
        return false;

    if (n > 0) {
        JsonArray nets = obj[F("networks")].to<JsonArray>();
        int sort[n];
        char bssidStr[18];
        sortRSSI(&sort[0], n);
        for (int i = 0; i < n; ++i) {
            nets[i]["ssid"] = WiFi.SSID(sort[i]);
            nets[i]["rssi"] = WiFi.RSSI(sort[i]);
            uint8_t* bssid  = WiFi.BSSID(sort[i]);
            snprintf(bssidStr, 18, "%02X:%02X:%02X:%02X:%02X:%02X", bssid[0], bssid[1], bssid[2], bssid[3], bssid[4],
                     bssid[5]);
            nets[i]["bssid"] = String(bssidStr);
        }
    }
    this->scanActive = false;

    return true;
}

void AhoyNetwork::scan(void) {
    if (this->scanActive)
        return;
    this->scanActive = true;
    if (this->wifiConnecting) {
        this->wifiConnecting = false;
        WiFi.disconnect();
    }
    WiFi.scanDelete();
    WiFi.scanNetworks(true, true);
}

bool AhoyNetwork::getWasInCh12to14() { return false; }

bool AhoyNetwork::isWiredConnection() { return false; }

void AhoyNetwork::welcome(String ip, String info) {
    Log.info(DebugPrint::Function::System, "\n\n-------------------");
    Log.info(DebugPrint::Function::System, "Welcome to AHOY!");
    Log.info(DebugPrint::Function::System, "\npoint your browser to http://%s (%s)", ip.c_str(), info.c_str());
    Log.info(DebugPrint::Function::System, "to configure your device");
    Log.info(DebugPrint::Function::System, "-------------------\n");
}

void AhoyNetwork::setupIp(
    std::function<void(IPAddress ip, IPAddress gateway, IPAddress mask, IPAddress dns1, IPAddress dns2)> cb) {
    if (this->config.staticIp != nullptr) {
        if (this->config.staticIp->ip[0] != 0) {
            IPAddress ip(this->config.staticIp->ip);
            IPAddress mask(this->config.staticIp->mask);
            IPAddress dns1(this->config.staticIp->dns1);
            IPAddress dns2(this->config.staticIp->dns2);
            IPAddress gateway(this->config.staticIp->gateway);
            cb(ip, gateway, mask, dns1, dns2);
        }
    }
}

void AhoyNetwork::sortRSSI(int* sort, int n) {
    for (int i = 0; i < n; i++)
        sort[i] = i;
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            if (WiFi.RSSI(sort[j]) > WiFi.RSSI(sort[i]))
                std::swap(sort[i], sort[j]);
}
