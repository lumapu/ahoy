//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "SettingLed.h"

SettingLed::SettingLed()
    : led {LedOff, LedOff, LedOff}
    , highActive {false}
    , luminance {100}
{}

const char* SettingLed::getKey() {
    return this->key;
}

void SettingLed::toJson(JsonObject obj, bool includePassword) {
    obj[F("0")]        = this->led[0];
    obj[F("1")]        = this->led[1];
    obj[F("2")]        = this->led[2];
    obj[F("act_high")] = this->highActive;
    obj[F("lum")]      = this->luminance;
}

void SettingLed::fromJson(JsonObject obj) {
    getVal<uint8_t>(obj, F("0"), &this->led[0]);
    getVal<uint8_t>(obj, F("1"), &this->led[1]);
    getVal<uint8_t>(obj, F("2"), &this->led[2]);
    getVal<bool>(obj, F("act_high"), &this->highActive);
    getVal<uint8_t>(obj, F("lum"), &this->luminance);
}
