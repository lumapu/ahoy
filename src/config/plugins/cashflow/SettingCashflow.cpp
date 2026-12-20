//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_CASHFLOW)

    #include "config/plugins/cashflow/SettingCashflow.h"

    #include "plugins/cashflow/Cashflow.h"
    #include "plugins/cashflow/CashflowCfg.h"

SettingCashflow::SettingCashflow()
    : enabled {false} //    , log_over_webserial {false}
                      //    , log_over_mqtt {false}
                      //    , debug {false}
                      //    , mqttSendData {false}
{}

const char* SettingCashflow::getKey() {
    constexpr static const char* const key = "cf";
    return key;
}

SettingChanges::SettingChange SettingCashflow::getChangeFlag() const { return SettingChange::Cashflow; }

void SettingCashflow::toJson(JsonObject obj, bool includePassword) {
    obj["enabled"] = this->enabled;
    //    obj["log_over_webserial"] = this->log_over_webserial;
    //    obj["log_over_mqtt"] = this->log_over_mqtt;
    //    obj["debug"] = this->debug;
    //    obj["mqttSendData"] = this->mqttSendData;
    JsonArray cfgArr = obj["cfgs"].to<JsonArray>();
    if (nullptr != this->cf) {
        cf->sortBy(&CashflowCfg::pos);
        uint8_t pos = 0;
        this->cf->forEachCfg([cfgArr, &pos](CashflowCfg& cfg) {
            JsonObject objCfg = cfgArr.add<JsonObject>();
            // General
            objCfg["id"]      = cfg.id;
            objCfg["pos"]     = pos++;
            objCfg["enabled"] = cfg.enabled;
            objCfg["name"]    = cfg.name;
            // Properties
            //            objCfg["type"] = (uint8_t)cfg->type;
            //            objCfg["refresh"] = cfg->refresh;
            //            objCfg["url"] = cfg->url;
            //            objCfg["jsonPathPowerSum"] = cfg->jsonPathPowerSum;
            //            objCfg["jsonPathPowerL1"] = cfg->jsonPathPowerL1;
            //            objCfg["jsonPathPowerL2"] = cfg->jsonPathPowerL2;
            //            objCfg["jsonPathPowerL3"] = cfg->jsonPathPowerL3;
            //            objCfg["jsonPathConsum"] = cfg->jsonPathConsum;
            //            objCfg["jsonPathDeliver"] = cfg->jsonPathDeliver;
            //            objCfg["user"] = cfg->user;
            //            objCfg["pass"] = cfg->pass; // do not include password
            //            objCfg["cred"] = cfg->cred; // do not include cred
            return true; // continue forEachCfg
        });
    }
}

void SettingCashflow::fromJson(JsonObject obj, bool fromFile) {
    getVal<bool>(obj, "enabled", &this->enabled);
    //    getVal<bool>(obj, "log_over_webserial", &this->log_over_webserial);
    //    getVal<bool>(obj, "log_over_mqtt", &this->log_over_mqtt);
    //    getVal<bool>(obj, "debug", &this->debug);
    //    getVal<bool>(obj, "mqttSendData", &this->mqttSendData);
    //    if (!obj["cfgs"].isNull())) {
    //        int8_t pos = -2;
    //        for (uint8_t i = 0; i < obj["cfgs")].size(); i++) {
    //            JsonObject objCfg = obj["cfgs")][i];
    //            uint8_t id = 255;
    //            getVal<uint8_t>(objCfg, "id", &id);
    //            getVal<int8_t>(objCfg, "pos", &pos);

    //            PowermeterCfg* oldCfg = this->pm->findCfgById(id);

    //            if (-1 == pos) {
    //                if (oldCfg != nullptr)
    //                    this->pm->removeCfg(oldCfg);
    //            } else {
    //                bool modified = true; // needed if config is read from LittleFS
    //                getVal<bool>(objCfg, "modified", &modified);

    //                if(modified) {
    //                    if(255 == id)
    //                          id = this->pm->getNextId();
    //                    // Create a new temporary configuration
    //                    auto cfg = std::make_unique<PowermeterCfg>(id);
    //                    cfg->pos = pos;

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
    //                            cfg->cred = calculateSHA256(cfg->user + ":" + cfg->cred + ":" + cfg->pass);  // Store
    //                            the hash as cred cfg->pass.clear(); // Clear the password
    //                        }
    //                    }

    //                    // Replace the old configuration with the new one
    //                    if (oldCfg != nullptr)
    //                        this->pm->replaceCfg(std::move(cfg));
    //                    else
    //                        this->pm->addCfg(std::move(cfg));
    //                } else
    //                    oldCfg->pos = pos;
    //            }
    //        }
    //    }
}

#endif /*ENABLE_PLUGIN_CASHFLOW*/
