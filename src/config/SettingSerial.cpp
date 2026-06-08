//-----------------------------------------------------------------------------
// 2025 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "SettingSerial.h"

SettingSerial::SettingSerial()
    : debug {false}
    , privacyLog {true}
    , printWholeTrace {false}
    , module_mask {static_cast<uint16_t>(DebugPrint::Function::System) | static_cast<uint16_t>(DebugPrint::Function::Inverter)}

    , syslogEnabled {false}
    , syslogIp {0,0,0,0}
    , syslogPort {514}
{}

const char* SettingSerial::getKey() {
    constexpr static const char* const key = "serial";
    return key;
}

SettingChanges::SettingChange SettingSerial::getChangeFlag() const {
    return SettingChange::Serial;
}

void SettingSerial::toJson(JsonObject obj, bool includePassword) {
    char buf[16];

    obj["debug"] = this->debug;
    obj["prv"] = (bool) this->privacyLog;
    obj["trc"] = (bool) this->printWholeTrace;
    obj["module_mask"] = this->module_mask;

    obj["syslog"] = this->syslogEnabled;

    ip2Char(this->syslogIp, buf);
    obj["syslog_ip"] = String(buf);
    obj["syslog_port"] = this->syslogPort;
}

void SettingSerial::fromJson(JsonObject obj, bool fromFile) {
    getVal<bool>(obj, "debug", &this->debug);
    getVal<bool>(obj, "prv", &this->privacyLog);
    getVal<bool>(obj, "trc", &this->printWholeTrace);
    getVal<uint16_t>(obj, "module_mask", &this->module_mask);

    getVal<bool>(obj, "syslog", &this->syslogEnabled);
    if(obj.containsKey("syslog_ip"))
        ip2Arr(this->syslogIp, obj["syslog_ip"].as<const char*>());
    getVal<uint16_t>(obj, "syslog_port", &this->syslogPort);
}
