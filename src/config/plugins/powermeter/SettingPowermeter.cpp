//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_POWERMETER)

#include "config/plugins/powermeter/SettingPowermeter.h"

#include <mbedtls/sha256.h>

#include "plugins/powermeter/Powermeter.hpp"
#include "plugins/powermeter/PowermeterCfg.hpp"

SettingPowermeter::SettingPowermeter()
    : enabled {false}
    , log_over_webserial {false}
    , log_over_mqtt {false}
    , debug {false}
    , mqttSendData {false}
{}

const char* SettingPowermeter::getKey() {
    constexpr static const char* const key = "pm";
    return key;
}

SettingChanges::SettingChange SettingPowermeter::getChangeFlag() const {
    return SettingChange::Powermeter;
}

// Funktion zum Berechnen des SHA-256 Hashes
// TODO: Diese Funktion ist nicht bestandteil der Klasse SettingPowermeter und gehört somit entweder nicht hier her oder muss bestandteil der Klasse werden oder der Code in fromJson integriert wenn er nur dort benötigt wird ... je nachdem wenn die anderen Powermeter implementiert/getestet wurden
std::string calculateSHA256(std::string input) {
    uint8_t hash[32];  // SHA-256 produziert einen 256-bit Hash (32 Bytes)
    mbedtls_sha256_context ctx;
    mbedtls_sha256_init(&ctx);
    mbedtls_sha256_starts(&ctx, 0);  // 0 für SHA-256 (1 für SHA-224)
    mbedtls_sha256_update(&ctx, (const unsigned char*)input.c_str(), input.length());
    mbedtls_sha256_finish(&ctx, hash);
    mbedtls_sha256_free(&ctx);

    // Umwandlung des Hashes in einen hexadezimalen String
    char hexHash[65];  // 64 Zeichen + Nullterminierung
    for (int i = 0; i < 32; i++) {
        sprintf(hexHash + (i * 2), "%02x", hash[i]);  // Führende Nullen erhalten
// TODO: snprintf statt sprintf
    }

    return std::string(hexHash);
}

void SettingPowermeter::toJson(JsonObject obj, bool includePassword) {
    obj["enabled"] = this->enabled;
    obj["log_over_webserial"] = this->log_over_webserial;
    obj["log_over_mqtt"] = this->log_over_mqtt;
    obj["debug"] = this->debug;
    obj["mqttSendData"] = this->mqttSendData;
    JsonArray cfgArr = obj["cfgs"].to<JsonArray>();
    if(nullptr != this->pm) {
        pm->sortBy(&PowermeterCfg::pos);
        uint8_t pos = 0;
        this->pm->forEachCfg([cfgArr, &pos](PowermeterCfg& cfg) {
            JsonObject objCfg = cfgArr.add<JsonObject>();
            // General
            objCfg["id"] = cfg.id;
            objCfg["pos"] = pos++;
            objCfg["enabled"] = cfg.enabled;
            objCfg["name"] = cfg.name;
            // Properties
//            objCfg["properties"] = cfg.user;
// ArduinoJson kann direkt in eine JsonVariant-Referenz deserialisieren
DeserializationError err = deserializeJson(objCfg["properties"], cfg.user);
if (err) {
    // Fallback: falls user (noch) kein gültiges JSON enthält,
    // z.B. leerer String oder Altbestand -> als leeres Objekt/String ablegen
    objCfg["properties"].to<JsonObject>();
}
            objCfg["type"] = (uint8_t)cfg.type;
            objCfg["refresh"] = cfg.refresh;
            objCfg["url"] = cfg.url;
            // objCfg["jsonPathPowerSum"] = cfg.jsonPathPowerSum;
            // objCfg["jsonPathPowerL1"] = cfg.jsonPathPowerL1;
            // objCfg["jsonPathPowerL2"] = cfg.jsonPathPowerL2;
            // objCfg["jsonPathPowerL3"] = cfg.jsonPathPowerL3;
            // objCfg["jsonPathConsum"] = cfg.jsonPathConsum;
            // objCfg["jsonPathDeliver"] = cfg.jsonPathDeliver;
            objCfg["user"] = cfg.user;
            // objCfg["pass"] = cfg.pass; // do not include password
            // objCfg["cred"] = cfg.cred; // do not include cred
            return true; // continue forEachCfg
        });
    }
}

