//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_POWERMETER)

#ifndef __SETTING_PLUGIN_POWERMETER_CFG_H__
#define __SETTING_PLUGIN_POWERMETER_CFG_H__

#pragma once

#include "../../SettingBase.h"

#include "../../../plugins/powermeter/powermeter.hpp"
#include "../../../plugins/powermeter/powermeterCfg.hpp"

class SettingPowermeterCfg : public SettingBase {
    public:
        SettingPowermeterCfg();
        virtual ~SettingPowermeterCfg() = default;

        const char* getKey() override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj) override;

    public:
        bool enabled;
        char name[powermeterCfg::MaxLengthName];
        uint8_t type;
        char url[powermeterCfg::MaxLengthUrl];
        char user[powermeterCfg::MaxLengthUser];
        char pass[powermeterCfg::MaxLengthPass];
        char cred[powermeterCfg::MaxLengthCred];
        char jsonpath[powermeterCfg::MaxLengthJsonpath];
};

#endif /*__SETTING_PLUGIN_POWERMETER_CFG_H__*/

#endif /* #if defined(PLUGIN_POWERMETER) */