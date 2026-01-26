//-----------------------------------------------------------------------------
// 2025 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "SettingSystem.h"
#include "../web/Protection.h"


SettingSystem::SettingSystem()
    : adminPwd {""}
    , protectionMask {DefaultProtectionMask}
    , darkMode {false}
    , schedReboot {false}
    , region {RegionEurope}
    , timezone {Timezone}
{
    setDefaultDeviceName(this->deviceName);
}

const char* SettingSystem::getKey() {
    constexpr static const char* const key = "sys";
    return key;
}

SettingChanges::SettingChange SettingSystem::getChangeFlag() const {
    return SettingChange::System;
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

void SettingSystem::fromJson(JsonObject obj, bool fromFile) {
    getString(obj, F("name"), this->deviceName);
    getString(obj, F("pwd"), this->adminPwd);
    getVal<uint16_t>(obj, F("prot_mask"), &this->protectionMask);
    getVal<bool>(obj, F("dark"), &this->darkMode);
    getVal<bool>(obj, F("reb"), &this->schedReboot);
    getVal<uint8_t>(obj, F("region"), &this->region);
    getVal<int8_t>(obj, F("timezone"), &this->timezone);

    if('\0' == this->deviceName[0])
        setDefaultDeviceName(this->deviceName);

    Protection::getInstance(this->adminPwd)->updatePassword(this->adminPwd);
}
