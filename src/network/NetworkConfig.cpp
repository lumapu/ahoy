//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "NetworkConfig.h"

NetworkConfig::NetworkConfig()
    : deviceName {nullptr}
    , apPwd {nullptr}
    , stationSSID {nullptr}
    , stationPwd {nullptr}
    , staticIp {nullptr}
    #if defined(ETHERNET)
    , ethEnabled {false}
    , pinout {nullptr}
    #endif
{
}

NetworkConfig::NetworkConfig(const char deviceName[], const char apPwd[], const char stationSSID[], const char stationPwd[], bool ssidHidden, StaticIp *staticIp, bool ethEnabled, EthPinout *pinout) {
    copy(this->deviceName, deviceName);
    copy(this->apPwd, apPwd);
    copy(this->stationSSID, stationSSID);
    copy(this->stationPwd, stationPwd);

    this->ssidHidden = ssidHidden;

    if(nullptr != staticIp) {
        this->staticIp = new StaticIp();
        std::memcpy(this->staticIp, staticIp, sizeof(StaticIp));
    }

    #if defined(ETHERNET)
    this->ethEnabled = ethEnabled;
    this->pinout = new EthPinout();
    std::memcpy(this->pinout, pinout, sizeof(EthPinout));
    #endif
}

NetworkConfig::NetworkConfig(NetworkConfig &&other) : NetworkConfig {} {
    this->swap( other );
}

NetworkConfig::~NetworkConfig() {
    delete[] deviceName;
    delete[] apPwd;
    delete[] stationSSID;
    delete[] stationPwd;
    deviceName = apPwd = stationSSID = stationPwd = nullptr;

    if(nullptr != staticIp) {
        delete staticIp;
        staticIp = nullptr;
    }
}

bool NetworkConfig::updateWifiCredentials(const char stationSSID[], const char stationPwd[]) {
    bool retval = false;

    if(nullptr != this->stationSSID) {
        retval = true;
        copy(this->stationSSID, stationSSID);
        copy(this->stationPwd, stationPwd);
    }

    return retval;
}

void NetworkConfig::swap(NetworkConfig &other) {
    std::swap(this->deviceName, other.deviceName);
    std::swap(this->apPwd, other.apPwd);
    std::swap(this->stationSSID, other.stationSSID);
    std::swap(this->stationPwd, other.stationPwd);
    std::swap(this->ssidHidden, other.ssidHidden);
    std::swap(this->staticIp, other.staticIp);
    #if defined(ETHERNET)
    std::swap(this->ethEnabled, other.ethEnabled);
    std::swap(this->pinout, other.pinout);
    #endif
}

void NetworkConfig::copy(char *&dest, const char *src) {
    if (src) {
        size_t len = std::strlen(src) + 1;
        dest = new char[len];
        std::memcpy(dest, src, len);
    }
}