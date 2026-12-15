//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SETTINGSPOWERMETER_HPP__
    #define __SETTINGSPOWERMETER_HPP__

    #if defined(ENABLE_PLUGIN_POWERMETER)

        #include "config/SettingBase.h"

class SettingPowermeter : public SettingBase {
    public:
        SettingPowermeter();
        virtual ~SettingPowermeter() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;

    public:
        bool enabled;
        bool log_over_webserial;
        bool log_over_mqtt;
        bool debug;
        bool mqttSendData;
};

    #endif /*ENABLE_PLUGIN_POWERMETER*/

#endif /*__SETTINGSPOWERMETER_HPP__*/
