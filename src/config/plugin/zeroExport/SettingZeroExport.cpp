//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_ZEROEXPORT)

#include "SettingZeroExport.h"
#include "../../../plugins/zeroExport/ZeroExport.hpp"
#include "../../../plugins/zeroExport/ZeroExportGroup.hpp"

SettingZeroExport::SettingZeroExport()
    : enabled {false}
    , sleep {}
    , log_over_webserial {}
    , log_over_mqtt {}
    , debug {}
{}

const char* SettingZeroExport::getKey() {
    constexpr static const char* const key = "ze";
    return key;
}

void SettingZeroExport::toJson(JsonObject obj, bool includePassword) {
    obj[F("enabled")] = this->enabled;
    obj[F("log_over_webserial")] = this->log_over_webserial;
    obj[F("log_over_mqtt")] = this->log_over_mqtt;
    obj[F("debug")] = this->debug;
    JsonArray grpArr = obj.createNestedArray(F("groups"));
    if(nullptr != this->ze) {
        ze->loopThroughGroups([grpArr](ZeroExportGroup* grp) {
            JsonObject o = grpArr.createNestedObject();

            // General
            o[F("id")] = grp->id;
            o[F("enabled")] = grp->enabled;
            o[F("name")] = grp->name;

            // Powermeter
            o[F("pmId")] = grp->pmId;
o[F("pmTarget")] = (uint8_t)grp->pmTarget;

            // Inverters
            JsonArray ivArr = o.createNestedArray(F("inverters"));
            grp->loopThroughInverters([ivArr](ZeroExportGroupInverter* iv) {
                JsonObject oi = ivArr.createNestedObject();
                oi[F("id")] = iv->id;
                oi[F("enabled")] = iv->enabled;
                oi[F("powerMin")] = iv->powerMin;
                oi[F("powerMax")] = iv->powerMax;
                oi[F("turnOff")] = iv->turnOff;
                oi[F("invPmTarget")] = (uint8_t)iv->invPmTarget;
                oi[F("invPmNewValues")] = iv->invPmNewValues;
                oi[F("invPmGetPower")] = (uint8_t)iv->invPmGetPower;
                return true; // continue loopThroughInverters
            });

            // Battery
            o[F("battEnabled")] = grp->battEnabled;
            o[F("battId")] = (uint8_t)grp->battId;
//            o[F("battCfg")] = (uint8_t)grp->battCfg;
//            o[F("battTopic")] = grp->battTopic;
//            o[F("battLimitOn")] = grp->battLimitOn;
//            o[F("battLimitOff")] = grp->battLimitOff;

            // Advanced
            o[F("setPoint")] = grp->setPoint;
            o[F("minimum")] = grp->minimum;
            o[F("powerTolerance")] = grp->powerTolerance;
            o[F("powerMax")] = grp->powerMax;

            // PID controller
            o[F("Kp")] = grp->Kp;
            o[F("Ki")] = grp->Ki;
            o[F("Kd")] = grp->Kd;

            return true; // continue loopThroughGroups
        });
    }
}

void SettingZeroExport::fromJson(JsonObject obj) {
    getVal<bool>(obj, F("enabled"), &this->enabled);
    getVal<bool>(obj, F("log_over_webserial"), &this->log_over_webserial);
    getVal<bool>(obj, F("log_over_mqtt"), &this->log_over_mqtt);
    getVal<bool>(obj, F("debug"), &this->debug);
    if (obj.containsKey(F("groups"))) {
        for(uint8_t i = 0; i < obj[F("groups")].size(); i++) {
            JsonObject grpObj = obj[F("groups")][i];
            uint8_t id = this->ze->getNumberOfGroups();
            if(grpObj.containsKey(F("id")))
                getVal<uint8_t>(grpObj, F("id"), &id);

            ZeroExportGroup* grp = this->ze->findGroupById(id);
            if(nullptr == grp)
                grp = this->ze->addGroup(id);
            else
                grp->id = i;

            bool removeGroup = false;
            getVal<bool>(grpObj, F("del"), &removeGroup);

            if(removeGroup)
                this->ze->removeGroup(grp);
            else {

                // General
                getVal<bool>(grpObj, F("enabled"), &grp->enabled);
                getChar(grpObj, F("name"), grp->name, ZeroExportGroup::MaxLengthName);

                // Powermeter
                getVal<uint8_t>(grpObj, F("pmId"), &grp->pmId);
getVal<uint8_t>(grpObj, F("pmTarget"), (uint8_t*)(&grp->pmTarget));

                // Inverters
                grp->clearInverters(); // hard but effective ;-)
                if (grpObj.containsKey(F("inverters"))) {
                    for(uint8_t j = 0; j < grpObj[F("inverters")].size(); j++) {
                        JsonObject ivObj = grpObj[F("inverters")][j];
                        uint8_t idIv = grp->getNumberOfInverters();
                        if(ivObj.containsKey(F("id")))
                            getVal<uint8_t>(ivObj, F("id"), &idIv);
                        ZeroExportGroupInverter* iv = grp->addInverter(idIv);

                        bool removeInverter = false;
                        getVal<bool>(grpObj, F("del"), &removeInverter);

                        if(removeInverter)
                            grp->removeInverter(iv);
                        else {
                            getVal<uint8_t>(ivObj, F("id"), &iv->id);
                            getVal<bool>(ivObj, F("enabled"), &iv->enabled);
                            getVal<uint16_t>(ivObj, F("powerMin"), &iv->powerMin);
                            getVal<uint16_t>(ivObj, F("powerMax"), &iv->powerMax);
                            getVal<bool>(ivObj, F("turnOff"), &iv->turnOff);
                            getVal<uint8_t>(ivObj, F("invPmTarget"), (uint8_t*)(&iv->invPmTarget));
                            getVal<uint8_t>(ivObj, F("invPmNewValues"), &iv->invPmNewValues);
                            getVal<uint8_t>(ivObj, F("invPmGetPower"), (uint8_t*)(&iv->invPmGetPower));
                        }
                    }
                }

                // Battery
                getVal<bool>(grpObj, F("battEnabled"), &grp->battEnabled);
                getVal<uint8_t>(grpObj, F("battId"), &grp->battId);
//                getVal<uint8_t>(grpObj, F("battCfg"), (uint8_t*)(&grp->battCfg));
//                getChar(grpObj, F("battTopic"), grp->battTopic, ZeroExportGroup::MaxLengthBattTopic);
//                getVal<float>(grpObj, F("battLimitOn"), &grp->battLimitOn);
//                getVal<float>(grpObj, F("battLimitOff"), &grp->battLimitOff);

                // Advanced
                getVal<int16_t>(grpObj, F("setPoint"), &grp->setPoint);
                getVal<bool>(grpObj, F("minimum"), &grp->minimum);
                getVal<uint8_t>(grpObj, F("powerTolerance"), &grp->powerTolerance);
                getVal<uint16_t>(grpObj, F("powerMax"), &grp->powerMax);

                // PID controller
                getVal<uint8_t>(grpObj, F("Kp"), &grp->Kp);
                getVal<uint8_t>(grpObj, F("Ki"), &grp->Ki);
                getVal<uint8_t>(grpObj, F("Kd"), &grp->Kd);
            }
        }
    }
}

#endif
