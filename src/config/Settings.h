//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTINGS_H__
#define __SETTINGS_H__

#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <algorithm>
#include <array>
#include <memory> // std::shared_ptr
#include <LittleFS.h>

#include "../defines.h"
#include "../utils/dbg.h"
#include "../utils/helper.h"

#include "SettingNtp.h"
#include "SettingMqtt.h"
#include "SettingSystem.h"
#include "SettingWifi.h"
#include "SettingEthernet.h"
#include "SettingStaticIp.h"
#include "SettingNrf.h"
#include "SettingCmt.h"
#include "SettingSun.h"
#include "SettingSerial.h"
#include "SettingLed.h"
#include "SettingDisplay.h"
#include "SettingDtu.h"
#include "SettingWeb.h"

#if defined(ESP32)
    #define MAX_ALLOWED_BUF_SIZE   ESP.getMaxAllocHeap() - 1024
#else
    #define MAX_ALLOWED_BUF_SIZE   ESP.getMaxFreeBlockSize() - 1024
#endif

//#define CONFIG_VERSION      11

class Settings {
    public: /* types */
        constexpr static bool IncludePassword = true;

        struct Config {
            SettingSystem sys;
            SettingWifi wifi;
            #if defined(ETHERNET)
            SettingEthernet eth;
            #endif
            SettingStaticIp ip;
            SettingNtp ntp;
            SettingMqtt mqtt;
            SettingNrf nrf;
            #if defined(ESP32)
            SettingCmt cmt;
            #endif
            SettingSun sun;
            SettingSerial serial;
            SettingLed led;
            SettingDtu dtu;
            SettingDisplay display;
            SettingWeb web;
            bool valid;
            //uint16_t configVersion;
        };

    public:
        Settings(HmSystem *sys);
        virtual ~Settings() = default;

        void setup(Config *&c);
        void stop();

        bool saveSettings();
        bool eraseSettings();

        void toJson(JsonObject obj);
        bool fromJson(JsonObject obj);
        bool readSettings(const char* path);

    private:
        //void getConfigVersion(JsonObject obj);

    public:
        Config cfg;


    private:
        #if defined(ESP32)
        constexpr static bool IsESP32 = true;
        #else
        constexpr static bool IsESP32 = false;
        #endif

        #if defined(ETHERNET)
        constexpr static bool HasEthernet = true;
        #else
        constexpr static bool HasEthernet = false;
        #endif

    private:
        std::array<SettingBase*, 12 + IsESP32 + HasEthernet> settings;
        HmSystem *sys;

};

#endif /*__SETTINGS_H__*/
