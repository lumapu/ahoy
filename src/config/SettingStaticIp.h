//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SETTINGSTATICIP_HPP__
    #define __SETTINGSTATICIP_HPP__

    #include "config/SettingBase.h"
    #include "network/NetworkConfig.h"

class SettingStaticIp : public SettingBase, public NetworkConfig::StaticIp {
    public:
        SettingStaticIp();
        virtual ~SettingStaticIp() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;
};

#endif /*__SETTINGSTATICIP_HPP__*/
