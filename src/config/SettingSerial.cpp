//-----------------------------------------------------------------------------
// 2025 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "SettingSerial.h"

SettingSerial::SettingSerial()
    : showIv {false}
    , debug {false}
    , privacyLog {true}
    , printWholeTrace {false}
    , log2mqtt {false}
    , functionFilter {DebugPrint::Function::None}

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

    obj[F("show")]  = this->showIv;
    obj[F("debug")] = this->debug;
    obj[F("prv")] = (bool) this->privacyLog;
    obj[F("trc")] = (bool) this->printWholeTrace;
    obj[F("mqtt")] = (bool) this->log2mqtt;
    obj[F("filter")] = static_cast<uint16_t>(this->functionFilter);

    obj[F("syslog")] = this->syslogEnabled;

    ip2Char(this->syslogIp, buf);
    obj[F("syslog_ip")] = String(buf);
    obj[F("syslog_port")] = this->syslogPort;
}

void SettingSerial::fromJson(JsonObject obj) {
    getVal<bool>(obj, F("show"), &this->showIv);
    getVal<bool>(obj, F("debug"), &this->debug);
    getVal<bool>(obj, F("prv"), &this->privacyLog);
    getVal<bool>(obj, F("trc"), &this->printWholeTrace);
    getVal<bool>(obj, F("mqtt"), &this->log2mqtt);
    getVal<uint16_t>(obj, F("filter"), reinterpret_cast<uint16_t*>(&this->functionFilter));

    Log.setFunctionFilter(this->functionFilter);

    getVal<bool>(obj, F("syslog"), &this->syslogEnabled);
    if(obj.containsKey(F("syslog_ip")))
        ip2Arr(this->syslogIp, obj[F("syslog_ip")].as<const char*>());
    getVal<uint16_t>(obj, F("syslog_port"), &this->syslogPort);
}
