//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_POWERMETER_H__
#define __SETTING_POWERMETER_H__

#pragma once

#include "../../SettingBase.h"
#include "SettingPowermeterCfg.h"

class SettingPowermeter : public SettingBase {
    public: /*types*/
        constexpr static uint8_t MaxCfg = 8;

    public:
        SettingPowermeter();
        virtual ~SettingPowermeter() = default;

        const char* getKey() override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj) override;

    public:
        bool enabled;
        bool sleep;
        bool log_over_webserial;
        bool log_over_mqtt;
        bool debug;
        SettingPowermeterCfg cfg[MaxCfg];
};

#endif /*__SETTING_POWERMETER_H__*/
