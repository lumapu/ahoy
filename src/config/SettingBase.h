//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SETTINGBASE_HPP__
    #define __SETTINGBASE_HPP__

    #include <ArduinoJson.h>
    #include "hm/HmSystem.hpp"
    #include "config/SettingChanges.hpp"

    #if defined(ENABLE_PLUGIN_ZEROEXPORT)
class ZeroExport;
    #endif

    #if defined(ENABLE_PLUGIN_POWERMETER)
class Powermeter;
    #endif

    #if defined(ENABLE_PLUGIN_CONSUMER)
class Consumer;
    #endif

    #if defined(ENABLE_PLUGIN_BATTERY)
class Battery;
    #endif

    #if defined(ENABLE_PLUGIN_FORECAST)
class Forecast;
    #endif

    #if defined(ENABLE_PLUGIN_CASHFLOW)
class Cashflow;
    #endif

    #if defined(ENABLE_PLUGIN_WIREGUARD)
class WireGuardWrapper;
    #endif

    #if defined(F) && defined(ESP32)
        #undef F
        #define F(sl) (sl)
    #endif

class SettingBase {
    protected: /* types */
        using SettingChange                           = SettingChanges::SettingChange;
        static constexpr uint8_t InvalidInverterIndex = 0xFF;

    public:
        SettingBase();
        virtual ~SettingBase() = default;

        virtual const char* getKey()                                      = 0;
        virtual SettingChange getChangeFlag() const                       = 0;
        virtual void toJson(JsonObject obj, bool includePassword = false) = 0;
        virtual void fromJson(JsonObject obj, bool fromFile = false)      = 0;

        void setDefaultDeviceName(std::string& deviceName);
        void setHmSystem(HmSystem* sys);

    #if defined(ENABLE_PLUGIN_POWERMETER)
        void setPowermeter(Powermeter* pm);
    #endif

    #if defined(ENABLE_PLUGIN_CONSUMER)
        void setConsumer(Consumer* con);
    #endif

    #if defined(ENABLE_PLUGIN_ZEROEXPORT)
        void setZeroExport(ZeroExport* ze);
    #endif

    #if defined(ENABLE_PLUGIN_BATTERY)
        void setBattery(Battery* bat);
    #endif

    #if defined(ENABLE_PLUGIN_FORECAST)
        void setForecast(Forecast* fo);
    #endif

    #if defined(ENABLE_PLUGIN_CASHFLOW)
        void setCashflow(Cashflow* cf);
    #endif

    #if defined(ENABLE_PLUGIN_WIREGUARD)
        void setWireGuard(WireGuardWrapper* wg);
    #endif

    public:
        static void getChar(JsonObject obj, const char* key, char* dst, int maxLen) {
            if (obj[key].isNull())
                return;

            const char* val = obj[key].as<const char*>();
            if (!val)
                return;

            if ((strcmp(val, "undefined") == 0) || (strcmp(val, "null") == 0))
                return;

            // Use strncmp for safer comparison
            bool isPwdKey = (strncmp(key, "pwd", 4) == 0) || (strncmp(key, "ap_pwd", 7) == 0);

            if (isPwdKey) {
                if (val[0] == '\0')
                    return; // empty password, skip

                if (strncmp(val, "del", 4) == 0) {
                    obj[key] = ""; // clear password
                    return;
                }
            }

            strncpy(dst, val, maxLen);
            dst[maxLen - 1] = '\0'; // ensure null-termination
        }

        static void getString(JsonObject obj, const char* key, std::string& dst) {
            if (obj[key].isNull())
                return;

            const char* raw = obj[key].as<const char*>();
            if (!raw)
                return;

            if ((strcmp(raw, "undefined") == 0) || (strcmp(raw, "null") == 0))
                return;

            // Special password handling
            size_t len = strlen(key);
            if ((strncmp(key, "pwd", 4) == 0) || (strncmp(key, "ap_pwd", 7) == 0) ||
                (len >= 4 && strcmp(key + len - 4, "_key") == 0)) {
                if (raw[0] == '\0')
                    return; // empty password / key, do not change destination

                if (strcmp(raw, "del") == 0) {
                    dst.clear(); // clear / delete password / key
                    return;
                }
            }

            dst = raw;

            // remove trailing spaces
            while (!dst.empty() && isspace((unsigned char)dst.back())) {
                dst.pop_back();
            }
        }

        template <typename T = uint8_t> static void getVal(JsonObject obj, const char* key, T* dst) {
            if (!obj[key].isNull())
                *dst = obj[key];
        }

        template <typename T = uint8_t>
        static void getVal(JsonObject obj, const char* key, std::function<void(T val)> cb) {
            if (!obj[key].isNull())
                cb(obj[key]);
        }

        static void cleanMqttTopic(std::string& str);

    protected:
        // note: char *str needs to be at least 16 bytes long
        void ip2Char(uint8_t ip[], char* str);
        void ip2Arr(uint8_t ip[], const char* ipStr);

        double round1(double value);
        double round3(double value);

        static void inverterFromRef(uint64_t ref, uint8_t& index, uint64_t& serial);
        static uint64_t inverterRef(uint8_t index, uint64_t serial);

    protected:
        static HmSystem* sys;

    #if defined(ENABLE_PLUGIN_POWERMETER)
        static Powermeter* pm;
    #endif

    #if defined(ENABLE_PLUGIN_CONSUMER)
        static Consumer* con;
    #endif

    #if defined(ENABLE_PLUGIN_ZEROEXPORT)
        static ZeroExport* ze;
    #endif

    #if defined(ENABLE_PLUGIN_BATTERY)
        static Battery* bat;
    #endif

    #if defined(ENABLE_PLUGIN_FORECAST)
        static Forecast* fo;
    #endif

    #if defined(ENABLE_PLUGIN_CASHFLOW)
        static Cashflow* cf;
    #endif

    #if defined(ENABLE_PLUGIN_WIREGUARD)
        static WireGuardWrapper* wg;
    #endif
};

#endif /*__SETTINGBASE_HPP__*/
