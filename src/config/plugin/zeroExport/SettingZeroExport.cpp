//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "SettingZeroExport.h"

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
    for(uint8_t i = 0; i < MaxGroupCnt; i++) {
        groups[i].toJson(grpArr.createNestedObject(), includePassword);
    }
}

void SettingZeroExport::fromJson(JsonObject obj) {
    getVal<bool>(obj, F("enabled"), &this->enabled);
    getVal<bool>(obj, F("log_over_webserial"), &this->log_over_webserial);
    getVal<bool>(obj, F("log_over_mqtt"), &this->log_over_mqtt);
    getVal<bool>(obj, F("debug"), &this->debug);
    if (obj.containsKey(F("groups"))) {
        for(uint8_t i = 0; i < MaxGroupCnt; i++) {
            groups[i].fromJson(obj[F("groups")][i]);
        }
    }
}
