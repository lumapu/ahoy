//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "NetworkConfig.h"

NetworkConfig::NetworkConfig()
    : deviceName {}
    , apPwd {}
    , stationSSID {}
    , stationPwd {}
    , staticIp {nullptr}
    #if defined(ETHERNET)
    , ethEnabled {false}
    , pinout {nullptr}
    #endif
{
}

NetworkConfig::NetworkConfig(const std::string deviceName, const std::string apPwd, const std::string stationSSID, const std::string stationPwd, bool ssidHidden, StaticIp *staticIp, bool ethEnabled, EthPinout *pinout) {
    this->deviceName = deviceName;
    this->apPwd = apPwd;
    this->stationSSID = stationSSID;
    this->stationPwd = stationPwd;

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
    if(nullptr != staticIp) {
        delete staticIp;
        staticIp = nullptr;
    }
}

bool NetworkConfig::updateWifiCredentials(const std::string stationSSID, const std::string stationPwd) {
    bool retval = false;

    if(this->stationSSID.length() > 0) {
        retval = true;
        this->stationSSID = stationSSID;
        this->stationPwd = stationPwd;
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