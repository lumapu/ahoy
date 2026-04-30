//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)

#ifndef __SETTING_ENABLE_PLUGIN_CONSUMER_H__
#define __SETTING_ENABLE_PLUGIN_CONSUMER_H__

#pragma once

#include "../../SettingBase.h"

class SettingConsumer : public SettingBase {
    public:
        SettingConsumer();
        virtual ~SettingConsumer() = default;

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

#endif /*__SETTING_ENABLE_PLUGIN_CONSUMER_H__*/

#endif /*#if defined(ENABLE_PLUGIN_CONSUMER)*/