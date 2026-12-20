//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SETTINGSCONSUMER_HPP__
    #define __SETTINGSCONSUMER_HPP__

    #if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)

        #include "config/SettingBase.h"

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

    #endif /*ENABLE_PLUGIN_CONSUMER*/

#endif /*__SETTINGSCONSUMER_HPP__*/
