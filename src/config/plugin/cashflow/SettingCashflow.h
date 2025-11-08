//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_CASHFLOW)

#ifndef __SETTING_PLUGIN_CASHFLOW_H__
#define __SETTING_PLUGIN_CASHFLOW_H__

#pragma once

#include "../../SettingBase.h"

class SettingCashflow : public SettingBase {
    public:
        SettingCashflow();
        virtual ~SettingCashflow() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj) override;

    public:
        bool enabled;
//        bool log_over_webserial;
//        bool log_over_mqtt;
//        bool debug;
//        bool mqttSendData;
};

#endif /*__SETTING_PLUGIN_CASHFLOW_H__*/

#endif /*#if defined(PLUGIN_CASHFLOW)*/