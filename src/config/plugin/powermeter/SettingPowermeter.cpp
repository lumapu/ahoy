//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_POWERMETER)

#include "SettingPowermeter.h"
#include <mbedtls/sha256.h>
// TODO: Warum wird diese Bibliothek nicht in SettingPowermeter.h includiert?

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

// Funktion zum Berechnen des SHA-256 Hashes
// TODO: Diese Funktion ist nicht bestandteil der Klasse SettingPowermeter und gehört somit entweder nicht hier her oder muss bestandteil der Klasse werden oder der Code in fromJson integriert wenn er nur dort benötigt wird ... je nachdem wenn die anderen Powermeter implementiert/getestet wurden
String calculateSHA256(String input) {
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

    return String(hexHash);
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
            objCfg[F("id")] = cfg->id;
            // General
            objCfg[F("enabled")] = cfg->enabled;
            objCfg[F("name")] = cfg->name;
            // Properties
            objCfg[F("type")] = (uint8_t)cfg->type;
            objCfg[F("refresh")] = cfg->refresh;
            objCfg[F("url")] = cfg->url;
            objCfg[F("jsonPathPowerSum")] = cfg->jsonPathPowerSum;
            objCfg[F("jsonPathPowerL1")] = cfg->jsonPathPowerL1;
            objCfg[F("jsonPathPowerL2")] = cfg->jsonPathPowerL2;
            objCfg[F("jsonPathPowerL3")] = cfg->jsonPathPowerL3;
            objCfg[F("jsonPathConsum")] = cfg->jsonPathConsum;
            objCfg[F("jsonPathDeliver")] = cfg->jsonPathDeliver;
            objCfg[F("user")] = cfg->user;
            objCfg[F("pass")] = cfg->pass; // do not include password
            objCfg[F("cred")] = cfg->cred; // do not include cred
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
        for (uint8_t i = 0; i < obj[F("cfgs")].size(); i++) {
            JsonObject objCfg = obj[F("cfgs")][i];
            uint8_t id = this->pm->getNumberOfCfgs() - 1;
            if (objCfg.containsKey(F("id")))
                getVal<uint8_t>(objCfg, F("id"), &id);

            PowermeterCfg* oldCfg = this->pm->findCfgById(id);

            bool removeCfg = false;
            getVal<bool>(objCfg, F("del"), &removeCfg);

            if (removeCfg) {
                if (oldCfg != nullptr)
                    this->pm->removeCfg(oldCfg);
            } else {
                // Create a new temporary configuration
                PowermeterCfg newCfg(id);

                // General
                getVal<bool>(objCfg, F("enabled"), &newCfg.enabled);
                getChar(objCfg, F("name"), newCfg.name, PowermeterCfg::MaxLengthName);
                // Properties
                getVal<uint8_t>(objCfg, F("type"), (uint8_t*)(&newCfg.type));
                getVal<uint8_t>(objCfg, F("refresh"), (uint8_t*)(&newCfg.refresh));
                getChar(objCfg, F("url"), newCfg.url, PowermeterCfg::MaxLengthUrl);
                getChar(objCfg, F("jsonPathPowerSum"), newCfg.jsonPathPowerSum, PowermeterCfg::MaxLengthJsonPath);
                getChar(objCfg, F("jsonPathPowerL1"), newCfg.jsonPathPowerL1, PowermeterCfg::MaxLengthJsonPath);
                getChar(objCfg, F("jsonPathPowerL2"), newCfg.jsonPathPowerL2, PowermeterCfg::MaxLengthJsonPath);
                getChar(objCfg, F("jsonPathPowerL3"), newCfg.jsonPathPowerL3, PowermeterCfg::MaxLengthJsonPath);
                getChar(objCfg, F("jsonPathConsum"), newCfg.jsonPathConsum, PowermeterCfg::MaxLengthJsonPath);
                getChar(objCfg, F("jsonPathDeliver"), newCfg.jsonPathDeliver, PowermeterCfg::MaxLengthJsonPath);
                getChar(objCfg, F("user"), newCfg.user, PowermeterCfg::MaxLengthUser);
                getChar(objCfg, F("pass"), newCfg.pass, PowermeterCfg::MaxLengthPass);
                getChar(objCfg, F("cred"), newCfg.cred, PowermeterCfg::MaxLengthCred);

                if (newCfg.type == PowermeterCfg::PowermeterType::Shelly) {
                    if (newCfg.pass[0] != '\0') {
                        char authParts[PowermeterCfg::MaxLengthUser + PowermeterCfg::MaxLengthPass + PowermeterCfg::MaxLengthCred + 3];  // +3 for two colons and null terminator
                        snprintf(authParts, sizeof(authParts), "%s:%s:%s", newCfg.user, newCfg.cred, newCfg.pass);
                        String ha1 = calculateSHA256(authParts);
                        strncpy(newCfg.cred, ha1.c_str(), PowermeterCfg::MaxLengthCred);  // Store the hash as cred
                        strncpy(newCfg.pass, "", PowermeterCfg::MaxLengthPass);  // Clear the password
                    }
                }

                // Replace the old configuration with the new one
                if (oldCfg != nullptr)
                    this->pm->replaceCfg(std::make_unique<PowermeterCfg>(std::move(newCfg)));
                else
                    this->pm->addCfg(std::make_unique<PowermeterCfg>(std::move(newCfg)));
            }
        }
    }
}

#endif /*#if defined(PLUGIN_POWERMETER)*/