//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SETTINGNRF_HPP__
    #define __SETTINGNRF_HPP__

    #include "config/SettingBase.h"

class SettingNrf : public SettingBase {
    public:
        SettingNrf();
        virtual ~SettingNrf() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;

    public:
        bool enabled;
        uint8_t pinCs;
        uint8_t pinCe;
        uint8_t pinSclk;
        uint8_t pinMiso;
        uint8_t pinMosi;
        uint8_t pinIrq;
};

#endif /*__SETTINGNRF_HPP__*/
