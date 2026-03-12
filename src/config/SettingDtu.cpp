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
    obj["intvl"]          = this->sendInterval;
    obj["rstMidNight"]    = (bool) this->rstValsAtMidNight;
    obj["rstNotAvail"]    = (bool) this->rstValsNotAvail;
    obj["rstComStop"]     = (bool) this->rstValsCommStop;
    obj["rstComStart"]    = (bool) this->rstValsCommStart;
    obj["rstMaxMidNight"] = (bool) this->rstIncludeMaxVals;
    obj["rdGrid"]         = (bool) this->readGrid;
    obj["showAlarm223"]   = (bool) this->showAlarm223;

    JsonArray ivArr;
    ivArr = obj.createNestedArray("iv");

    if(nullptr != this->sys) {
        this->sys->sortInverters();
        uint8_t pos = 0;
        this->sys->loopThroughInverters([ivArr, includePassword, &pos](Inverter* iv) {
            if(iv->info.serial.u64 != 0ULL) {
                JsonObject o = ivArr.createNestedObject();
                iv->setIndex(pos);
                o["pos"] = pos++;
                o["en"] = iv->enable;
                o["name"] = iv->name;
                o["sn"]   = iv->info.serial.u64;
                o["freq"] = iv->getCmtFrequencyIndex();
                o["pa"]   = iv->getPowerLevel();
                o["dis"]  = iv->disableNightCommunication;
                o["restartAtMidnight"]  = iv->restartAtMidnight;
                o["hop"] = iv->hasChannelHopping;
                for(uint8_t i = 0; i < iv->info.numCh; i++) {
                    o["yield"][i]  = iv->yieldTotalCorrection[i];
                    o["pwr"][i]    = iv->channelMaxPower[i];
                    o["chName"][i] = iv->channelName[i];
                }
            }
        });
    }
}

void SettingDtu::fromJson(JsonObject obj, bool fromFile) {
    getVal<uint16_t>(obj, "intvl", &this->sendInterval);
    getVal<bool>(obj, "rstMidNight", &this->rstValsAtMidNight);
    getVal<bool>(obj, "rstNotAvail", &this->rstValsNotAvail);
    getVal<bool>(obj, "rstComStop", &this->rstValsCommStop);
    getVal<bool>(obj, "rstComStart", &this->rstValsCommStart);
    getVal<bool>(obj, "rstMaxMidNight", &this->rstIncludeMaxVals);
    getVal<bool>(obj, "rdGrid", &this->readGrid);
    getVal<bool>(obj, "showAlarm223", &this->showAlarm223);

    Inverter::readGrid = this->readGrid;
    int8_t pos = -2;
    for(uint8_t i = 0; i < obj["iv"].size(); i++) {
        AhoyLib::HmSerial serial;
        JsonObject ivObj = obj["iv"][i];
        getVal<uint64_t>(ivObj, "sn", &serial.u64);
        getVal<int8_t>(ivObj, "pos", &pos);

        Inverter *iv = this->sys->findInverterBySerial(serial);

        if(-1 == pos) {
            if(iv != nullptr)
                this->sys->removeInverter(iv);
        } else {
            bool modified = true; // needed if config is read from LittleFS
            getVal<bool>(ivObj, "modified", &modified);

            if(modified) {
                if(nullptr == iv)
                    iv = this->sys->addInverter(serial);

                if(fromFile)
                    iv->setIndex(i);

                getString(ivObj, "name", iv->name);
                getVal<uint8_t>(ivObj, "freq", [&iv](uint8_t val) { iv->setCmtFrequencyIndex(val); });
                getVal<uint8_t>(ivObj, "pa", [&iv](uint8_t val) { iv->setPowerLevel(val); });
                getVal<bool>(ivObj, "dis", &iv->disableNightCommunication);
                getVal<bool>(ivObj, "restartAtMidnight", &iv->restartAtMidnight);
                getVal<bool>(ivObj, "hop", [&iv](bool val) { iv->setChannelHoppingMode(val); });

                if(ivObj.containsKey("pwr")) {
                    uint8_t size = static_cast<uint8_t>(ivObj["pwr"].size());
                    for(uint8_t ch = 0; ch < size; ch++) {
                        if(ivObj.containsKey("yield"))
                            iv->yieldTotalCorrection[ch] = ivObj["yield"][ch];
                        if(ivObj.containsKey("pwr"))
                            iv->channelMaxPower[ch] = ivObj["pwr"][ch];
                        if(ivObj.containsKey("chName"))
                            iv->channelName[ch] = ivObj["chName"][ch].as<std::string>();
                    }
                }
                getVal<bool>(ivObj, "en", &iv->enable);
            }

            if(nullptr != iv)
                iv->setIndex((fromFile) ? i : pos);
        }
    }
}
