//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_WIFI_H__
#define __SETTING_WIFI_H__

#include "SettingBase.h"

#pragma once

class SettingWifi : public SettingBase {
    public: /*types*/
        constexpr static uint8_t MaxPasswordLength = 65;
        constexpr static uint8_t MaxSsidLength = 33;

    public:
        SettingWifi();
        virtual ~SettingWifi() = default;

        const char* getKey() override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj) override;

    public:
        char stationSsid[MaxSsidLength];
        char stationPwd[MaxPasswordLength];
        bool isHidden;
        char apPwd[MaxPasswordLength];

    private:
        constexpr static const char* const defaultApPwd = "esp_8266";
};

#endif /*__SETTING_WIFI_H__*/
