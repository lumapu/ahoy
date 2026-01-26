//-----------------------------------------------------------------------------
// 2025 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "SettingSun.h"

SettingSun::SettingSun()
    : lat {LatMidGermany}
    , lon {LongMidGermany}
    , offsetSecMorning {-20}
    , offsetSecEvening {20}
{}

const char* SettingSun::getKey() {
    constexpr static const char* const key = "sun";
    return key;
}

SettingChanges::SettingChange SettingSun::getChangeFlag() const {
    return SettingChange::Sun;
}

void SettingSun::toJson(JsonObject obj, bool includePassword) {
    int16_t morning = (0 != this->offsetSecMorning) ? this->offsetSecMorning / 60 : this->offsetSecMorning;
    int16_t evening = (0 != this->offsetSecEvening) ? this->offsetSecEvening / 60 : this->offsetSecEvening;

    obj[F("lat")]  = this->lat;
    obj[F("lon")]  = this->lon;
    obj[F("offs")] = morning;
    obj[F("offsEve")] = evening;
}

void SettingSun::fromJson(JsonObject obj, bool fromFile) {
    getVal<float>(obj, F("lat"), &this->lat);
    getVal<float>(obj, F("lon"), &this->lon);
    getVal<int16_t>(obj, F("offs"), &this->offsetSecMorning);
    getVal<int16_t>(obj, F("offsEve"), &this->offsetSecEvening);
    this->offsetSecMorning *= 60;
    this->offsetSecEvening *= 60;
}
