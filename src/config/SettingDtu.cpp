//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "config/SettingDtu.h"
#include "hm/HmInverter.hpp"

SettingDtu::SettingDtu()
    : sendInterval {5}
    , resetTimeHour {23}
    , resetTimeMinute {59}
    , readGrid {true}
    , alarmFilterEnabled {false}
    , alarmFilterCodes {}
    , alarmFilterCount {0} {}

const char* SettingDtu::getKey() {
    constexpr static const char* const key = "dtu";
    return key;
}

SettingChanges::SettingChange SettingDtu::getChangeFlag() const { return SettingChange::Dtu; }

void SettingDtu::toJson(JsonObject obj, bool includePassword) {
    obj["intvl"]              = this->sendInterval;
    obj["resetTimeHour"]      = this->resetTimeHour;
    obj["resetTimeMinute"]    = this->resetTimeMinute;
    obj["rdGrid"]             = (bool)this->readGrid;
    obj["alarmFilterEnabled"] = (bool)this->alarmFilterEnabled;
    JsonArray alarmFilter     = obj["alarmFilterCodes"].to<JsonArray>();
    for (uint8_t i = 0; i < this->alarmFilterCount; i++)
        alarmFilter.add(this->alarmFilterCodes[i]);

    JsonArray ivArr;
    ivArr = obj["iv"].to<JsonArray>();

    if (nullptr != this->sys) {
        this->sys->sortInverters();
        uint8_t pos = 0;
        this->sys->loopThroughInverters([ivArr, includePassword, &pos](Inverter* iv) {
            if (iv->info.serial.u64 != 0ULL) {
                JsonObject o = ivArr.add<JsonObject>();
                iv->setIndex(pos);
                o["pos"]               = pos++;
                o["en"]                = iv->enable;
                o["name"]              = iv->name;
                o["sn"]                = iv->info.serial.u64;
                o["freq"]              = iv->getCmtFrequencyIndex();
                o["pa"]                = iv->getPowerLevel();
                o["dis"]               = iv->disableNightCommunication;
                o["restartAtMidnight"] = iv->restartAtMidnight;
                o["enc"]               = iv->encryptionEnabled;
                o["hop"]               = iv->hasChannelHopping;
                for (uint8_t i = 0; i < iv->info.numCh; i++) {
                    o["yield"][i]  = round(iv->yieldTotalCorrection[i] * 1000) / 1000.0;
                    o["pwr"][i]    = iv->channelMaxPower[i];
                    o["chName"][i] = iv->channelName[i];
                }
            }
        });
    }
}

void SettingDtu::fromJson(JsonObject obj, bool fromFile) {
    getVal<uint16_t>(obj, "intvl", &this->sendInterval);
    getVal<uint8_t>(obj, "resetTimeHour", &this->resetTimeHour);
    getVal<uint8_t>(obj, "resetTimeMinute", &this->resetTimeMinute);
    getVal<bool>(obj, "rdGrid", &this->readGrid);
    getVal<bool>(obj, "alarmFilterEnabled", &this->alarmFilterEnabled);

    if (!obj["alarmFilterCodes"].isNull()) {
        this->alarmFilterCount = 0;
        for (JsonVariant value : obj["alarmFilterCodes"].as<JsonArray>()) {
            const uint32_t code = value.as<uint32_t>();
            if ((code == 0) || (code > UINT16_MAX))
                continue;

            bool duplicate = false;
            for (uint8_t i = 0; i < this->alarmFilterCount; i++) {
                if (this->alarmFilterCodes[i] == code) {
                    duplicate = true;
                    break;
                }
            }

            if (!duplicate && (this->alarmFilterCount < MaxAlarmFilterCodes))
                this->alarmFilterCodes[this->alarmFilterCount++] = static_cast<uint16_t>(code);
        }
    }

    Inverter::readGrid = this->readGrid;
    int8_t pos         = -2;
    for (uint8_t i = 0; i < obj["iv"].size(); i++) {
        AhoyLib::HmSerial serial;
        JsonObject ivObj = obj["iv"][i];
        getVal<uint64_t>(ivObj, "sn", &serial.u64);
        getVal<int8_t>(ivObj, "pos", &pos);

        Inverter* iv = this->sys->findInverterBySerial(serial);

        if (-1 == pos) {
            if (iv != nullptr)
                this->sys->removeInverter(iv);
        } else {
            bool modified = true; // needed if config is read from LittleFS
            getVal<bool>(ivObj, "modified", &modified);

            if (modified) {
                if (nullptr == iv)
                    iv = this->sys->addInverter(serial);

                if (fromFile)
                    iv->setIndex(i);

                getString(ivObj, "name", iv->name);
                getVal<uint8_t>(ivObj, "freq", [&iv](uint8_t val) { iv->setCmtFrequencyIndex(val); });
                getVal<uint8_t>(ivObj, "pa", [&iv](uint8_t val) { iv->setPowerLevel(val); });
                getVal<bool>(ivObj, "dis", &iv->disableNightCommunication);
                getVal<bool>(ivObj, "restartAtMidnight", &iv->restartAtMidnight);
                if (!ivObj["enc"].isNull())
                    getVal<bool>(ivObj, "enc", [&iv](bool val) { iv->enableEncryption(val); });
                getVal<bool>(ivObj, "hop", [&iv](bool val) { iv->setChannelHoppingMode(val); });

                if (!ivObj["pwr"].isNull()) {
                    uint8_t size = static_cast<uint8_t>(ivObj["pwr"].size());
                    for (uint8_t ch = 0; ch < size; ch++) {
                        if (!ivObj["yield"].isNull())
                            iv->yieldTotalCorrection[ch] = ivObj["yield"][ch];
                        if (!ivObj["pwr"].isNull())
                            iv->channelMaxPower[ch] = ivObj["pwr"][ch];
                        if (!ivObj["chName"].isNull())
                            iv->channelName[ch] = ivObj["chName"][ch].as<std::string>();
                    }
                }
                getVal<bool>(ivObj, "en", &iv->enable);
            }

            if (nullptr != iv)
                iv->setIndex((fromFile) ? i : pos);
        }
    }
}
