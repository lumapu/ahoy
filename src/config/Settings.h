//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SETTINGS_HPP__
    #define __SETTINGS_HPP__

    #include <Arduino.h>
    #include <ArduinoJson.h>
    #include <algorithm>
    #include <array>

    #include "defines.h"

    #if defined(ENABLE_UTIL_I2C)
        #include "config/SettingI2C.h"
    #endif

    #if defined(ENABLE_UTIL_STORE)
        #include "config/SettingNvs.hpp"
    #endif

    #include "config/SettingNtp.h"
    #include "config/SettingMqtt.h"
    #include "config/SettingSystem.h"
    #include "config/SettingWifi.h"
    #include "config/SettingEthernet.h"
    #include "config/SettingStaticIp.h"
    #include "config/SettingNrf.h"
    #include "config/SettingCmt.h"
    #include "config/SettingSun.h"
    #include "config/SettingSerial.h"
    #if defined(ENABLE_PLUGIN_SYSLOG)
        #include "config/plugins/syslog/SettingSyslog.h"
    #endif
    #include "config/SettingLed.h"
    #if defined(ENABLE_PLUGIN_DISPLAY)
        #include "config/plugins/display/SettingDisplay.h"
    #endif
    #include "config/SettingDtu.h"
    #include "config/SettingWeb.h"

    #if defined(ENABLE_PLUGIN_POWERMETER)
        #include "config/plugins/powermeter/SettingPowermeter.h"
    #endif

    #if defined(ENABLE_PLUGIN_CONSUMER)
        #include "config/plugins/consumer/SettingConsumer.h"
    #endif

    #if defined(ENABLE_PLUGIN_ZEROEXPORT)
        #include "config/plugins/zeroExport/SettingZeroExport.h"
    #endif

    #if defined(ENABLE_PLUGIN_BATTERY)
        #include "config/plugins/battery/SettingBattery.h"
    #endif

    #if defined(ENABLE_PLUGIN_FORECAST)
        #include "config/plugins/forecast/SettingForecast.h"
    #endif

    #if defined(ENABLE_PLUGIN_CASHFLOW)
        #include "config/plugins/cashflow/SettingCashflow.h"
    #endif

    #if defined(ENABLE_PLUGIN_WIREGUARD)
        #include "config/plugins/wireguard/SettingWireGuard.h"
    #endif

class Settings {
    public: /* types */
        constexpr static bool IncludePassword = true;

        struct Config {
                SettingSystem sys;
    #if defined(ENABLE_UTIL_I2C)
                SettingI2C i2c;
    #endif /*ENABLE_UTIL_I2C*/
    #if defined(ENABLE_UTIL_STORE)
                SettingNvs nvs;
    #endif /*ENABLE_UTIL_STORE*/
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
    #if defined(ENABLE_PLUGIN_SYSLOG)
                SettingSyslog syslog;
    #endif
                SettingLed led;
                SettingDtu dtu;
    #if defined(ENABLE_PLUGIN_DISPLAY)
                SettingDisplay display;
    #endif /*ENABLE_PLUGIN_DISPLAY*/
                SettingWeb web;
    #if defined(ENABLE_PLUGIN_POWERMETER)
                SettingPowermeter powermeter;
    #endif
    #if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
                SettingConsumer consumer;
    #endif
    #if defined(ENABLE_PLUGIN_ZEROEXPORT)
                SettingZeroExport zeroExport;
    #endif
    #if defined(ENABLE_PLUGIN_BATTERY)
                SettingBattery battery;
    #endif
    #if defined(ENABLE_PLUGIN_FORECAST)
                SettingForecast forecast;
    #endif
    #if defined(ENABLE_PLUGIN_CASHFLOW)
                SettingCashflow cashflow;
    #endif
    #if defined(ENABLE_PLUGIN_WIREGUARD)
                SettingWireGuard wireguard_client;
    #endif
                // uint16_t configVersion;
        };

        using SettingsUpdatedNotifier = std::function<void(const SettingChanges& changes)>;

    public:
        Settings(HmSystem* sys, SettingsUpdatedNotifier notifier);
        virtual ~Settings() = default;

        void setup(Config*& c, bool enterFailsafe);
        void stop();

        bool saveSettings();
        bool eraseSettings();

        void toJson(JsonObject obj);
        bool fromJson(JsonObject obj, bool fromFile);
        bool readSettings(const char* path);

    private:
        String getJsonString(SettingBase* setting);

    public:
        Config cfg;

    private:
    #if defined(ENABLE_UTIL_I2C)
        constexpr static bool HasUtilI2C = true;
    #else
        constexpr static bool HasUtilI2C = false;
    #endif

    #if defined(ENABLE_UTIL_STORE)
        constexpr static bool HasUtilStore = true;
    #else
        constexpr static bool HasUtilStore = false;
    #endif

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

    #if defined(ENABLE_PLUGIN_POWERMETER)
        constexpr static bool HasPowermeter = true;
    #else
        constexpr static bool HasPowermeter = false;
    #endif

    #if defined(ENABLE_PLUGIN_CONSUMER)
        constexpr static bool HasConsumer = true;
    #else
        constexpr static bool HasConsumer = false;
    #endif

    #if defined(ENABLE_PLUGIN_ZEROEXPORT)
        constexpr static bool HasZeroExport = true;
    #else
        constexpr static bool HasZeroExport = false;
    #endif

    #if defined(ENABLE_PLUGIN_BATTERY)
        constexpr static bool HasBattery = true;
    #else
        constexpr static bool HasBattery = false;
    #endif

    #if defined(ENABLE_PLUGIN_FORECAST)
        constexpr static bool HasForecast = true;
    #else
        constexpr static bool HasForecast = false;
    #endif

    #if defined(ENABLE_PLUGIN_CASHFLOW)
        constexpr static bool HasCashflow = true;
    #else
        constexpr static bool HasCashflow = false;
    #endif

    #if defined(ENABLE_PLUGIN_WIREGUARD)
        constexpr static bool HasWireGuardClient = true;
    #else
        constexpr static bool HasWireGuardClient = false;
    #endif

    #if defined(ENABLE_PLUGIN_SYSLOG)
        constexpr static bool HasSyslog = true;
    #else
        constexpr static bool HasSyslog = false;
    #endif

    #if defined(ENABLE_PLUGIN_DISPLAY)
        constexpr static bool HasDisplay = true;
    #else
        constexpr static bool HasDisplay = false;
    #endif

    private:
        std::array<SettingBase*, 11 + HasUtilI2C + HasUtilStore + IsESP32 + HasEthernet + HasPowermeter + HasConsumer +
                                     HasZeroExport + HasBattery + HasForecast + HasCashflow + HasWireGuardClient +
                                     HasSyslog + HasDisplay>
            settings;
        HmSystem* sys;
        SettingsUpdatedNotifier settingsUpdatedNotifier;
        bool bootDone;
};

#endif /*__SETTINGS_HPP__*/
