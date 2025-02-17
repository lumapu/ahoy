//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_CONSUMER)

#include "SettingConsumer.h"

#include "../../../plugins/consumer/consumer.hpp"
#include "../../../plugins/consumer/consumerCfg.hpp"

SettingConsumer::SettingConsumer()
    : enabled {false}
    , log_over_webserial {false}
    , log_over_mqtt {false}
    , debug {false}
{}

const char* SettingConsumer::getKey() {
    constexpr static const char* const key = "con";
    return key;
}

void SettingConsumer::toJson(JsonObject obj, bool includePassword) {
    obj[F("enabled")] = this->enabled;
    obj[F("log_over_webserial")] = this->log_over_webserial;
    obj[F("log_over_mqtt")] = this->log_over_mqtt;
    obj[F("debug")] = this->debug;
    JsonArray cfgArr = obj.createNestedArray(F("cfgs"));
    if(nullptr != this->con) {
        con->loopThroughCfgs([cfgArr](consumerCfg* cfg) {
            JsonObject objCfg = cfgArr.createNestedObject();
            // General
            objCfg[F("id")] = cfg->id;
            objCfg[F("enabled")] = cfg->enabled;
            objCfg[F("name")] = cfg->name;
            // Properties
//            objCfg[F("type")] = (uint8_t)cfg->type;
//            objCfg[F("url")] = cfg->url;
//            objCfg[F("user")] = cfg->user;
//            objCfg[F("pass")] = cfg->pass;
//            objCfg[F("cred")] = cfg->cred;
//            objCfg[F("jsonpath")] = cfg->jsonpath;
            return true; // continue loopThroughCfgs
        });
    }
}

void SettingConsumer::fromJson(JsonObject obj) {
    getVal<bool>(obj, F("enabled"), &this->enabled);
    getVal<bool>(obj, F("log_over_webserial"), &this->log_over_webserial);
    getVal<bool>(obj, F("log_over_mqtt"), &this->log_over_mqtt);
    getVal<bool>(obj, F("debug"), &this->debug);
    if (obj.containsKey(F("cfgs"))) {
        for(uint8_t i = 0; i < obj[F("cfgs")].size(); i++) {
            JsonObject objCfg = obj[F("cfgs")][i];
            uint8_t id = this->con->getNumberOfCfgs();
            if(objCfg.containsKey(F("id")))
                getVal<uint8_t>(objCfg, F("id"), &id);

                consumerCfg* cfg = this->con->findCfgById(id);
            if(nullptr == cfg)
                cfg = this->con->addCfg(id);
            else
                cfg->id = i;

            bool removeCfg = false;
            getVal<bool>(objCfg, F("del"), &removeCfg);

            if(removeCfg)
                this->con->removeCfg(cfg);
            else {
                // General
                getVal<bool>(objCfg, F("enabled"), &cfg->enabled);
                getChar(objCfg, F("name"), cfg->name, consumerCfg::MaxLengthName);
                // Properties
//                getVal<uint8_t>(objCfg, F("type"), (uint8_t*)(&cfg->type));
//                getChar(objCfg, F("url"), cfg->url, powermeterCfg::MaxLengthUrl);
//                getChar(objCfg, F("user"), cfg->user, powermeterCfg::MaxLengthUser);
//                getChar(objCfg, F("pass"), cfg->pass, powermeterCfg::MaxLengthPass);
//                getChar(objCfg, F("cred"), cfg->cred, powermeterCfg::MaxLengthCred);
//                getChar(objCfg, F("jsonpath"), cfg->jsonpath, powermeterCfg::MaxLengthJsonpath);
            }
        }
    }
}

#endif /*#if defined(PLUGIN_CONSUMER)*/