//-----------------------------------------------------------------------------
// 2025 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_NTP_H__
#define __SETTING_NTP_H__

#include "SettingBase.h"

#pragma once

class SettingNtp : public SettingBase {
    public:
        SettingNtp();
        virtual ~SettingNtp() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;

    public:
        std::string addr;
        uint16_t port;
        uint16_t interval; // in minutes
};

#endif /*__SETTING_NTP_H__*/
