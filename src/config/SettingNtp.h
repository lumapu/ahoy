//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_NTP_H__
#define __SETTING_NTP_H__

#include "SettingBase.h"

#pragma once

class SettingNtp : public SettingBase {
    public: /*types*/
        constexpr static uint8_t MaxAddressLength = 33;

    public:
        SettingNtp();
        virtual ~SettingNtp() = default;

        const char* getKey() override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj) override;

    public:
        char addr[MaxAddressLength];
        uint16_t port;
        uint16_t interval; // in minutes

    private:
        constexpr static const char* const key = "ntp";
};

#endif /*__SETTING_NTP_H__*/
