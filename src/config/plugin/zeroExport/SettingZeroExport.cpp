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
//            o[F("pm_refresh")] = grp->pm_refresh;
//            o[F("pm_type")] = (uint8_t)grp->pm_type;
//            o[F("pm_src")] = grp->pm_src;
//            o[F("pm_jsonPath")] = grp->pm_jsonPath;
//            o[F("pm_user")] = grp->pm_user;
//            o[F("pm_pass")] = grp->pm_pass;
//            o[F("pm_cred")] = grp->pm_cred;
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

                return true; // continue loopThroughInverters
            });

            // Battery
            o[F("battCfg")] = (uint8_t)grp->battCfg;
            o[F("battTopic")] = grp->battTopic;
            o[F("battLimitOn")] = grp->battLimitOn;
            o[F("battLimitOff")] = grp->battLimitOff;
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
//                getVal<uint8_t>(grpObj, F("pm_refresh"), &grp->pm_refresh);
//                getVal<uint8_t>(grpObj, F("pm_type"), (uint8_t*)(&grp->pm_type));
//                getChar(grpObj, F("pm_src"), grp->pm_src, ZeroExportGroup::MaxLengthPmSrc);
//                getChar(grpObj, F("pm_jsonPath"), grp->pm_jsonPath, ZeroExportGroup::MaxLengthPmJsonPath);
//                getChar(grpObj, F("pm_user"), grp->pm_user, ZeroExportGroup::MaxLengthPmUser);
//                getChar(grpObj, F("pm_pass"), grp->pm_pass, ZeroExportGroup::MaxLengthPmPass);
//                getChar(grpObj, F("pm_cred"), grp->pm_cred, ZeroExportGroup::MaxLengthPmCred);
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
                        }
                    }
                }
                // Battery
                getVal<uint8_t>(grpObj, F("battCfg"), (uint8_t*)(&grp->battCfg));
                getChar(grpObj, F("battTopic"), grp->battTopic, ZeroExportGroup::MaxLengthBattTopic);
                getVal<float>(grpObj, F("battLimitOn"), &grp->battLimitOn);
                getVal<float>(grpObj, F("battLimitOff"), &grp->battLimitOff);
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
