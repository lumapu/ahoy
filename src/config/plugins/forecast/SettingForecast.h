//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_FORECAST)

#ifndef __SETTING_ENABLE_PLUGIN_FORECAST_H__
#define __SETTING_ENABLE_PLUGIN_FORECAST_H__

#pragma once

#include "../../SettingBase.h"

class SettingForecast : public SettingBase {
    public:
        SettingForecast();
        virtual ~SettingForecast() = default;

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

#endif /*__SETTING_ENABLE_PLUGIN_FORECAST_H__*/

#endif /*#if defined(ENABLE_PLUGIN_FORECAST)*/