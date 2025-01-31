//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "SettingDtu.h"
#include "../hm/hmInverter.h"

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

    if(nullptr != this->sys) {
        this->sys->sortInverters();
        this->sys->loopThroughInverters([ivArr, includePassword](Inverter* iv) {
            if(iv->info.serial.u64 != 0ULL) {
                JsonObject o = ivArr.createNestedObject();
                o[F("en")] = iv->enableCommunication;
                o[F("name")] = iv->name;
                o[F("sn")]   = iv->info.serial.u64;
                o[F("freq")] = iv->getFrequency();
                o[F("pa")]   = iv->getPowerLevel();
                o[F("dis")]  = iv->disableNightCommunication;
                for(uint8_t i = 0; i < iv->info.numCh; i++) {
                    o[F("yield")][i]  = iv->yieldCorrection[i];
                    o[F("pwr")][i]    = iv->channelMaxPower[i];
                    o[F("chName")][i] = iv->channelName[i];
                }
                if(!includePassword) // not stored on littlefs
                    o[F("id")] = iv->getIndex();
            }
        });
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

    Inverter::readGrid = this->readGrid;

    for(uint8_t i = 0; i < obj[F("iv")].size(); i++) {
        AhoyLib::HmSerial serial;
        getVal<uint64_t>(obj["iv"][i], F("sn"), &serial.u64);
        Inverter *iv = this->sys->findInverterBySerial(serial);

        if(nullptr == iv)
            iv = this->sys->addInverter(serial);

        if(nullptr == iv)
            continue;

        bool remove = false;
        getVal<bool>(obj[F("iv")][i], F("del"), &remove);

        if(remove) {
            Serial.println("remove");
            this->sys->removeInverter(iv);
        } else {
            iv->setIndex(i); // need to be updated because the inverters can be sorted from web frontend
            getVal<bool>(obj["iv"][i], F("en"), &iv->enableCommunication);
            getChar(obj["iv"][i], F("name"), iv->name, Inverter::MaxNameLength);
            getVal<uint8_t>(obj["iv"][i], F("freq"), [&iv](uint8_t val) { iv->setFrequency(val); });
            getVal<uint8_t>(obj["iv"][i], F("pa"), [&iv](uint8_t val) { iv->setPowerLevel(val); });
            getVal<bool>(obj["iv"][i], F("dis"), &iv->disableNightCommunication);

            if(obj["iv"][i].containsKey(F("pwr"))) {
                uint8_t size = obj["iv"][i][F("pwr")].size();
                for(uint8_t ch = 0; ch < size; ch++) {
                    if(obj["iv"][i].containsKey(F("yield")))
                        iv->yieldCorrection[ch] = obj["iv"][i][F("yield")][ch];
                    if(obj["iv"][i].containsKey(F("pwr")))
                        iv->channelMaxPower[ch] = obj["iv"][i][F("pwr")][ch];
                    if(obj["iv"][i].containsKey(F("chName")))
                        snprintf(iv->channelName[ch], Inverter::MaxNameLength, "%s", obj["iv"][i][F("chName")][ch].as<const char*>());
                }
            }
        }
    }
}
