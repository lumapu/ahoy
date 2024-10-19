//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "SettingNtp.h"

SettingNtp::SettingNtp()
    : port{123}
    , interval{720} // default -> 12 hours
{
    //memset(this->addr, 0, MaxAddressLength);
    snprintf(this->addr, MaxAddressLength, "pool.ntp.org");
}

const char* SettingNtp::getKey() {
    constexpr static const char* const key = "ntp";
    return key;
}

void SettingNtp::toJson(JsonObject obj, bool includePassword) {
    obj[F("addr")] = this->addr;
    obj[F("port")] = this->port;
    obj[F("intvl")] = this->interval;
}

void SettingNtp::fromJson(JsonObject obj) {
    getChar(obj, F("addr"), this->addr, MaxAddressLength);
    getVal<uint16_t>(obj, F("port"), &this->port);
    getVal<uint16_t>(obj, F("intvl"), &this->interval);

    if(this->interval < 5) // minimum 5 minutes
        this->interval = 5;
}
