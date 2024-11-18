//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "SettingDtu.h"

SettingDtu::SettingDtu()
    : sendInterval {5}
    , rstValsAtMidNight {false}
    , rstValsNotAvail {false}
    , rstValsCommStop {false}
    , rstValsCommStart {false}
    , rstIncludeMaxVals {false}
    , startWithoutTime {false}
    , readGrid {true}
{}

const char* SettingDtu::getKey() {
    constexpr static const char* const key = "dtu";
    return key;
}

void SettingDtu::toJson(JsonObject obj, bool includePassword) {
    obj[F("intvl")]          = this->sendInterval;
    obj[F("rstMidNight")]    = (bool) this->rstValsAtMidNight;
    obj[F("rstNotAvail")]    = (bool) this->rstValsNotAvail;
    obj[F("rstComStop")]     = (bool) this->rstValsCommStop;
    obj[F("rstComStart")]    = (bool) this->rstValsCommStart;
    obj[F("strtWthtTime")]   = (bool) this->startWithoutTime;
    obj[F("rstMaxMidNight")] = (bool) this->rstIncludeMaxVals;
    obj[F("rdGrid")]         = (bool) this->readGrid;

    JsonArray ivArr;
    ivArr = obj.createNestedArray(F("iv"));

    for(uint8_t i = 0; i < MAX_NUM_INVERTERS; i++) {
        if(this->iv[i].serial.u64 != 0ULL) {
            JsonObject o = ivArr.createNestedObject();
            iv[i].toJson(o, includePassword);
            if(!includePassword) // not stored on littlefs
                o[F("id")] = i;
        }
    }
}

void SettingDtu::fromJson(JsonObject obj) {
    getVal<uint16_t>(obj, F("intvl"), &this->sendInterval);
    getVal<bool>(obj, F("rstMidNight"), &this->rstValsAtMidNight);
    getVal<bool>(obj, F("rstNotAvail"), &this->rstValsNotAvail);
    getVal<bool>(obj, F("rstComStop"), &this->rstValsCommStop);
    getVal<bool>(obj, F("rstComStart"), &this->rstValsCommStart);
    getVal<bool>(obj, F("strtWthtTime"), &this->startWithoutTime);
    getVal<bool>(obj, F("rstMaxMidNight"), &this->rstIncludeMaxVals);
    getVal<bool>(obj, F("rdGrid"), &this->readGrid);

    for(uint8_t i = 0; i < MAX_NUM_INVERTERS; i++) {
        if(!obj[F("iv")][i].isNull())
            iv[i].fromJson(obj[F("iv")][i]);
        else
            iv[i].serial.u64 = 0ULL;
    }
}
