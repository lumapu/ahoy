//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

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
            o[F("enabled")] = grp->enabled;
            o[F("name")] = grp->name;
            // Powermeter
            o[F("pm_refresh")] = grp->pm_refresh;
            o[F("pm_type")] = (uint8_t)grp->pm_type;
            o[F("pm_src")] = grp->pm_src;
            o[F("pm_jsonPath")] = grp->pm_jsonPath;
            o[F("pm_user")] = grp->pm_user;
            o[F("pm_pass")] = grp->pm_pass;
            o[F("pm_cred")] = grp->pm_cred;
            o[F("pm_target")] = (uint8_t)grp->pm_target;

            // Inverters
            JsonArray ivArr = o.createNestedArray(F("inverters"));
            grp->loopThroughInverters([ivArr](ZeroExportGroupInverter* iv) {
                JsonObject o = ivArr.createNestedObject();
                o[F("id")] = iv->id;
                o[F("enabled")] = iv->enabled;
                o[F("powerMin")] = iv->powerMin;
                o[F("powerMax")] = iv->powerMax;
                o[F("turnOff")] = iv->turnOff;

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
            ZeroExportGroup* grp = ze->findGroupById(grpObj[F("id")]);
            if(nullptr == grp)
                grp = ze->addGroup(grpObj[F("id")]);

            // General
            getVal<bool>(obj, F("enabled"), &grp->enabled);
            getChar(obj, F("name"), grp->name, ZeroExportGroup::MaxLengthName);
            // Powermeter
            getVal<uint8_t>(obj, F("pm_refresh"), &grp->pm_refresh);
            getVal<uint8_t>(obj, F("pm_type"), (uint8_t*)(&grp->pm_type));
            getChar(obj, F("pm_src"), grp->pm_src, ZeroExportGroup::MaxLengthPmSrc);
            getChar(obj, F("pm_jsonPath"), grp->pm_jsonPath, ZeroExportGroup::MaxLengthPmJsonPath);
            getChar(obj, F("pm_user"), grp->pm_user, ZeroExportGroup::MaxLengthPmUser);
            getChar(obj, F("pm_pass"), grp->pm_pass, ZeroExportGroup::MaxLengthPmPass);
            getChar(obj, F("pm_cred"), grp->pm_cred, ZeroExportGroup::MaxLengthPmCred);
            getVal<uint8_t>(obj, F("pm_target"), (uint8_t*)(&grp->pm_target));
            // Inverters
            if (obj.containsKey(F("inverters"))) {
                for(uint8_t i = 0; i < obj[F("inverters")].size(); i++) {
                    JsonObject ivObj = obj[F("inverters")][i];
                    ZeroExportGroupInverter* iv = grp->findInverterById(ivObj[F("id")]);
                    if(nullptr == iv)
                        iv = grp->addInverter(ivObj[F("id")]);

                    getVal<uint8_t>(ivObj, F("id"), &iv->id);
                    getVal<bool>(ivObj, F("enabled"), &iv->enabled);
                    getVal<uint16_t>(ivObj, F("powerMin"), &iv->powerMin);
                    getVal<uint16_t>(ivObj, F("powerMax"), &iv->powerMax);
                    getVal<bool>(ivObj, F("turnOff"), &iv->turnOff);
                }
            }
            // Battery
            getVal<uint8_t>(obj, F("battCfg"), (uint8_t*)(&grp->battCfg));
            getChar(obj, F("battTopic"), grp->battTopic, ZeroExportGroup::MaxLengthBattTopic);
            getVal<float>(obj, F("battLimitOn"), &grp->battLimitOn);
            getVal<float>(obj, F("battLimitOff"), &grp->battLimitOff);
            // Advanced
            getVal<int16_t>(obj, F("setPoint"), &grp->setPoint);
            getVal<bool>(obj, F("minimum"), &grp->minimum);
            getVal<uint8_t>(obj, F("powerTolerance"), &grp->powerTolerance);
            getVal<uint16_t>(obj, F("powerMax"), &grp->powerMax);
            // PID controller
            getVal<uint8_t>(obj, F("Kp"), &grp->Kp);
            getVal<uint8_t>(obj, F("Ki"), &grp->Ki);
            getVal<uint8_t>(obj, F("Kd"), &grp->Kd);
        }
    }
}
