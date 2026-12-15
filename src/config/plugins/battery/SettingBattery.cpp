//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_BATTERY)

    #include "config/plugins/battery/SettingBattery.h"

    #include "plugins/battery/Battery.h"
    #include "plugins/battery/Battery_Cfg.h"

SettingBattery::SettingBattery()
    : enabled {false}
    , log_over_webserial {false}
    , log_over_mqtt {false}
    , debug {false} {}

const char* SettingBattery::getKey() {
    constexpr static const char* const key = "bat";
    return key;
}

SettingChanges::SettingChange SettingBattery::getChangeFlag() const { return SettingChange::Battery; }

void SettingBattery::toJson(JsonObject obj, bool includePassword) {
    obj["enabled"]            = this->enabled;
    obj["log_over_webserial"] = this->log_over_webserial;
    obj["log_over_mqtt"]      = this->log_over_mqtt;
    obj["debug"]              = this->debug;
    JsonArray cfgArr          = obj["cfgs"].to<JsonArray>();
    if (nullptr != this->bat) {
        bat->sortBy(&BatteryCfg::pos);
        uint8_t pos = 0;
        bat->forEachCfg([cfgArr, &pos](BatteryCfg& cfg) {
            JsonObject objCfg = cfgArr.add<JsonObject>();
            // General
            objCfg["id"]      = cfg.id;
            objCfg["pos"]     = pos++;
            objCfg["enabled"] = cfg.enabled;
            objCfg["name"]    = cfg.name;
            // Properties
            objCfg["type"]     = (uint8_t)cfg.type;
            objCfg["ivId"]     = inverterRef(cfg.ivId, cfg.ivSerial);
            objCfg["topicSoC"] = cfg.topicSoC;
            objCfg["topicU"]   = cfg.topicU;
            objCfg["topicP"]   = cfg.topicP;
            objCfg["limitOn"]  = cfg.limitOn;
            objCfg["limitOff"] = cfg.limitOff;
            return true; // continue forEachCfg
        });
    }
}

void SettingBattery::fromJson(JsonObject obj, bool fromFile) {
    getVal<bool>(obj, "enabled", &this->enabled);
    getVal<bool>(obj, "log_over_webserial", &this->log_over_webserial);
    getVal<bool>(obj, "log_over_mqtt", &this->log_over_mqtt);
    getVal<bool>(obj, "debug", &this->debug);
    if (!obj["cfgs"].isNull()) {
        int8_t pos = -2;
        for (uint8_t i = 0; i < obj["cfgs"].size(); i++) {
            JsonObject objCfg = obj["cfgs"][i];
            uint8_t id        = 255;
            getVal<uint8_t>(objCfg, "id", &id);
            getVal<int8_t>(objCfg, "pos", &pos);

            BatteryCfg* oldCfg = this->bat->findCfgById(id);

            if (-1 == pos) { // -1 -> delete this item
                if (oldCfg != nullptr)
                    this->bat->removeCfg(oldCfg);
            } else {
                bool modified = true; // needed if config is read from LittleFS
                getVal<bool>(objCfg, "modified", &modified);

                if (modified) {
                    if (255 == id)
                        id = this->bat->getNumberOfCfgs();

                    // Create a new temporary configuration
                    auto cfg = std::make_unique<BatteryCfg>(id);
                    cfg->pos = pos;

                    // General
                    getVal<bool>(objCfg, "enabled", &cfg->enabled);
                    getString(objCfg, "name", cfg->name);
                    // Properties
                    getVal<uint8_t>(objCfg, "type", (uint8_t*)(&cfg->type));
                    if (!objCfg["ivId"].isNull())
                        inverterFromRef(objCfg["ivId"].as<uint64_t>(), cfg->ivId, cfg->ivSerial);
                    getString(objCfg, "topicSoC", cfg->topicSoC);
                    getString(objCfg, "topicU", cfg->topicU);
                    getString(objCfg, "topicP", cfg->topicP);
                    getVal<float>(objCfg, "limitOn", (float*)(&cfg->limitOn));
                    getVal<float>(objCfg, "limitOff", (float*)(&cfg->limitOff));

                    cleanMqttTopic(cfg->topicSoC);
                    cleanMqttTopic(cfg->topicU);
                    cleanMqttTopic(cfg->topicP);

                    // Replace the old configuration with the new one
                    if (oldCfg != nullptr)
                        this->bat->replaceCfg(std::move(cfg));
                    else
                        this->bat->addCfg(std::move(cfg));
                } else
                    oldCfg->pos = pos;
            }
        }
    }

    if (nullptr != this->bat) {
        this->bat->forEachCfg([](BatteryCfg& cfg) {
            inverterFromRef(inverterRef(cfg.ivId, cfg.ivSerial), cfg.ivId, cfg.ivSerial);
            return true; // continue forEachCfg
        });
    }
}

#endif /*ENABLE_PLUGIN_BATTERY*/
