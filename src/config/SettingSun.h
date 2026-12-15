//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SETTINGSUN_HPP__
    #define __SETTINGSUN_HPP__

    #include "config/SettingBase.h"

class SettingSun : public SettingBase {
    private: /*types*/
        constexpr static float LatMidGermany  = 51.1f;
        constexpr static float LongMidGermany = 10.5f;

    public:
        SettingSun();
        virtual ~SettingSun() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;

    public:
        float lat;
        float lon;
        int16_t offsetSecMorning;
        int16_t offsetSecEvening;
};

#endif /*__SETTINGSUN_HPP__*/
