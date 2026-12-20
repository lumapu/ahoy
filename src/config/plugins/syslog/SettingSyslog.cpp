//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_SYSLOG)

    #include "config/plugins/syslog/SettingSyslog.h"

SettingSyslog::SettingSyslog()
    : enabled {false}
    , ip {0, 0, 0, 0}
    , port {514}
    , hostname {} {}

const char* SettingSyslog::getKey() {
    constexpr static const char* const key = "syslog";
    return key;
}

SettingChanges::SettingChange SettingSyslog::getChangeFlag() const { return SettingChange::Syslog; }

void SettingSyslog::toJson(JsonObject obj, bool includePassword) {
    char buf[16];

    obj["en"] = this->enabled;
    ip2Char(this->ip, buf);
    obj["ip"]       = String(buf);
    obj["port"]     = this->port;
    obj["hostname"] = this->hostname;
}

void SettingSyslog::fromJson(JsonObject obj, bool fromFile) {
    getVal<bool>(obj, "en", &this->enabled);
    if (!obj["ip"].isNull())
        ip2Arr(this->ip, obj["ip"].as<const char*>());
    getVal<uint16_t>(obj, "port", &this->port);
    getString(obj, "hostname", this->hostname);
}

void SettingSyslog::fromLegacySerialJson(JsonObject obj) {
    getVal<bool>(obj, "syslog", &this->enabled);
    if (!obj["syslog_ip"].isNull())
        ip2Arr(this->ip, obj["syslog_ip"].as<const char*>());
    getVal<uint16_t>(obj, "syslog_port", &this->port);
    getString(obj, "syslog_hostname", this->hostname);
}

#endif /*ENABLE_PLUGIN_SYSLOG*/
