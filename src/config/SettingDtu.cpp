//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "SettingDtu.h"
#include "../hm/HmInverter.hpp"

SettingDtu::SettingDtu()
    : sendInterval {5}
    , rstValsAtMidNight {false}
    , rstValsNotAvail {false}
    , rstValsCommStop {false}
    , rstValsCommStart {false}
    , rstIncludeMaxVals {false}
    , readGrid {true}
    , showAlarm223 {true}
{}

const char* SettingDtu::getKey() {
    constexpr static const char* const key = "dtu";
    return key;
}

SettingChanges::SettingChange SettingDtu::getChangeFlag() const {
    return SettingChange::Dtu;
}

void SettingDtu::toJson(JsonObject obj, bool includePassword) {
    obj[F("intvl")]          = this->sendInterval;
    obj[F("rstMidNight")]    = (bool) this->rstValsAtMidNight;
    obj[F("rstNotAvail")]    = (bool) this->rstValsNotAvail;
    obj[F("rstComStop")]     = (bool) this->rstValsCommStop;
    obj[F("rstComStart")]    = (bool) this->rstValsCommStart;
    obj[F("rstMaxMidNight")] = (bool) this->rstIncludeMaxVals;
    obj[F("rdGrid")]         = (bool) this->readGrid;
    obj[F("showAlarm223")]   = (bool) this->showAlarm223;

    JsonArray ivArr;
    ivArr = obj.createNestedArray(F("iv"));

    if(nullptr != this->sys) {
        this->sys->sortInverters();
        uint8_t nextIndex = 0;
        this->sys->loopThroughInverters([ivArr, includePassword, &nextIndex](Inverter* iv) {
            if(iv->info.serial.u64 != 0ULL) {
                JsonObject o = ivArr.createNestedObject();
                o[F("en")] = iv->enable;
                o[F("name")] = iv->name;
                o[F("sn")]   = iv->info.serial.u64;
                o[F("freq")] = iv->getCmtFrequencyIndex();
                o[F("pa")]   = iv->getPowerLevel();
                o[F("dis")]  = iv->disableNightCommunication;
                o[F("restartAtMidnight")]  = iv->restartAtMidnight;
                for(uint8_t i = 0; i < iv->info.numCh; i++) {
                    o[F("yield")][i]  = iv->yieldCorrection[i];
                    o[F("pwr")][i]    = iv->channelMaxPower[i];
                    o[F("chName")][i] = iv->channelName[i];
                }
                if(!includePassword) // not stored on littlefs
                    o[F("id")] = nextIndex++;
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
    getVal<bool>(obj, F("rstMaxMidNight"), &this->rstIncludeMaxVals);
    getVal<bool>(obj, F("rdGrid"), &this->readGrid);
    getVal<bool>(obj, F("showAlarm223"), &this->showAlarm223);

    Inverter::readGrid = this->readGrid;
    uint8_t nextIndex = 0;
    for(uint8_t i = 0; i < obj[F("iv")].size(); i++) {
        AhoyLib::HmSerial serial;
        JsonObject ivObj = obj[F("iv")][i];
        getVal<uint64_t>(ivObj, F("sn"), &serial.u64);
        Inverter *iv = this->sys->findInverterBySerial(serial);

        if(nullptr == iv)
            iv = this->sys->addInverter(serial);

        if(nullptr == iv)
            continue;

        bool remove = false;
        getVal<bool>(ivObj, F("del"), &remove);

        if(remove)
            this->sys->removeInverter(iv);
        else {
            iv->setIndex(nextIndex++); // need to be updated because the inverters can be sorted from web frontend
            getString(ivObj, F("name"), iv->name);
            getVal<uint8_t>(ivObj, F("freq"), [&iv](uint8_t val) { iv->setCmtFrequencyIndex(val); });
            getVal<uint8_t>(ivObj, F("pa"), [&iv](uint8_t val) { iv->setPowerLevel(val); });
            getVal<bool>(ivObj, F("dis"), &iv->disableNightCommunication);
            getVal<bool>(ivObj, F("restartAtMidnight"), &iv->restartAtMidnight);

            if(ivObj.containsKey(F("pwr"))) {
                uint8_t size = static_cast<uint8_t>(ivObj[F("pwr")].size());
                for(uint8_t ch = 0; ch < size; ch++) {
                    if(ivObj.containsKey(F("yield")))
                        iv->yieldCorrection[ch] = ivObj[F("yield")][ch];
                    if(ivObj.containsKey(F("pwr")))
                        iv->channelMaxPower[ch] = ivObj[F("pwr")][ch];
                    if(ivObj.containsKey(F("chName")))
                        iv->channelName[ch] = ivObj[F("chName")][ch].as<std::string>();
                }
            }
            getVal<bool>(ivObj, F("en"), &iv->enable);
        }
    }
}
