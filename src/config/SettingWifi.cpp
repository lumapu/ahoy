//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "config/SettingWifi.h"

SettingWifi::SettingWifi()
    : isHidden {false} {
    memset(this->stationSsid, 0, MaxSsidLength);
    memset(this->stationPwd, 0, MaxPasswordLength);
    memset(this->apPwd, 0, MaxPasswordLength);
}

const char* SettingWifi::getKey() {
    constexpr static const char* const key = "wifi";
    return key;
}

SettingChanges::SettingChange SettingWifi::getChangeFlag() const { return SettingChange::Wifi; }

void SettingWifi::toJson(JsonObject obj, bool includePassword) {
    obj[F("ssid")] = this->stationSsid;
    if (includePassword) {
        obj[F("pwd")]    = this->stationPwd;
        obj[F("ap_pwd")] = this->apPwd;
    }
    obj[F("hidden")] = this->isHidden;
}

void SettingWifi::fromJson(JsonObject obj, bool fromFile) {
    getChar(obj, F("ssid"), this->stationSsid, MaxSsidLength);
    getChar(obj, F("pwd"), this->stationPwd, MaxPasswordLength);
    getVal<bool>(obj, F("hidden"), &this->isHidden);
    getChar(obj, F("ap_pwd"), this->apPwd, MaxPasswordLength);

    if (this->apPwd[0] == '\0') // prevent from having an open AP without password once Ahoy was configured
        snprintf(this->apPwd, MaxPasswordLength, defaultApPwd);
}
