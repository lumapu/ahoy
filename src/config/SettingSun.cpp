//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "SettingSun.h"

SettingSun::SettingSun()
    : lat {LatMidGermany}
    , lon {LongMidGermany}
    , offsetSecMorning {0}
    , offsetSecEvening {0}
{}

const char* SettingSun::getKey() {
    constexpr static const char* const key = "sun";
    return key;
}

void SettingSun::toJson(JsonObject obj, bool includePassword) {
    obj[F("lat")]  = this->lat;
    obj[F("lon")]  = this->lon;
    obj[F("offs")] = this->offsetSecMorning;
    obj[F("offsEve")] = this->offsetSecEvening;
}

void SettingSun::fromJson(JsonObject obj) {
    getVal<float>(obj, F("lat"), &this->lat);
    getVal<float>(obj, F("lon"), &this->lon);
    getVal<int16_t>(obj, F("offs"), &this->offsetSecMorning);
    getVal<int16_t>(obj, F("offsEve"), &this->offsetSecEvening);
}
