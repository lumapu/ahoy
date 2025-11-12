//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_POWERMETER) && defined(ENABLE_MQTT)

#ifndef __SETTING_PLUGIN_POWERMETER_H__
#define __SETTING_PLUGIN_POWERMETER_H__

#pragma once

#include "../../SettingBase.h"

class SettingPowermeter : public SettingBase {
    public:
        SettingPowermeter();
        virtual ~SettingPowermeter() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj) override;

    public:
        bool enabled;
        bool log_over_webserial;
        bool log_over_mqtt;
        bool debug;
        bool mqttSendData;
};

#endif /* __SETTING_PLUGIN_POWERMETER_H__ */

#endif /* #if defined(ENABLE_PLUGIN_POWERMETER) */