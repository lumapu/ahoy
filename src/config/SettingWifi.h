//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SETTINGWIFI_HPP__
    #define __SETTINGWIFI_HPP__

    #include "config/SettingBase.h"

class SettingWifi : public SettingBase {
    public: /*types*/
        constexpr static uint8_t MaxPasswordLength      = 65;
        constexpr static uint8_t MaxSsidLength          = 33;
        constexpr static const char* const defaultApPwd = "ahoy-dtu";

    public:
        SettingWifi();
        virtual ~SettingWifi() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;

    public:
        char stationSsid[MaxSsidLength];
        char stationPwd[MaxPasswordLength];
        bool isHidden;
        char apPwd[MaxPasswordLength];
};

#endif /*__SETTINGWIFI_HPP__*/
