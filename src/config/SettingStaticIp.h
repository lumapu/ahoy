#ifndef __SETTING_STATIC_IP_H__
#define __SETTING_STATIC_IP_H__

#pragma once

#include "SettingBase.h"
#include "../network/NetworkConfig.h"

class SettingStaticIp : public SettingBase, public NetworkConfig::StaticIp {
    public:
        SettingStaticIp();
        virtual ~SettingStaticIp() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;
};

#endif /*__SETTING_STATIC_IP_H__*/
