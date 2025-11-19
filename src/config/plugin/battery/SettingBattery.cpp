//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_BATTERY) && defined(ENABLE_MQTT)

#include "SettingBattery.h"

#include "../../../plugins/battery/Battery.hpp"
#include "../../../plugins/battery/BatteryCfg.hpp"

SettingBattery::SettingBattery()
    : enabled {false}
    , log_over_webserial {false}
    , log_over_mqtt {false}
    , debug {false}
{}

const char* SettingBattery::getKey() {
    constexpr static const char* const key = "bat";
    return key;
}

SettingChanges::SettingChange SettingBattery::getChangeFlag() const {
    return SettingChange::Battery;
}

void SettingBattery::toJson(JsonObject obj, bool includePassword) {
    obj[F("enabled")] = this->enabled;
    obj[F("log_over_webserial")] = this->log_over_webserial;
    obj[F("log_over_mqtt")] = this->log_over_mqtt;
    obj[F("debug")] = this->debug;
    JsonArray cfgArr = obj.createNestedArray(F("cfgs"));
    if(nullptr != this->bat) {
        bat->forEachCfg([cfgArr](BatteryCfg& cfg) {
            JsonObject objCfg = cfgArr.createNestedObject();
            // General
            objCfg[F("id")] = cfg.id;
            objCfg[F("enabled")] = cfg.enabled;
            objCfg[F("name")] = cfg.name;
            // Properties
            objCfg[F("type")] = (uint8_t)cfg.type;
            objCfg[F("ivId")] = cfg.ivId;
            objCfg[F("topicSoC")] = cfg.topicSoC;
            objCfg[F("topicU")] = cfg.topicU;
            objCfg[F("topicP")] = cfg.topicP;
            objCfg[F("limitOn")] = cfg.limitOn;
            objCfg[F("limitOff")] = cfg.limitOff;
            return true; // continue loopThroughCfgs
        });
    }
}

void SettingBattery::fromJson(JsonObject obj) {
    getVal<bool>(obj, F("enabled"), &this->enabled);
    getVal<bool>(obj, F("log_over_webserial"), &this->log_over_webserial);
    getVal<bool>(obj, F("log_over_mqtt"), &this->log_over_mqtt);
    getVal<bool>(obj, F("debug"), &this->debug);
    if (obj.containsKey(F("cfgs"))) {
        for(uint8_t i = 0; i < obj[F("cfgs")].size(); i++) {
            JsonObject objCfg = obj[F("cfgs")][i];
            uint8_t id = this->bat->getNumberOfCfgs();
            if(objCfg.containsKey(F("id")))
                getVal<uint8_t>(objCfg, F("id"), &id);

            BatteryCfg* cfg = this->bat->findCfgById(id);
            if(nullptr == cfg) {
                auto newCfg = std::make_unique<BatteryCfg>(id);
                cfg = this->bat->addCfg(std::move(newCfg));
            } else
                cfg->id = i;

            bool removeCfg = false;
            getVal<bool>(objCfg, F("del"), &removeCfg);

            if(removeCfg)
                this->bat->removeCfg(cfg);
            else {
                // General
                getVal<bool>(objCfg, F("enabled"), &cfg->enabled);
                getString(objCfg, F("name"), cfg->name);
                // Properties
                getVal<uint8_t>(objCfg, F("type"), (uint8_t*)(&cfg->type));
                getVal<uint8_t>(objCfg, F("ivId"), &cfg->ivId);
                getString(objCfg, F("topicSoC"), cfg->topicSoC);
                getString(objCfg, F("topicU"), cfg->topicU);
                getString(objCfg, F("topicP"), cfg->topicP);
                getVal<float>(objCfg, F("limitOn"), (float*)(&cfg->limitOn));
                getVal<float>(objCfg, F("limitOff"), (float*)(&cfg->limitOff));
            }
        }
    }
}

#endif /*#if defined(ENABLE_PLUGIN_BATTERY)*/