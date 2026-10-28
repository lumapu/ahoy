//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "network/WifiAp.h"
#include "network/Network.h" // welcome(..)

WifiAp::WifiAp()
    : ip (192, 168, 4, 1)
    , enabled { false }
    , lastClientCnt { 0 }
    , shouldDisable { false }
    , lastDnsProcess { 0 }
{

}

void WifiAp::setup(const NetworkConfig *config) {
    this->config = config;
}

void WifiAp::loop() {
    if(this->enabled) {
        const uint32_t now = millis();
        if((now - this->lastDnsProcess) >= 5) {
            this->lastDnsProcess = now;
            this->dns.processNextRequest();
        }
    }

    if (WiFi.softAPgetStationNum() != this->lastClientCnt) {
        this->lastClientCnt = WiFi.softAPgetStationNum();
        if(this->lastClientCnt > 0)
            Log.info(DebugPrint::Function::System, "AP client connected");

        if(this->shouldDisable && this->lastClientCnt == 0) {
            Log.info(DebugPrint::Function::System, "all AP clients disconnected");
            this->shouldDisable = false;
            disable(false);
        }
    }
}

void WifiAp::enable() {
    if(this->enabled)
        return;

    Log.info(DebugPrint::Function::System, "enabled AP");
    AhoyNetwork::welcome(this->ip.toString(), "AP");

    WiFi.mode(WIFI_AP_STA);
    WiFi.softAPConfig(this->ip, this->ip, IPAddress(255, 255, 255, 0));
    if(this->config->apPwd.length() > 7)
        WiFi.softAP(this->config->deviceName.c_str(), this->config->apPwd.c_str());
    else
        WiFi.softAP(this->config->deviceName.c_str(), nullptr);

    this->dns.setErrorReplyCode(DNSReplyCode::NoError);
    this->dns.start(53, "*", this->ip);

    this->enabled = true;
    loop();
}

void WifiAp::disable(bool force) {
    if(!this->enabled)
        return;

    if(!force) {
        if(WiFi.softAPgetStationNum() > 0) {
            this->shouldDisable = true;
            return;
        }
    }

    this->shouldDisable = false;
    this->lastClientCnt = 0;

    Log.info(DebugPrint::Function::System, "disabled AP");

    WiFi.softAPdisconnect();
    yield();
    this->dns.stop();
    WiFi.mode(WIFI_STA);

    this->enabled = false;
}

bool WifiAp::isEnabled() const {
    return this->enabled;
}
