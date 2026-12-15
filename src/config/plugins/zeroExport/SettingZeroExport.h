//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SETTINGSZEROEXPORT_HPP__
    #define __SETTINGSZEROEXPORT_HPP__

    #include "config/SettingBase.h"

class SettingZeroExport : public SettingBase {
    public:
        SettingZeroExport();
        virtual ~SettingZeroExport() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;

    public:
        bool enabled;
        bool sleep;
        // bool log_over_webserial;
        // bool log_over_mqtt;
        bool debug;
};

#endif /*__SETTINGSZEROEXPORT_HPP__*/
