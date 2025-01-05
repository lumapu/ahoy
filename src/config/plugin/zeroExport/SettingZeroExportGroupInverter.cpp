//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "SettingZeroExportGroupInverter.h"

SettingZeroExportGroupInverter::SettingZeroExportGroupInverter()
    : enabled {false}
    , id {-1}
    , powerMin {10}
    , powerMax {600}
    , turnOff {false}

// not in json
    , action {Action::doNone}
    , actionTimer {0}
    , actionTimestamp {0}
    , power {0}
    , MaxPower {0}
    , limit {0}
    , limitNew {0}
    , waitAck {0}

    , dcVoltage {0}
{}

const char* SettingZeroExportGroupInverter::getKey() {
    constexpr static const char* const key = "?";
    return key;
}

void SettingZeroExportGroupInverter::toJson(JsonObject obj, bool includePassword) {
    obj[F("enabled")] = this->enabled;
    obj[F("id")] = this->id;
    obj[F("powerMin")] = this->powerMin;
    obj[F("powerMax")] = this->powerMax;
    obj[F("turnOff")] = this->turnOff;
}

void SettingZeroExportGroupInverter::fromJson(JsonObject obj) {
    getVal<bool>(obj, F("enabled"), &this->enabled);
    getVal<int8_t>(obj, F("id"), &this->id);
    getVal<uint16_t>(obj, F("powerMin"), &this->powerMin);
    getVal<uint16_t>(obj, F("powerMax"), &this->powerMax);
    getVal<bool>(obj, F("turnOff"), &this->turnOff);
}
