//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_UTIL_STORE)

#ifndef __SETTING_STORE_H__
#define __SETTING_STORE_H__

#pragma once

#include "SettingBase.h"
#include "utils/Nvs.hpp"

class SettingNvs : public SettingBase { // NVS = non volatile storage
    public:
        SettingNvs();
        virtual ~SettingNvs() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;

    public:
        bool enabled; // enable additional store in external EEprom or internal flash
        Nvs::Mode mode;
        uint16_t size;
        uint8_t i2cAddress;
};

#endif /*__SETTING_STORE_H__*/

#endif /*ENABLE_UTIL_STORE*/