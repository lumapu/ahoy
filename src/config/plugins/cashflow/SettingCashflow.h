//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SETTINGSCASHFLOW_HPP__
    #define __SETTINGSCASHFLOW_HPP__

    #if defined(ENABLE_PLUGIN_CASHFLOW)

        #include "config/SettingBase.h"

class SettingCashflow : public SettingBase {
    public:
        SettingCashflow();
        virtual ~SettingCashflow() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;

    public:
        bool enabled;
        //        bool log_over_webserial;
        //        bool log_over_mqtt;
        //        bool debug;
        //        bool mqttSendData;
};

    #endif /*ENABLE_PLUGIN_CASHFLOW*/

#endif /*__SETTINGSCASHFLOW_HPP__*/
