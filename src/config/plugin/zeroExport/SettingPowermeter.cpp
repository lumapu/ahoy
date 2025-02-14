//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_POWERMETER)

#include "SettingPowermeter.h"

SettingPowermeter::SettingPowermeter()
    : enabled {false}
    , log_over_webserial {false}
    , log_over_mqtt {false}
    , debug {false}
{}

const char* SettingPowermeter::getKey() {
    constexpr static const char* const key = "pm";
    return key;
}

// save
void SettingPowermeter::toJson(JsonObject obj, bool includePassword) {
    obj[F("enabled")] = this->enabled;
    obj[F("log_over_webserial")] = this->log_over_webserial;
    obj[F("log_over_mqtt")] = this->log_over_mqtt;
    obj[F("debug")] = this->debug;
    JsonArray cfgArr = obj.createNestedArray(F("cfgs"));
    if(nullptr != this->pm) {





//    for(uint8_t i = 0; i < MaxCfg; i++) {
//        cfg[i].toJson(cfgArr.createNestedObject(), includePassword);
//    }
    }
}

// load
void SettingPowermeter::fromJson(JsonObject obj) {
    getVal<bool>(obj, F("enabled"), &this->enabled);
    getVal<bool>(obj, F("log_over_webserial"), &this->log_over_webserial);
    getVal<bool>(obj, F("log_over_mqtt"), &this->log_over_mqtt);
    getVal<bool>(obj, F("debug"), &this->debug);
//    if (obj.containsKey(F("cfgs"))) {
//        for(uint8_t i = 0; i < MaxCfg; i++) {
//            cfg[i].fromJson(obj[F("cfg")][i]);
//        }

//        for(uint8_t i = 0; i < obj[F("cfgs")].size(); i++) {
//            JsonObject cfgObj = obj[F("cfgs")][i];
//            uint8_t id = this->pm->getNumberOfGroups();
//        }



//    }
}

#endif /* #if defined(PLUGIN_POWERMETER) */