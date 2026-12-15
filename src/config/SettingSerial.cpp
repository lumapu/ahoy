//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "config/SettingSerial.h"

SettingSerial::SettingSerial()
    : debug {false}
    , privacyLog {true}
    , printWholeTrace {false}
    , module_mask {static_cast<uint16_t>(DebugPrint::Function::System) |
                   static_cast<uint16_t>(DebugPrint::Function::Inverter)} {}

const char* SettingSerial::getKey() {
    constexpr static const char* const key = "serial";
    return key;
}

SettingChanges::SettingChange SettingSerial::getChangeFlag() const { return SettingChange::Serial; }

void SettingSerial::toJson(JsonObject obj, bool includePassword) {
    obj["debug"]       = this->debug;
    obj["prv"]         = (bool)this->privacyLog;
    obj["trc"]         = (bool)this->printWholeTrace;
    obj["module_mask"] = this->module_mask;
}

void SettingSerial::fromJson(JsonObject obj, bool fromFile) {
    getVal<bool>(obj, "debug", &this->debug);
    getVal<bool>(obj, "prv", &this->privacyLog);
    getVal<bool>(obj, "trc", &this->printWholeTrace);
    getVal<uint16_t>(obj, "module_mask", &this->module_mask);
}
