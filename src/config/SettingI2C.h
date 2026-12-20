//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SETTINGI2C_HPP__
    #define __SETTINGI2C_HPP__

    #if defined(ENABLE_UTIL_I2C)

        #include "config/SettingBase.h"

class SettingI2C : public SettingBase {
    private: /*types*/
        constexpr static uint8_t PinDisabled = 255;

    public:
        SettingI2C();
        virtual ~SettingI2C() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;

    public:
        bool enabled;
        uint8_t pinSDA;
        uint8_t pinSCL;
        uint32_t freq;
};

    #endif /*ENABLE_UTIL_I2C*/

#endif /*__SETTINGI2C_HPP__*/
