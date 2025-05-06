//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(UTIL_STORE)

#ifndef __SETTING_STORE_H__
#define __SETTING_STORE_H__

#pragma once

#include "SettingBase.h"
#include "utils/store.h"

class SettingStore : public SettingBase {
    private: /*types*/
//        constexpr static uint8_t PinDisabled = 255;

    public:
        SettingStore();
        virtual ~SettingStore() = default;

        const char* getKey() override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj) override;

    public:
        bool enabled;
        STORE::store_mode_t mode;
        uint16_t size;
        uint8_t i2cAddress;
};

#endif /*__SETTING_STORE_H__*/

#endif /*UTIL_STORE*/