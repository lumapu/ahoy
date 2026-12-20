//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SETTINGSSYSLOG_HPP__
    #define __SETTINGSSYSLOG_HPP__

    #if defined(ENABLE_PLUGIN_SYSLOG)

        #include "config/SettingBase.h"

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

    #endif /*ENABLE_PLUGIN_SYSLOG*/

#endif /*__SETTINGSSYSLOG_HPP__*/
