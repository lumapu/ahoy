//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_INVERTER_H__
#define __SETTING_INVERTER_H__

#pragma once

#include "SettingBase.h"
#include "../defines.h" // serial_u

class SettingInverter : public SettingBase {
    private: /*types*/
        constexpr static uint8_t MaxNameLength = 16;

    public:
        SettingInverter();
        virtual ~SettingInverter() = default;

        const char* getKey() override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj) override;

    public:
        bool enabled;
        char name[MaxNameLength];
        serial_u serial;
        uint16_t chMaxPwr[6];
        double yieldCor[6];  // YieldTotal correction value
        char chName[6][MaxNameLength];
        uint8_t frequency;
        uint8_t powerLevel;
        bool disNightCom;  // disable night communication

    private:
        constexpr static const char* const key = "iv";
};

#endif /*__SETTING_INVERTER_H__*/
