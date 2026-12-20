//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "config/SettingNtp.h"

SettingNtp::SettingNtp()
    : addr {"pool.ntp.org"} // default NTP server
    , port {123}
    , interval {720} // default -> 12 hours
{}

const char* SettingNtp::getKey() {
    constexpr static const char* const key = "ntp";
    return key;
}

SettingChanges::SettingChange SettingNtp::getChangeFlag() const { return SettingChange::Ntp; }

void SettingNtp::toJson(JsonObject obj, bool includePassword) {
    obj[F("addr")]  = this->addr;
    obj[F("port")]  = this->port;
    obj[F("intvl")] = this->interval;
}

void SettingNtp::fromJson(JsonObject obj, bool fromFile) {
    getString(obj, F("addr"), this->addr);
    getVal<uint16_t>(obj, F("port"), &this->port);
    getVal<uint16_t>(obj, F("intvl"), &this->interval);

    if (this->interval < 5) // minimum 5 minutes
        this->interval = 5;
}
