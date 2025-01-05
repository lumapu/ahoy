//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "SettingZeroExportGroup.h"

SettingZeroExportGroup::SettingZeroExportGroup()
    : enabled {false}

    // Powermeter
    , pm_refresh {5}
    , pm_type {PowermeterType::None}
    , pm_target {PowermeterTarget::Sum}

    // Battery
    , battCfg {BatteryCfg::none}
    , battLimitOn {0}
    , battLimitOff {0}

    // Advanced
    , setPoint {0}
    , minimum {true}
    , powerTolerance {10}
    , powerMax {600}

    , Kp {50}
    , Ki {0}
    , Kd {0}

// not in json
    , sleep {false}
    , pm_peviousTsp {0}
    , battValue {0}
    , power {0}
    , lastRun {0}
    , lastRefresh {0}
    , wait {60000}

    , battSwitchInit {false}
    , battSwitch {false}

    // PID controller
    , eSum {0}
    , eOld {0}
    , y {0}
{
    memset(name, 0, MaxLengthName);
    memset(pm_src, 0, MaxLengthPmSrc);
    memset(pm_jsonPath, 0, MaxLengthPmJsonPath);
    memset(pm_user, 0, MaxLengthPmUser);
    memset(pm_pass, 0, MaxLengthPmPass);
    memset(pm_cred, 0, MaxLengthPmCred);
    memset(battTopic, 0, MaxLengthBattTopic);
}

const char* SettingZeroExportGroup::getKey() {
    constexpr static const char* const key = "?";
    return key;
}

void SettingZeroExportGroup::toJson(JsonObject obj, bool includePassword) {
    // General
    obj[F("enabled")] = this->enabled;
    obj[F("name")] = this->name;
    // Powermeter
    obj[F("pm_refresh")] = this->pm_refresh;
    obj[F("pm_type")] = (uint8_t)this->pm_type;
    obj[F("pm_src")] = this->pm_src;
    obj[F("pm_jsonPath")] = this->pm_jsonPath;
    obj[F("pm_user")] = this->pm_user;
    obj[F("pm_pass")] = this->pm_pass;
    obj[F("pm_cred")] = this->pm_cred;
    obj[F("pm_target")] = (uint8_t)this->pm_target;
    // Inverters
    JsonArray invArr = obj.createNestedArray(F("inverters"));
    for(uint8_t i = 0; i < GroupMaxInverters; i++) {
        inverters[i].toJson(invArr.createNestedObject(), includePassword);
    }
    // Battery
    obj[F("battCfg")] = (uint8_t)this->battCfg;
    obj[F("battTopic")] = this->battTopic;
    obj[F("battLimitOn")] = this->battLimitOn;
    obj[F("battLimitOff")] = this->battLimitOff;
    // Advanced
    obj[F("setPoint")] = this->setPoint;
    obj[F("minimum")] = this->minimum;
    obj[F("powerTolerance")] = this->powerTolerance;
    obj[F("powerMax")] = this->powerMax;
    // PID controller
    obj[F("Kp")] = this->Kp;
    obj[F("Ki")] = this->Ki;
    obj[F("Kd")] = this->Kd;
}

void SettingZeroExportGroup::fromJson(JsonObject obj) {
    // General
    getVal<bool>(obj, F("enabled"), &this->enabled);
    getChar(obj, F("name"), this->name, MaxLengthName);
    // Powermeter
    getVal<uint8_t>(obj, F("pm_refresh"), &this->pm_refresh);
    getVal<uint8_t>(obj, F("pm_type"), (uint8_t*)(&this->pm_type));
    getChar(obj, F("pm_src"), this->pm_src, MaxLengthPmSrc);
    getChar(obj, F("pm_jsonPath"), this->pm_jsonPath, MaxLengthPmJsonPath);
    getChar(obj, F("pm_user"), this->pm_user, MaxLengthPmUser);
    getChar(obj, F("pm_pass"), this->pm_pass, MaxLengthPmPass);
    getChar(obj, F("pm_cred"), this->pm_cred, MaxLengthPmCred);
    getVal<uint8_t>(obj, F("pm_target"), (uint8_t*)(&this->pm_target));
    // Inverters
    if (obj.containsKey(F("inverters"))) {
        for(uint8_t i = 0; i < GroupMaxInverters; i++) {
            inverters[i].fromJson(obj[F("inverters")][i]);
        }
    }
    // Battery
    getVal<uint8_t>(obj, F("battCfg"), (uint8_t*)(&this->battCfg));
    getChar(obj, F("battTopic"), this->battTopic, MaxLengthBattTopic);
    getVal<float>(obj, F("battLimitOn"), &this->battLimitOn);
    getVal<float>(obj, F("battLimitOff"), &this->battLimitOff);
    // Advanced
    getVal<int16_t>(obj, F("setPoint"), &this->setPoint);
    getVal<bool>(obj, F("minimum"), &this->minimum);
    getVal<uint8_t>(obj, F("powerTolerance"), &this->powerTolerance);
    getVal<uint16_t>(obj, F("powerMax"), &this->powerMax);
    // PID controller
    getVal<uint8_t>(obj, F("Kp"), &this->Kp);
    getVal<uint8_t>(obj, F("Ki"), &this->Ki);
    getVal<uint8_t>(obj, F("Kd"), &this->Kd);
}