void SettingPowermeter::fromJson(JsonObject obj, bool fromFile) {
    getVal<bool>(obj, "enabled", &this->enabled);
    getVal<bool>(obj, "log_over_webserial", &this->log_over_webserial);
    getVal<bool>(obj, "log_over_mqtt", &this->log_over_mqtt);
    getVal<bool>(obj, "debug", &this->debug);
    getVal<bool>(obj, "mqttSendData", &this->mqttSendData);
    if (!obj["cfgs"].isNull()) {
        int8_t pos = -2;
        for (uint8_t i = 0; i < obj["cfgs"].size(); i++) {
            JsonObject objCfg = obj["cfgs"][i];
            uint8_t id = 255;
            getVal<uint8_t>(objCfg, "id", &id);
            getVal<int8_t>(objCfg, "pos", &pos);

            PowermeterCfg* oldCfg = this->pm->findCfgById(id);

            if (-1 == pos) { // -1 -> delete this item
                if (oldCfg != nullptr)
                    this->pm->removeCfg(oldCfg);
            } else {
                bool modified = true; // needed if config is read from LittleFS
                getVal<bool>(objCfg, "modified", &modified);

                if(modified) {
                    if (255 == id)
                        id = this->pm->getNextId();

                    // Create a new temporary configuration
                    auto cfg = std::make_unique<PowermeterCfg>(id);
                    cfg->pos = pos;

                    // General
                    getVal<bool>(objCfg, "enabled", &cfg->enabled);
                    getString(objCfg, "name", cfg->name);
                    // Properties
//                    getString(objCfg, "properties", cfg->user);
if (!objCfg["properties"].isNull()) {
    cfg->user.clear();
    serializeJson(objCfg["properties"], cfg->user); // schreibt direkt in std::string
} else {
    cfg->user.clear();
}
                    getVal<uint8_t>(objCfg, "type", (uint8_t*)(&cfg->type));
                    getVal<uint8_t>(objCfg, "refresh", (uint8_t*)(&cfg->refresh));
                    getString(objCfg, "url", cfg->url);
                    getString(objCfg, "user", cfg->user);
                    // getString(objCfg, "pass", cfg->pass);
                    // getString(objCfg, "cred", cfg->cred);
                    // getString(objCfg, "jsonPathPowerSum", cfg->jsonPathPowerSum);
                    // getString(objCfg, "jsonPathPowerL1", cfg->jsonPathPowerL1);
                    // getString(objCfg, "jsonPathPowerL2", cfg->jsonPathPowerL2);
                    // getString(objCfg, "jsonPathPowerL3", cfg->jsonPathPowerL3);
                    // getString(objCfg, "jsonPathConsum", cfg->jsonPathConsum);
                    // getString(objCfg, "jsonPathDeliver", cfg->jsonPathDeliver);

                    // #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY)
                    // if (cfg->type == Powermeter_Type::Shelly) {
                    //     if (!cfg->pass.empty()) {
                    //         cfg->cred = calculateSHA256(cfg->user + ":" + cfg->cred + ":" + cfg->pass);  // Store the hash as cred
                    //         cfg->pass.clear(); // Clear the password
                    //     }
                    // }
                    // #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY*/
// #warning("todo")

                    // Replace the old configuration with the new one
                    if (oldCfg != nullptr)
                        this->pm->replaceCfg(std::move(cfg));
                    else
                        this->pm->addCfg(std::move(cfg));
                } else
                    oldCfg->pos = pos;
            }
        }
    }
}

#endif /*ENABLE_PLUGIN_POWERMETER*/
