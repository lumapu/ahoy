//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __POWERMETERCFG_HPP__
#define __POWERMETERCFG_HPP__

#if defined(ENABLE_PLUGIN_POWERMETER)

#include <cstdint>
#include <vector>
#include <memory>
#include <functional>
#include <atomic>
#include <map>
#include <variant>
#include <ArduinoJson.h>

#include "Powermeter_Type.h"

class PowermeterCfg {
    public: /*types*/
        constexpr static uint8_t MaxLengthName = 25;
        constexpr static uint8_t MaxLengthUrl = 100;
        constexpr static uint8_t MaxLengthUser = 25;
        constexpr static uint8_t MaxLengthPass = 25;
        constexpr static uint8_t MaxLengthCred = 64 + 1;    // Ein vollständiger SHA256-Hash ist 64 Zeichen lang, also muss MaxLengthCred mindestens 65 Zeichen sein (inkl. \0).
        constexpr static uint8_t MaxLengthJsonPath = 100;

    public:
        PowermeterCfg(uint8_t id);
        PowermeterCfg(const PowermeterCfg&) = delete; // copy constructor
        PowermeterCfg(PowermeterCfg&&) = default; // move constructor
        PowermeterCfg& operator=(const PowermeterCfg&) = delete; // copy assignment operator
        PowermeterCfg& operator=(PowermeterCfg&&) = default; // move assignment operator
        virtual ~PowermeterCfg() = default;

        template<typename T>
        bool getProperty(const char* key, T& out) const {
            JsonDocument doc;
            if (deserializeJson(doc, this->user)) return false;

            JsonVariant v = doc[key];
            if (v.isNull()) return false;

            if constexpr (std::is_enum<T>::value) {
                using U = std::underlying_type_t<T>;
                out = static_cast<T>(v.as<U>());
            } else {
                out = v.as<T>();
            }
            return true;
        }

        template <typename T>
        std::optional<T> getValue(const std::string& key) const {
            auto it = values.find(key);
            if (it == values.end()) return std::nullopt;
            if (const T* p = std::get_if<T>(&it->second)) return *p;
            return std::nullopt;
        }

        // std::string getValue(const std::string& key) const;

    public:
        uint8_t id;
        uint8_t pos;
        std::atomic<uint8_t> generation; // used to identify the version of the configuration

        bool enabled;
        std::string name;

        std::string properties;
        std::map<std::string, std::variant<float, std::string>> values;

        Powermeter_State state;
        Powermeter_State nextState;
        uint8_t errorState;

        Powermeter_Type type;
        uint8_t refresh;
        uint32_t lastRun;
        uint8_t wait;
        uint8_t nextWait;

        std::string url;

        std::string user;
        // std::string pass;
        // std::string cred;

        // std::string jsonPathPowerSum;
        // std::string jsonPathPowerL1;
        // std::string jsonPathPowerL2;
        // std::string jsonPathPowerL3;
        // std::string jsonPathConsum;
        // std::string jsonPathDeliver;

        float powerSum;
        float powerL1;
        float powerL2;
        float powerL3;
        uint8_t powerNew;
        float consum;
        float deliver;

        uint8_t error;
};

#endif /* ENABLE_PLUGIN_POWERMETER */

#endif /*__POWERMETERCFG_HPP__*/
