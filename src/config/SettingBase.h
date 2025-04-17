//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_INTERFACE_H__
#define __SETTING_INTERFACE_H__

#pragma once

#include <ArduinoJson.h>
#include "../hm/HmSystem.hpp"

#if defined(PLUGIN_ZEROEXPORT)
class ZeroExport;
#endif

#if defined(PLUGIN_POWERMETER)
class Powermeter;
#endif

#if defined(PLUGIN_CONSUMER)
class Consumer;
#endif

#if defined(PLUGIN_BATTERY)
class Battery;
#endif

#if defined(F) && defined(ESP32)
  #undef F
  #define F(sl) (sl)
#endif


class SettingBase {
    public:
        SettingBase();
        virtual ~SettingBase() = default;

        virtual const char* getKey() = 0;
        virtual void setup();
        virtual void toJson(JsonObject obj, bool includePassword = false) = 0;
        virtual void fromJson(JsonObject obj) = 0;

        void setDefaultDeviceName(char ptr[], const uint8_t maxLen);
        void setHmSystem(HmSystem *sys);

        #if defined(PLUGIN_POWERMETER)
        void setPowermeter(Powermeter *pm);
        #endif

        #if defined(PLUGIN_CONSUMER)
        void setConsumer(Consumer *con);
        #endif

        #if defined(PLUGIN_ZEROEXPORT)
        void setZeroExport(ZeroExport *ze);
        #endif

        #if defined(PLUGIN_BATTERY)
        void setBattery(Battery *bat);
        #endif

    public:
        #if defined(ESP32)
        static void getChar(JsonObject obj, const char *key, char *dst, int maxLen)
        #else
        static void getChar(JsonObject obj, const __FlashStringHelper *key, char *dst, int maxLen)
        #endif
        {
            if(obj.containsKey(key)) {
                bool proceed = true;
                if(strcmp("pwd", key) || strcmp("ap_pwd", key)) {
                    if(obj[key].as<const char*>()[0] == '\0')
                        proceed = false; // empty password
                    else if(obj[key].as<String>() == String("del"))
                        obj[key] = ""; // clear / delete password
                }

                if(proceed) {
                    snprintf(dst, maxLen, "%s", obj[key].as<const char*>());
                    dst[maxLen-1] = '\0';
                }
            }
        }

        #if defined(ESP32)
        template<typename T=uint8_t>
        static void getVal(JsonObject obj, const char *key, T *dst)
        #else
        template<typename T=uint8_t>
        static void getVal(JsonObject obj, const __FlashStringHelper *key, T *dst)
        #endif
        {
            if(obj.containsKey(key))
                *dst = obj[key];
        }

        #if defined(ESP32)
        template<typename T=uint8_t>
        static void getVal(JsonObject obj, const char *key, std::function<void(T val)> cb)
        #else
        template<typename T=uint8_t>
        static void getVal(JsonObject obj, const __FlashStringHelper *key, T *dst)
        #endif
        {
            if(obj.containsKey(key))
                cb(obj[key]);
        }

    protected:
        // note: char *str needs to be at least 16 bytes long
        void ip2Char(uint8_t ip[], char *str);
        void ip2Arr(uint8_t ip[], const char *ipStr);

        double round1(double value);
        double round3(double value);

    protected:
        static HmSystem* sys;

        #if defined(PLUGIN_POWERMETER)
        static Powermeter* pm;
        #endif

        #if defined(PLUGIN_CONSUMER)
        static Consumer* con;
        #endif

        #if defined(PLUGIN_ZEROEXPORT)
        static ZeroExport* ze;
        #endif

        #if defined(PLUGIN_BATTERY)
        static Battery* bat;
        #endif
   };

#endif /* __SETTING_INTERFACE_H__ */
