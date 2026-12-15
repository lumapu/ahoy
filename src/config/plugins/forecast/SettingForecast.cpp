//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_FORECAST)

    #include "config/plugins/forecast/SettingForecast.h"

    #include "plugins/forecast/Forecast.hpp"
    #include "plugins/forecast/Forecast_Cfg.hpp"

SettingForecast::SettingForecast()
    : enabled {false} //    , log_over_webserial {false}
                      //    , log_over_mqtt {false}
                      //    , debug {false}
                      //    , mqttSendData {false}
{}

const char* SettingForecast::getKey() {
    constexpr static const char* const key = "fo";
    return key;
}

SettingChanges::SettingChange SettingForecast::getChangeFlag() const { return SettingChange::Forecast; }

void SettingForecast::toJson(JsonObject obj, bool includePassword) {
    obj["enabled"] = this->enabled;
    //    obj["log_over_webserial"] = this->log_over_webserial;
    //    obj["log_over_mqtt"] = this->log_over_mqtt;
    //    obj["debug"] = this->debug;
    //    obj["mqttSendData"] = this->mqttSendData;
    JsonArray cfgArr = obj["cfgs"].to<JsonArray>();
    if (nullptr != this->fo) {
        fo->sortBy(&Forecast_Cfg::pos);
        uint8_t pos = 0;
        this->fo->forEachCfg([cfgArr, &pos](Forecast_Cfg& cfg) {
            JsonObject objCfg = cfgArr.add<JsonObject>();
            // General
            objCfg["id"]      = cfg.id;
            objCfg["pos"]     = pos++;
            objCfg["enabled"] = cfg.enabled;
            objCfg["name"]    = cfg.name;
            // Properties
            objCfg["kwp"] = cfg.kwp;
            objCfg["lat"] = cfg.lat;
            objCfg["lon"] = cfg.lon;
            objCfg["azi"] = cfg.azi;
            objCfg["ele"] = cfg.ele;
            // Service
            objCfg["refresh"] = cfg.refresh;
            objCfg["service"] = (uint8_t)cfg.service;
            objCfg["apiKey"]  = cfg.apiKey;
            //            objCfg["url"] = cfg.url;
            //            objCfg["jsonPathPowerSum"] = cfg.jsonPathPowerSum;
            //            objCfg["jsonPathPowerL1"] = cfg.jsonPathPowerL1;
            //            objCfg["jsonPathPowerL2"] = cfg.jsonPathPowerL2;
            //            objCfg["jsonPathPowerL3"] = cfg.jsonPathPowerL3;
            //            objCfg["jsonPathConsum"] = cfg.jsonPathConsum;
            //            objCfg["jsonPathDeliver"] = cfg.jsonPathDeliver;
            //            objCfg["user"] = cfg.user;
            //            objCfg["pass"] = cfg.pass; // do not include password
            //            objCfg["cred"] = cfg.cred; // do not include cred
            return true; // continue forEachCfg
        });
    }
}

void SettingForecast::fromJson(JsonObject obj, bool fromFile) {
    getVal<bool>(obj, "enabled", &this->enabled);
    //    getVal<bool>(obj, "log_over_webserial", &this->log_over_webserial);
    //    getVal<bool>(obj, "log_over_mqtt", &this->log_over_mqtt);
    //    getVal<bool>(obj, "debug", &this->debug);
    //    getVal<bool>(obj, "mqttSendData", &this->mqttSendData);
    if (!obj["cfgs"].isNull()) {
        int8_t pos = -2;
        for (uint8_t i = 0; i < obj["cfgs"].size(); i++) {
            JsonObject objCfg = obj["cfgs"][i];
            uint8_t id        = 255;
            getVal<uint8_t>(objCfg, "id", &id);
            getVal<int8_t>(objCfg, "pos", &pos);

            Forecast_Cfg* oldCfg = this->fo->findCfgById(id);

            if (-1 == pos) {
                if (oldCfg != nullptr)
                    this->fo->removeCfg(oldCfg);
            } else {
                bool modified = true; // needed if config is read from LittleFS
                if (!objCfg["id"].isNull())
                    getVal<bool>(objCfg, "modified", &modified);

                if (modified) {
                    if (255 == id)
                        id = this->fo->getNextId();

                    // Create a new temporary configuration
                    auto cfg = std::make_unique<Forecast_Cfg>(id);
                    cfg->pos = pos;

                    // General
                    getVal<bool>(objCfg, "enabled", &cfg->enabled);
                    getString(objCfg, "name", cfg->name);
                    // Properties
                    getVal<float>(objCfg, "kwp", &cfg->kwp);
                    getVal<float>(objCfg, "lat", &cfg->lat);
                    getVal<float>(objCfg, "lon", &cfg->lon);
                    getVal<float>(objCfg, "azi", &cfg->azi);
                    getVal<float>(objCfg, "ele", &cfg->ele);
                    // Service
                    getVal<uint32_t>(objCfg, "refresh", (uint32_t*)(&cfg->refresh));
                    getVal<uint8_t>(objCfg, "service", (uint8_t*)(&cfg->service));
                    getString(objCfg, "apiKey", cfg->apiKey);
                    //                    getString(objCfg, "url", cfg->url);
                    //                    getString(objCfg, "user", cfg->user);
                    //                    getString(objCfg, "pass", cfg->pass);
                    //                    getString(objCfg, "cred", cfg->cred);
                    //                    getString(objCfg, "jsonPathPowerSum", cfg->jsonPathPowerSum);
                    //                    getString(objCfg, "jsonPathPowerL1", cfg->jsonPathPowerL1);
                    //                    getString(objCfg, "jsonPathPowerL2", cfg->jsonPathPowerL2);
                    //                    getString(objCfg, "jsonPathPowerL3", cfg->jsonPathPowerL3);
                    //                    getString(objCfg, "jsonPathConsum", cfg->jsonPathConsum);
                    //                    getString(objCfg, "jsonPathDeliver", cfg->jsonPathDeliver);

                    // Replace the old configuration with the new one
                    if (oldCfg != nullptr)
                        this->fo->replaceCfg(std::move(cfg));
                    else
                        this->fo->addCfg(std::move(cfg));
                } else
                    oldCfg->pos = pos;
            }
        }
    }
}

#endif /*ENABLE_PLUGIN_FORECAST*/
