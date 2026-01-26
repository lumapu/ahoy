//-----------------------------------------------------------------------------
// 2025 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_LED_H__
#define __SETTING_LED_H__

#pragma once

#include "SettingBase.h"

class SettingLed : public SettingBase {
    private: /*types*/
        constexpr static uint8_t LedOff = 255;

    public:
        SettingLed();
        virtual ~SettingLed() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;

    public:
        uint8_t led[3];
        bool highActive;
        uint8_t luminance;
};

#endif /*__SETTING_LED_H__*/
