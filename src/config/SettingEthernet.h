//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SETTINGETHERNET_HPP__
    #define __SETTINGETHERNET_HPP__

    #include "config/SettingBase.h"

class SettingEthernet : public SettingBase {
    public:
        SettingEthernet();
        virtual ~SettingEthernet() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;

    public:
        bool enabled;
        uint8_t pinCs;
        uint8_t pinSclk;
        uint8_t pinMiso;
        uint8_t pinMosi;
        uint8_t pinIrq;
        uint8_t pinRst;
};

#endif /*__SETTINGETHERNET_HPP__*/
