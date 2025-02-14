//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_CONSUMER)

#ifndef __SETTING_PLUGIN_CONSUMER_H__
#define __SETTING_PLUGIN_CONSUMER_H__

#pragma once

#include "../../SettingBase.h"
//#include "SettingConsumerCfg.h"

class SettingConsumer : public SettingBase {
//    public: /*types*/
//        constexpr static uint8_t MaxCfg = 8;

    public:
        SettingConsumer();
        virtual ~SettingConsumer() = default;

        const char* getKey() override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj) override;

    public:
        bool enabled;
//        bool sleep;
        bool log_over_webserial;
        bool log_over_mqtt;
        bool debug;
//        SettingConsumerCfg cfg[MaxCfg];
};

#endif /*__SETTING_PLUGIN_CONSUMER_H__*/

#endif /*#if defined(PLUGIN_CONSUMER)*/