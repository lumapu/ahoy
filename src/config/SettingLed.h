//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_LED_H__
#define __SETTING_LED_H__

#include "SettingBase.h"

#pragma once

class SettingLed : public SettingBase {
    private: /*types*/
        constexpr static uint8_t LedOff = 255;

    public:
        SettingLed();
        virtual ~SettingLed() = default;

        const char* getKey() override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj) override;

    public:
        uint8_t led[3];
        bool highActive;
        uint8_t luminance;

    private:
        constexpr static const char* const key = "led";
};

#endif /*__SETTING_LED_H__*/
