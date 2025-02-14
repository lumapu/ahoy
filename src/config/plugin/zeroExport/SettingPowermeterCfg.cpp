//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_POWERMETER)

#include "SettingPowermeterCfg.h"

SettingPowermeterCfg::SettingPowermeterCfg()
    : enabled {false}
{
    memset(this->name, 0, powermeterCfg::MaxLengthName);
}

const char* SettingPowermeterCfg::getKey() {
    constexpr static const char* const key = "cfgs";
    return key;
}

void SettingPowermeterCfg::toJson(JsonObject obj, bool includePassword) {
    obj[F("enabled")] = this->enabled;
    obj[F("name")] = this->name;
    obj[F("type")] = this->type;
    obj[F("url")] = this->url;
    obj[F("user")] = this->user;
    obj[F("pass")] = this->pass;
    obj[F("cred")] = this->cred;
    obj[F("jsonpath")] = this->jsonpath;
}

void SettingPowermeterCfg::fromJson(JsonObject obj) {
    getVal<bool>(obj, F("enabled"), &this->enabled);
    getChar(obj, F("name"), this->name, powermeterCfg::MaxLengthName);
    getVal<uint8_t>(obj, F("type"), &this->type);
    getChar(obj, F("url"), this->url, powermeterCfg::MaxLengthUrl);
    getChar(obj, F("user"), this->user, powermeterCfg::MaxLengthUser);
    getChar(obj, F("pass"), this->pass, powermeterCfg::MaxLengthPass);
    getChar(obj, F("cred"), this->cred, powermeterCfg::MaxLengthCred);
    getChar(obj, F("jsonpath"), this->jsonpath, powermeterCfg::MaxLengthJsonpath);
}

#endif /* #if defined(PLUGIN_POWERMETER) */