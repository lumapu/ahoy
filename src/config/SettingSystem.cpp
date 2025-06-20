//-----------------------------------------------------------------------------
// 2025 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "SettingSystem.h"


SettingSystem::SettingSystem()
    : protectionMask {DefaultProtectionMask}
    , darkMode {false}
    , schedReboot {false}
    , region {RegionEurope}
    , timezone {Timezone}
{
    setDefaultDeviceName(this->deviceName, MaxDeviceNameLength);
    memset(this->adminPwd, 0, MaxPasswordLength);
}

const char* SettingSystem::getKey() {
    constexpr static const char* const key = "sys";
    return key;
}

void SettingSystem::toJson(JsonObject obj, bool includePassword) {
    obj[F("name")] = this->deviceName;
    if(includePassword)
        obj[F("pwd")] = this->adminPwd;
    obj[F("prot_mask")] = this->protectionMask;
    obj[F("dark")] = this->darkMode;
    obj[F("reb")] = (bool) this->schedReboot;
    obj[F("region")] = this->region;
    obj[F("timezone")] = this->timezone;
}

void SettingSystem::fromJson(JsonObject obj) {
    getChar(obj, F("name"), this->deviceName, MaxDeviceNameLength);
    getChar(obj, F("pwd"), this->adminPwd, MaxPasswordLength);
    getVal<uint16_t>(obj, F("prot_mask"), &this->protectionMask);
    getVal<bool>(obj, F("dark"), &this->darkMode);
    getVal<bool>(obj, F("reb"), &this->schedReboot);
    getVal<uint8_t>(obj, F("region"), &this->region);
    getVal<int8_t>(obj, F("timezone"), &this->timezone);

    if('\0' == this->deviceName[0])
        setDefaultDeviceName(this->deviceName, MaxDeviceNameLength);
}
