#include "SettingStaticIp.h"

SettingStaticIp::SettingStaticIp() {}


const char* SettingStaticIp::getKey() {
    constexpr static const char* const key = "ip";
    return key;
}

SettingChanges::SettingChange SettingStaticIp::getChangeFlag() const {
    return SettingChange::Ip;
}

void SettingStaticIp::toJson(JsonObject obj, bool includePassword) {
    char buf[16];

    ip2Char(this->ip, buf);
    obj[F("ip")] = String(buf);

    ip2Char(this->mask, buf);
    obj[F("mask")] = String(buf);

    ip2Char(this->dns1, buf);
    obj[F("dns1")] = String(buf);

    ip2Char(this->dns2, buf);
    obj[F("dns2")] = String(buf);

    ip2Char(this->gateway, buf);
    obj[F("gtwy")] = String(buf);
}

void SettingStaticIp::fromJson(JsonObject obj, bool fromFile) {
    if(obj.containsKey(F("ip")))
        ip2Arr(this->ip, obj[F("ip")].as<const char*>());
    if(obj.containsKey(F("mask")))
        ip2Arr(this->mask, obj[F("mask")].as<const char*>());
    if(obj.containsKey(F("dns1")))
        ip2Arr(this->dns1, obj[F("dns1")].as<const char*>());
    if(obj.containsKey(F("dns2")))
        ip2Arr(this->dns2, obj[F("dns2")].as<const char*>());
    if(obj.containsKey(F("gtwy")))
        ip2Arr(this->gateway, obj[F("gtwy")].as<const char*>());
}
