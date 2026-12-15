//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)

    #include "config/plugins/consumer/SettingConsumer.h"

    #include "plugins/consumer/Consumer.hpp"
    #include "plugins/consumer/ConsumerCfg.hpp"

SettingConsumer::SettingConsumer()
    : enabled {false}
    , log_over_webserial {false}
    , log_over_mqtt {false}
    , debug {false} {}

const char* SettingConsumer::getKey() {
    constexpr static const char* const key = "con";
    return key;
}

SettingChanges::SettingChange SettingConsumer::getChangeFlag() const { return SettingChange::Consumer; }

void SettingConsumer::toJson(JsonObject obj, bool includePassword) {
    obj["enabled"]            = this->enabled;
    obj["log_over_webserial"] = this->log_over_webserial;
    obj["log_over_mqtt"]      = this->log_over_mqtt;
    obj["debug"]              = this->debug;
    JsonArray cfgArr          = obj["cfgs"].to<JsonArray>();
    if (nullptr != this->con) {
        con->sortBy(&ConsumerCfg::pos);
        uint8_t pos = 0;
        con->forEachCfg([cfgArr, &pos](ConsumerCfg& cfg) {
            JsonObject objCfg = cfgArr.add<JsonObject>();
            // General
            objCfg["id"]      = cfg.id;
            objCfg["pos"]     = pos++;
            objCfg["enabled"] = cfg.enabled;
            objCfg["name"]    = cfg.name;
            // Powermeter
            objCfg["pmId"]     = cfg.pmId;
            objCfg["pmTarget"] = (uint8_t)cfg.pmTarget;
            // Properties
            objCfg["type"]    = (uint8_t)cfg.type;
            objCfg["refresh"] = cfg.refresh;
            // Properties State
            objCfg["urlState"]        = cfg.urlState;
            objCfg["jsonPathState"]   = cfg.jsonPathState;
            objCfg["jsonPathPercent"] = cfg.jsonPathPercent;
            objCfg["jsonPathPower"]   = cfg.jsonPathPower;
            // Properties Set
            objCfg["urlSet"]     = cfg.urlSet;
            objCfg["varState"]   = cfg.varState;
            objCfg["varPercent"] = cfg.varPercent;
            return true; // continue forEachCfg
        });
    }
}

void SettingConsumer::fromJson(JsonObject obj, bool fromFile) {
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

            ConsumerCfg* oldCfg = this->con->findCfgById(id);

            if (-1 == pos) {
                if (oldCfg != nullptr)
                    this->con->removeCfg(oldCfg);
            } else {
                bool modified = true; // needed if config is read from LittleFS
                getVal<bool>(objCfg, "modified", &modified);

                if (modified) {
                    if (255 == id)
                        id = this->con->getNumberOfCfgs();

                    // Create a new temporary configuration
                    auto cfg = std::make_unique<ConsumerCfg>(id);
                    cfg->pos = pos;

                    // General
                    getVal<bool>(objCfg, "enabled", &cfg->enabled);
                    getString(objCfg, "name", cfg->name);
                    // Powermeter
                    getVal<uint8_t>(objCfg, "pmId", (uint8_t*)(&cfg->pmId));
                    getVal<uint8_t>(objCfg, "pmTarget", (uint8_t*)(&cfg->pmTarget));
                    // Properties
                    getVal<uint8_t>(objCfg, "type", (uint8_t*)(&cfg->type));
                    getVal<uint8_t>(objCfg, "refresh", (uint8_t*)(&cfg->refresh));
                    // Properties State
                    getString(objCfg, "urlState", cfg->urlState);
                    getString(objCfg, "jsonPathState", cfg->jsonPathState);
                    getString(objCfg, "jsonPathPercent", cfg->jsonPathPercent);
                    getString(objCfg, "jsonPathPower", cfg->jsonPathPower);
                    // Properties Set
                    getString(objCfg, "urlSet", cfg->urlSet);
                    getString(objCfg, "varState", cfg->varState);
                    getString(objCfg, "varPercent", cfg->varPercent);

                    // Replace the old configuration with the new one
                    if (oldCfg != nullptr)
                        this->con->replaceCfg(std::move(cfg));
                    else
                        this->con->addCfg(std::move(cfg));
                } else
                    oldCfg->pos = pos;
            }
        }
    }
}

#endif /*ENABLE_PLUGIN_CONSUMER*/
