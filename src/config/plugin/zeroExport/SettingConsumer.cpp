//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_CONSUMER)

#include "SettingConsumer.h"

SettingConsumer::SettingConsumer()
    : enabled {false}
    , log_over_webserial {false}
    , log_over_mqtt {false}
    , debug {false}

// not in json
//    , sleep {false}
{}

const char* SettingConsumer::getKey() {
    constexpr static const char* const key = "con";
    return key;
}

void SettingConsumer::toJson(JsonObject obj, bool includePassword) {
    obj[F("enabled")] = this->enabled;
    obj[F("log_over_webserial")] = this->log_over_webserial;
    obj[F("log_over_mqtt")] = this->log_over_mqtt;
    obj[F("debug")] = this->debug;
    JsonArray cfgArr = obj.createNestedArray(F("cfgs"));
//    for(uint8_t i = 0; i < MaxCfg; i++) {
//        cfg[i].toJson(cfgArr.createNestedObject(), includePassword);
//    }
}

void SettingConsumer::fromJson(JsonObject obj) {
    getVal<bool>(obj, F("enabled"), &this->enabled);
    getVal<bool>(obj, F("log_over_webserial"), &this->log_over_webserial);
    getVal<bool>(obj, F("log_over_mqtt"), &this->log_over_mqtt);
    getVal<bool>(obj, F("debug"), &this->debug);
//    if (obj.containsKey(F("cfg"))) {
//        for(uint8_t i = 0; i < MaxCfg; i++) {
//            cfg[i].fromJson(obj[F("cfg")][i]);
//        }
//    }
}

#endif /*#if defined(PLUGIN_CONSUMER)*/