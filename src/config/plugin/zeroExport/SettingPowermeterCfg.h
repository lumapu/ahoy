//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_POWERMETER_CFG_H__
#define __SETTING_POWERMETER_CFG_H__

#pragma once

#include "../../SettingBase.h"

class SettingPowermeterCfg : public SettingBase {
    public: /*types*/
        constexpr static uint8_t MaxLengthName = 8;

    public:
        SettingPowermeterCfg();
        virtual ~SettingPowermeterCfg() = default;

        const char* getKey() override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj) override;

    public:
        bool enabled;
        char name[MaxLengthName];
};

#endif /*__SETTING_POWERMETER_CFG_H__*/
