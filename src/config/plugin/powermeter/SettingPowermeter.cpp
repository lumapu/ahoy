//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_POWERMETER)

#include "SettingPowermeter.h"

#include "../../../plugins/powermeter/Powermeter.hpp"
#include "../../../plugins/powermeter/PowermeterCfg.hpp"

SettingPowermeter::SettingPowermeter()
    : enabled {false}
    , log_over_webserial {false}
    , log_over_mqtt {false}
    , debug {false}
{}

const char* SettingPowermeter::getKey() {
    constexpr static const char* const key = "pm";
    return key;
}

void SettingPowermeter::toJson(JsonObject obj, bool includePassword) {
    obj[F("enabled")] = this->enabled;
    obj[F("log_over_webserial")] = this->log_over_webserial;
    obj[F("log_over_mqtt")] = this->log_over_mqtt;
    obj[F("debug")] = this->debug;
    JsonArray cfgArr = obj.createNestedArray(F("cfgs"));
    if(nullptr != this->pm) {
        this->pm->loopThroughCfgs([cfgArr](PowermeterCfg* cfg) {
            JsonObject objCfg = cfgArr.createNestedObject();
            // General
            objCfg[F("id")] = cfg->id;
            objCfg[F("enabled")] = cfg->enabled;
            objCfg[F("name")] = cfg->name;
            // Properties
            objCfg[F("type")] = (uint8_t)cfg->type;
            objCfg[F("refresh")] = cfg->refresh;
            objCfg[F("url")] = cfg->url;
            objCfg[F("user")] = cfg->user;
            objCfg[F("pass")] = cfg->pass;
            objCfg[F("cred")] = cfg->cred;
            objCfg[F("jsonPathPowerSum")] = cfg->jsonPathPowerSum;
            objCfg[F("jsonPathPowerL1")] = cfg->jsonPathPowerL1;
            objCfg[F("jsonPathPowerL2")] = cfg->jsonPathPowerL2;
            objCfg[F("jsonPathPowerL3")] = cfg->jsonPathPowerL3;
            objCfg[F("jsonPathConsum")] = cfg->jsonPathConsum;
            objCfg[F("jsonPathDeliver")] = cfg->jsonPathDeliver;
            return true; // continue loopThroughCfgs
        });
    }
}

void SettingPowermeter::fromJson(JsonObject obj) {
    getVal<bool>(obj, F("enabled"), &this->enabled);
    getVal<bool>(obj, F("log_over_webserial"), &this->log_over_webserial);
    getVal<bool>(obj, F("log_over_mqtt"), &this->log_over_mqtt);
    getVal<bool>(obj, F("debug"), &this->debug);
    if (obj.containsKey(F("cfgs"))) {
        for(uint8_t i = 0; i < obj[F("cfgs")].size(); i++) {
            JsonObject objCfg = obj[F("cfgs")][i];
            uint8_t id = this->pm->getNumberOfCfgs();
            if(objCfg.containsKey(F("id")))
                getVal<uint8_t>(objCfg, F("id"), &id);

            PowermeterCfg* cfg = this->pm->findCfgById(id);
            if(nullptr == cfg)
                cfg = this->pm->addCfg(id);
            else
                cfg->id = i;

            bool removeCfg = false;
            getVal<bool>(objCfg, F("del"), &removeCfg);

            if(removeCfg)
                this->pm->removeCfg(cfg);
            else {
                // General
                getVal<bool>(objCfg, F("enabled"), &cfg->enabled);
                getChar(objCfg, F("name"), cfg->name, PowermeterCfg::MaxLengthName);
                // Properties
                getVal<uint8_t>(objCfg, F("type"), (uint8_t*)(&cfg->type));
                getVal<uint8_t>(objCfg, F("refresh"), (uint8_t*)(&cfg->refresh));
                getChar(objCfg, F("url"), cfg->url, PowermeterCfg::MaxLengthUrl);
                getChar(objCfg, F("user"), cfg->user, PowermeterCfg::MaxLengthUser);
                getChar(objCfg, F("pass"), cfg->pass, PowermeterCfg::MaxLengthPass);
                getChar(objCfg, F("cred"), cfg->cred, PowermeterCfg::MaxLengthCred);
                getChar(objCfg, F("jsonPathPowerSum"), cfg->jsonPathPowerSum, PowermeterCfg::MaxLengthJsonPath);
                getChar(objCfg, F("jsonPathPowerL1"), cfg->jsonPathPowerL1, PowermeterCfg::MaxLengthJsonPath);
                getChar(objCfg, F("jsonPathPowerL2"), cfg->jsonPathPowerL2, PowermeterCfg::MaxLengthJsonPath);
                getChar(objCfg, F("jsonPathPowerL3"), cfg->jsonPathPowerL3, PowermeterCfg::MaxLengthJsonPath);
                getChar(objCfg, F("jsonPathConsum"), cfg->jsonPathConsum, PowermeterCfg::MaxLengthJsonPath);
                getChar(objCfg, F("jsonPathDeliver"), cfg->jsonPathDeliver, PowermeterCfg::MaxLengthJsonPath);
            }
        }
    }
}

#endif /*#if defined(PLUGIN_POWERMETER)*/