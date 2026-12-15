//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SETTINGLED_HPP__
    #define __SETTINGLED_HPP__

    #include "config/SettingBase.h"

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

#endif /*__SETTINGLED_HPP__*/
