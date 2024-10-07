//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_NRF_H__
#define __SETTING_NRF_H__

#include "SettingBase.h"

#pragma once

class SettingNrf : public SettingBase {
    private: /*types*/
        constexpr static uint8_t PinDisabled = 255;

    public:
        SettingNrf();
        virtual ~SettingNrf() = default;

        const char* getKey() override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj) override;

    public:
        bool enabled;
        uint8_t pinSclk;
        uint8_t pinCs;
        uint8_t pinCe;
        uint8_t pinMiso;
        uint8_t pinMosi;
        uint8_t pinIrq;

    private:
        constexpr static const char* const key = "nrf";
};

#endif /*__SETTING_NRF_H__*/
