//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "SettingPowermeter.h"

SettingPowermeter::SettingPowermeter()
    : enabled {false}
    , log_over_webserial {false}
    , log_over_mqtt {false}
    , debug {false}

// not in json
    , sleep {false}
{}

const char* SettingPowermeter::getKey() {
    constexpr static const char* const key = "pm";
    return key;
}

void SettingPowermeter::toJson(JsonObject obj, bool includePassword) {
    obj[F("enabled")] = this->enabled;
    obj[F("log_over_webserial")] = this->log_over_webserial;
    obj[F("log_over_mqtt")] = this->log_over_mqtt;
    obj[F("debug")] = this->debug;
    JsonArray cfgArr = obj.createNestedArray(F("cfg"));
    for(uint8_t i = 0; i < MaxCfg; i++) {
        cfg[i].toJson(cfgArr.createNestedObject(), includePassword);
    }
}

void SettingPowermeter::fromJson(JsonObject obj) {
    getVal<bool>(obj, F("enabled"), &this->enabled);
    getVal<bool>(obj, F("log_over_webserial"), &this->log_over_webserial);
    getVal<bool>(obj, F("log_over_mqtt"), &this->log_over_mqtt);
    getVal<bool>(obj, F("debug"), &this->debug);
    if (obj.containsKey(F("cfg"))) {
        for(uint8_t i = 0; i < MaxCfg; i++) {
            cfg[i].fromJson(obj[F("cfg")][i]);
        }
    }
}
