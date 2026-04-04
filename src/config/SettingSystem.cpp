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
    , onlineUpdate {true}
    , anonymousStatistics {true}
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
    obj["name"] = this->deviceName;
    if(includePassword)
        obj["pwd"] = this->adminPwd;
    obj["prot_mask"] = this->protectionMask;
    obj["dark"] = this->darkMode;
    obj["reb"] = (bool) this->schedReboot;
    obj["region"] = this->region;
    obj["timezone"] = this->timezone;
    obj["online_update"] = this->onlineUpdate;
    obj["anonymous_stats"] = this->anonymousStatistics;
}

void SettingSystem::fromJson(JsonObject obj, bool fromFile) {
    getString(obj, "name", this->deviceName);
    getString(obj, "pwd", this->adminPwd);
    getVal<uint16_t>(obj, "prot_mask", &this->protectionMask);
    getVal<bool>(obj, "dark", &this->darkMode);
    getVal<bool>(obj, "reb", &this->schedReboot);
    getVal<uint8_t>(obj, "region", &this->region);
    getString(obj, "timezone", this->timezone);
    getVal<bool>(obj, "online_update", &this->onlineUpdate);
    getVal<bool>(obj, "anonymous_stats", &this->anonymousStatistics);

    if('\0' == this->deviceName[0])
        setDefaultDeviceName(this->deviceName);

    Protection::getInstance(this->adminPwd)->updatePassword(this->adminPwd);
}
