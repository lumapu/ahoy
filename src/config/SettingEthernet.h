//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_ETHERNET_H__
#define __SETTING_ETHERNET_H__

#include "SettingBase.h"

#pragma once

class SettingEthernet : public SettingBase {
    private: /*types*/
        constexpr static uint8_t PinDisabled = 255;

    public:
        SettingEthernet();
        virtual ~SettingEthernet() = default;

        const char* getKey() override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj) override;

    public:
        bool enabled;
        uint8_t pinCs;
        uint8_t pinSclk;
        uint8_t pinMiso;
        uint8_t pinMosi;
        uint8_t pinIrq;
        uint8_t pinRst;

    private:
        constexpr static const char* const key = "eth";
};

#endif /*__SETTING_ETHERNET_H__*/
