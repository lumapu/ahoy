//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_CONSUMER)

#include "SettingConsumer.h"

#include "../../../plugins/consumer/Consumer.hpp"
#include "../../../plugins/consumer/ConsumerCfg.hpp"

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
        con->loopThroughCfgs([cfgArr](ConsumerCfg* cfg) {
            JsonObject objCfg = cfgArr.createNestedObject();
            // General
            objCfg[F("id")] = cfg->id;
            objCfg[F("enabled")] = cfg->enabled;
            objCfg[F("name")] = cfg->name;
            // Powermeter
            objCfg[F("pmId")] = cfg->pmId;
            objCfg[F("pmTarget")] = (uint8_t)cfg->pmTarget;
            // Properties
            objCfg[F("type")] = (uint8_t)cfg->type;
            objCfg[F("refresh")] = cfg->refresh;
            // Properties State
            objCfg[F("urlState")] = cfg->urlState;
            objCfg[F("jsonPathState")] = cfg->jsonPathState;
            objCfg[F("jsonPathPercent")] = cfg->jsonPathPercent;
            objCfg[F("jsonPathPower")] = cfg->jsonPathPower;
            // Properties Set
            objCfg[F("urlSet")] = cfg->urlSet;
            objCfg[F("varState")] = cfg->varState;
            objCfg[F("varPercent")] = cfg->varPercent;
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

            ConsumerCfg* oldCfg = this->con->findCfgById(id);

            bool removeCfg = false;
            getVal<bool>(objCfg, F("del"), &removeCfg);

            if(removeCfg) {
                if (oldCfg != nullptr)
                    this->con->removeCfg(oldCfg);
            } else {
                bool modified = true; // needed if config is read from LittleFS
                if (objCfg.containsKey(F("id")))
                    getVal<bool>(objCfg, F("modified"), &modified);

                if(modified) {
                    // Create a new temporary configuration
                    auto cfg = std::make_unique<ConsumerCfg>(id);

                    // General
                    getVal<bool>(objCfg, F("enabled"), &cfg->enabled);
                    getChar(objCfg, F("name"), cfg->name, ConsumerCfg::MaxLengthName);
                    // Powermeter
                    getVal<uint8_t>(objCfg, F("pmId"), (uint8_t*)(&cfg->pmId));
                    getVal<uint8_t>(objCfg, F("pmTarget"), (uint8_t*)(&cfg->pmTarget));
                    // Properties
                    getVal<uint8_t>(objCfg, F("type"), (uint8_t*)(&cfg->type));
                    getVal<uint8_t>(objCfg, F("refresh"), (uint8_t*)(&cfg->refresh));
                    // Properties State
                    getChar(objCfg, F("urlState"), cfg->urlState, ConsumerCfg::MaxLengthUrl);
                    getChar(objCfg, F("jsonPathState"), cfg->jsonPathState, ConsumerCfg::MaxLengthJsonpath);
                    getChar(objCfg, F("jsonPathPercent"), cfg->jsonPathPercent, ConsumerCfg::MaxLengthJsonpath);
                    getChar(objCfg, F("jsonPathPower"), cfg->jsonPathPower, ConsumerCfg::MaxLengthJsonpath);
                    // Properties Set
                    getChar(objCfg, F("urlSet"), cfg->urlSet, ConsumerCfg::MaxLengthJsonpath);
                    getChar(objCfg, F("varState"), cfg->varState, ConsumerCfg::MaxLengthJsonpath);
                    getChar(objCfg, F("varPercent"), cfg->varPercent, ConsumerCfg::MaxLengthJsonpath);


                    // Replace the old configuration with the new one
                    if (oldCfg != nullptr)
                        this->con->replaceCfg(std::move(cfg));
                    else
                        this->con->addCfg(std::move(cfg));
                }
            }
        }
    }
}

#endif /*#if defined(PLUGIN_CONSUMER)*/