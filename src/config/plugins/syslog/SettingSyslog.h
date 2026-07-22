//-----------------------------------------------------------------------------
// 2025 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_SYSLOG)

#ifndef __SETTING_SYSLOG_H__
#define __SETTING_SYSLOG_H__

#pragma once

#include "../../SettingBase.h"

class SettingSyslog : public SettingBase {
    public:
        SettingSyslog();
        virtual ~SettingSyslog() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;
        void fromLegacySerialJson(JsonObject obj);

    public:
        bool enabled;
        uint8_t ip[4];
        uint16_t port;
        std::string hostname;
};

#endif /*__SETTING_SYSLOG_H__*/

#endif /*ENABLE_PLUGIN_SYSLOG*/
