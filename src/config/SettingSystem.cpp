//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "config/SettingSystem.h"
#include "web/Protection.h"

SettingSystem::SettingSystem()
    : adminPwd {""}
    , language {"en"}
    , protectionMask {DefaultProtectionMask}
    , darkMode {false}
    , schedReboot {false}
    , region {RegionEurope}
    , timezone {Timezone}
    , onlineUpdate {true}
    , anonymousStatistics {true}
    , uuid {} {
    setDefaultDeviceName(this->deviceName);
}

const char* SettingSystem::getKey() {
    constexpr static const char* const key = "sys";
    return key;
}

SettingChanges::SettingChange SettingSystem::getChangeFlag() const { return SettingChange::System; }

void SettingSystem::toJson(JsonObject obj, bool includePassword) {
    obj["name"] = this->deviceName;
    if (includePassword)
        obj["pwd"] = this->adminPwd;
    obj["lang"]            = this->language;
    obj["prot_mask"]       = this->protectionMask;
    obj["dark"]            = this->darkMode;
    obj["reb"]             = (bool)this->schedReboot;
    obj["region"]          = this->region;
    obj["timezone"]        = this->timezone;
    obj["online_update"]   = this->onlineUpdate;
    obj["anonymous_stats"] = this->anonymousStatistics;
    obj["uuid"]            = this->uuid;
}

void SettingSystem::fromJson(JsonObject obj, bool fromFile) {
    getString(obj, "name", this->deviceName);
    getString(obj, "pwd", this->adminPwd);
    getString(obj, "lang", this->language);
    getVal<uint16_t>(obj, "prot_mask", &this->protectionMask);
    getVal<bool>(obj, "dark", &this->darkMode);
    getVal<bool>(obj, "reb", &this->schedReboot);
    getVal<uint8_t>(obj, "region", &this->region);
    getString(obj, "timezone", this->timezone);
    getVal<bool>(obj, "online_update", &this->onlineUpdate);
    getVal<bool>(obj, "anonymous_stats", &this->anonymousStatistics);

    getString(obj, "uuid", this->uuid);
    if (this->uuid.empty())
        this->uuid = generateUUIDv4().c_str();

    if ('\0' == this->deviceName[0])
        setDefaultDeviceName(this->deviceName);

    Protection::getInstance(this->adminPwd)->updatePassword(this->adminPwd);
}

String SettingSystem::generateUUIDv4() {
    String uuid = "";
    for (int i = 0; i < 16; i++) {
        uint8_t r = esp_random() % 256;

        // Set the special bits for version 4 and variant 1
        if (i == 6)
            r = (r & 0x0F) | 0x40;
        if (i == 8)
            r = (r & 0x3F) | 0x80;

        if (r < 16)
            uuid += "0";

        uuid += String(r, HEX);

        if (i == 3 || i == 5 || i == 7 || i == 9)
            uuid += "-";
    }
    return uuid;
}
