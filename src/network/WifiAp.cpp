//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "WifiAp.h"
#include "Network.h" // welcome(..)

WifiAp::WifiAp()
    : ip (192, 168, 4, 1)
    , enabled { false }
    , lastClientCnt { 0 }
{

}

void WifiAp::setup(const NetworkConfig *config) {
    this->config = config;
}

void WifiAp::loop() {
    if(this->enabled)
        this->dns.processNextRequest();

    if (WiFi.softAPgetStationNum() != this->lastClientCnt) {
        this->lastClientCnt = WiFi.softAPgetStationNum();
        if(this->lastClientCnt > 0) {
            DPRINTLN(DBG_INFO, F("AP client connected"));
        }
    }
}

void WifiAp::enable() {
    if(this->enabled)
        return;

    DPRINTLN(DBG_INFO, F("enabled AP"));
    Network::welcome(this->ip.toString(), "AP");

    WiFi.mode(WIFI_AP_STA);
    WiFi.softAPConfig(this->ip, this->ip, IPAddress(255, 255, 255, 0));
    if(strlen(this->config->apPwd) > 7)
        WiFi.softAP(this->config->deviceName, this->config->apPwd);
    else
        WiFi.softAP(this->config->deviceName, nullptr);

    this->dns.setErrorReplyCode(DNSReplyCode::NoError);
    this->dns.start(53, "*", this->ip);

    this->enabled = true;
    loop();
}

void WifiAp::disable(bool force) {
    if(!this->enabled)
        return;

    DPRINTLN(DBG_INFO, F("disabled AP"));

    if(!force) {
        if(WiFi.softAPgetStationNum() > 0)
            return;
    }

    WiFi.softAPdisconnect();
    yield();
    this->dns.stop();
    WiFi.mode(WIFI_STA);

    this->enabled = false;
}

bool WifiAp::isEnabled() const {
    return this->enabled;
}