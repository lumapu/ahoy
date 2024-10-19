//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "SettingInverter.h"

SettingInverter::SettingInverter()
    : enabled {false}
    , serial {0}
    , chMaxPwr {0}
    , yieldCor {0}
    , frequency {0}
    , powerLevel {0}
    , disNightCom {false}
{
    memset(this->name, 0, MaxNameLength);
    for(uint8_t i = 0; i < 6; i++) {
        memset(this->chName[i], 0, MaxNameLength);
    }
}

const char* SettingInverter::getKey() {
    constexpr static const char* const key = "iv";
    return key;
}

void SettingInverter::toJson(JsonObject obj, bool includePassword) {
    obj[F("en")]   = this->enabled;
    obj[F("name")] = this->name;
    obj[F("sn")]   = this->serial.u64;
    obj[F("freq")] = this->frequency;
    obj[F("pa")]   = this->powerLevel;
    obj[F("dis")]  = this->disNightCom;
    for(uint8_t i = 0; i < 6; i++) {
        obj[F("yield")][i]  = this->yieldCor[i];
        obj[F("pwr")][i]    = this->chMaxPwr[i];
        obj[F("chName")][i] = this->chName[i];
    }
}

void SettingInverter::fromJson(JsonObject obj) {
    getVal<bool>(obj, F("en"), &this->enabled);
    getChar(obj, F("name"), this->name, MaxNameLength);
    getVal<uint64_t>(obj, F("sn"), &this->serial.u64);
    getVal<uint8_t>(obj, F("freq"), &this->frequency);
    getVal<uint8_t>(obj, F("pa"), &this->powerLevel);
    getVal<bool>(obj, F("dis"), &this->disNightCom);
    uint8_t size = 4;
    if(obj.containsKey(F("pwr")))
        size = obj[F("pwr")].size();
    for(uint8_t i = 0; i < size; i++) {
        if(obj.containsKey(F("yield")))
            this->yieldCor[i] = obj[F("yield")][i];
        if(obj.containsKey(F("pwr")))
            this->chMaxPwr[i] = obj[F("pwr")][i];
        if(obj.containsKey(F("chName")))
            snprintf(this->chName[i], MaxNameLength, "%s", obj[F("chName")][i].as<const char*>());
    }
}
