//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SETTINGSBATTERY_HPP__
    #define __SETTINGSBATTERY_HPP__

    #if defined(ENABLE_PLUGIN_BATTERY)

        #include "config/SettingBase.h"

class SettingBattery : public SettingBase {
    public:
        SettingBattery();
        virtual ~SettingBattery() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;

    public:
        bool enabled;
        bool log_over_webserial;
        bool log_over_mqtt;
        bool debug;
};

    #endif /*ENABLE_PLUGIN_BATTERY*/

#endif /*__SETTINGSBATTERY_HPP__*/
