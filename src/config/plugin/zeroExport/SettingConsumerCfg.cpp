//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "SettingConsumerCfg.h"

SettingConsumerCfg::SettingConsumerCfg()
    : enabled {false}
{
    memset(this->name, 0, MaxLengthName);
}

const char* SettingConsumerCfg::getKey() {
    constexpr static const char* const key = "?";
    return key;
}

void SettingConsumerCfg::toJson(JsonObject obj, bool includePassword) {
    obj[F("enabled")] = this->enabled;
    obj[F("name")] = this->name;
}

void SettingConsumerCfg::fromJson(JsonObject obj) {
    getVal<bool>(obj, F("enabled"), &this->enabled);
    getChar(obj, F("name"), this->name, MaxLengthName);
}
