//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "config/SettingLed.h"

SettingLed::SettingLed()
    : led {LedOff, LedOff, LedOff}
    , highActive {false}
    , luminance {100}
{}

const char* SettingLed::getKey() {
    constexpr static const char* const key = "led";
    return key;
}

SettingChanges::SettingChange SettingLed::getChangeFlag() const {
    return SettingChange::Led;
}

void SettingLed::toJson(JsonObject obj, bool includePassword) {
    obj[F("d0")]       = this->led[0];
    obj[F("d1")]       = this->led[1];
    obj[F("d2")]       = this->led[2];
    obj[F("act_high")] = this->highActive;
    obj[F("lum")]      = this->luminance;
}

void SettingLed::fromJson(JsonObject obj, bool fromFile) {
    getVal<uint8_t>(obj, F("d0"), &this->led[0]);
    getVal<uint8_t>(obj, F("d1"), &this->led[1]);
    getVal<uint8_t>(obj, F("d2"), &this->led[2]);
    getVal<bool>(obj, F("act_high"), &this->highActive);
    getVal<uint8_t>(obj, F("lum"), &this->luminance);
}
