//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_CASHFLOW)

#include "SettingCashflow.h"

#include "../../../plugins/cashflow/Cashflow.h"
#include "../../../plugins/cashflow/CashflowCfg.h"

SettingCashflow::SettingCashflow()
    : enabled {false}
//    , log_over_webserial {false}
//    , log_over_mqtt {false}
//    , debug {false}
//    , mqttSendData {false}
{}

const char* SettingCashflow::getKey() {
    constexpr static const char* const key = "cf";
    return key;
}

SettingChanges::SettingChange SettingCashflow::getChangeFlag() const {
    return SettingChange::Cashflow;
}

void SettingCashflow::toJson(JsonObject obj, bool includePassword) {
    obj[F("enabled")] = this->enabled;
//    obj[F("log_over_webserial")] = this->log_over_webserial;
//    obj[F("log_over_mqtt")] = this->log_over_mqtt;
//    obj[F("debug")] = this->debug;
//    obj[F("mqttSendData")] = this->mqttSendData;
    JsonArray cfgArr = obj.createNestedArray(F("cfgs"));
    if(nullptr != this->cf) {
        this->cf->forEachCfg([cfgArr](CashflowCfg& cfg) {
            JsonObject objCfg = cfgArr.createNestedObject();
            objCfg[F("id")] = cfg.id;
            // General
            objCfg[F("enabled")] = cfg.enabled;
            objCfg[F("name")] = cfg.name;
            // Properties
//            objCfg[F("type")] = (uint8_t)cfg->type;
//            objCfg[F("refresh")] = cfg->refresh;
//            objCfg[F("url")] = cfg->url;
//            objCfg[F("jsonPathPowerSum")] = cfg->jsonPathPowerSum;
//            objCfg[F("jsonPathPowerL1")] = cfg->jsonPathPowerL1;
//            objCfg[F("jsonPathPowerL2")] = cfg->jsonPathPowerL2;
//            objCfg[F("jsonPathPowerL3")] = cfg->jsonPathPowerL3;
//            objCfg[F("jsonPathConsum")] = cfg->jsonPathConsum;
//            objCfg[F("jsonPathDeliver")] = cfg->jsonPathDeliver;
//            objCfg[F("user")] = cfg->user;
//            objCfg[F("pass")] = cfg->pass; // do not include password
//            objCfg[F("cred")] = cfg->cred; // do not include cred
            return true; // continue forEachCfg
        });
    }
}

void SettingCashflow::fromJson(JsonObject obj) {
    getVal<bool>(obj, F("enabled"), &this->enabled);
//    getVal<bool>(obj, F("log_over_webserial"), &this->log_over_webserial);
//    getVal<bool>(obj, F("log_over_mqtt"), &this->log_over_mqtt);
//    getVal<bool>(obj, F("debug"), &this->debug);
//    getVal<bool>(obj, F("mqttSendData"), &this->mqttSendData);
//    if (obj.containsKey(F("cfgs"))) {
//        for (uint8_t i = 0; i < obj[F("cfgs")].size(); i++) {
//            JsonObject objCfg = obj[F("cfgs")][i];
//            uint8_t id = this->pm->getNextId();
//            if (objCfg.containsKey(F("id")))
//                getVal<uint8_t>(objCfg, F("id"), &id);

//            PowermeterCfg* oldCfg = this->pm->findCfgById(id);

//            bool removeCfg = false;
//            getVal<bool>(objCfg, F("del"), &removeCfg);

//            if (removeCfg) {
//                if (oldCfg != nullptr)
//                    this->pm->removeCfg(oldCfg);
//            } else {
//                bool modified = true; // needed if config is read from LittleFS
//                if (objCfg.containsKey(F("id")))
//                    getVal<bool>(objCfg, F("modified"), &modified);

//                if(modified) {
//                    // Create a new temporary configuration
//                    auto cfg = std::make_unique<PowermeterCfg>(id);

//                    // General
//                    getVal<bool>(objCfg, F("enabled"), &cfg->enabled);
//                    getString(objCfg, F("name"), cfg->name);
//                    // Properties
//                    getVal<uint8_t>(objCfg, F("type"), (uint8_t*)(&cfg->type));
//                    getVal<uint8_t>(objCfg, F("refresh"), (uint8_t*)(&cfg->refresh));
//                    getString(objCfg, F("url"), cfg->url);
//                    getString(objCfg, F("user"), cfg->user);
//                    getString(objCfg, F("pass"), cfg->pass);
//                    getString(objCfg, F("cred"), cfg->cred);
//                    getString(objCfg, F("jsonPathPowerSum"), cfg->jsonPathPowerSum);
//                    getString(objCfg, F("jsonPathPowerL1"), cfg->jsonPathPowerL1);
//                    getString(objCfg, F("jsonPathPowerL2"), cfg->jsonPathPowerL2);
//                    getString(objCfg, F("jsonPathPowerL3"), cfg->jsonPathPowerL3);
//                    getString(objCfg, F("jsonPathConsum"), cfg->jsonPathConsum);
//                    getString(objCfg, F("jsonPathDeliver"), cfg->jsonPathDeliver);

//                    if (cfg->type == PowermeterCfg::PowermeterType::Shelly) {
//                        if (!cfg->pass.empty()) {
//                            cfg->cred = calculateSHA256(cfg->user + ":" + cfg->cred + ":" + cfg->pass);  // Store the hash as cred
//                            cfg->pass.clear(); // Clear the password
//                        }
//                    }

//                    // Replace the old configuration with the new one
//                    if (oldCfg != nullptr)
//                        this->pm->replaceCfg(std::move(cfg));
//                    else
//                        this->pm->addCfg(std::move(cfg));
//                }
//            }
//        }
//    }
}

#endif /*#if defined(ENABLE_PLUGIN_CASHFLOW)*/