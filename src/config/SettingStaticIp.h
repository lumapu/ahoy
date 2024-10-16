#ifndef __SETTING_STATIC_IP_H__
#define __SETTING_STATIC_IP_H__

#pragma once

#include "SettingBase.h"


struct StaticIp {
    uint8_t ip[4];
    uint8_t mask[4];
    uint8_t dns1[4];
    uint8_t dns2[4];
    uint8_t gateway[4];
};

class SettingStaticIp : public SettingBase, public StaticIp {
    public:
        SettingStaticIp();
        virtual ~SettingStaticIp() = default;

        const char* getKey() override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj) override;

    private:
        constexpr static const char* const key = "ip";
};

#endif /*__SETTING_STATIC_IP_H__*/
