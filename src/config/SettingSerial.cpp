//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "SettingSerial.h"

SettingSerial::SettingSerial()
    : showIv {false}
    , debug {false}
    , privacyLog {true}
    , printWholeTrace {false}
    , log2mqtt {false}
{}

const char* SettingSerial::getKey() {
    constexpr static const char* const key = "serial";
    return key;
}

void SettingSerial::toJson(JsonObject obj, bool includePassword) {
    obj[F("show")]  = this->showIv;
    obj[F("debug")] = this->debug;
    obj[F("prv")] = (bool) this->privacyLog;
    obj[F("trc")] = (bool) this->printWholeTrace;
    obj[F("mqtt")] = (bool) this->log2mqtt;
}

void SettingSerial::fromJson(JsonObject obj) {
    getVal<bool>(obj, F("show"), &this->showIv);
    getVal<bool>(obj, F("debug"), &this->debug);
    getVal<bool>(obj, F("prv"), &this->privacyLog);
    getVal<bool>(obj, F("trc"), &this->printWholeTrace);
    getVal<bool>(obj, F("mqtt"), &this->log2mqtt);
}
