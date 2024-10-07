//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_CMT_H__
#define __SETTING_CMT_H__

#include "SettingBase.h"

#pragma once

class SettingCmt : public SettingBase {
    private: /*types*/
        constexpr static uint8_t PinDisabled = 255;

    public:
        SettingCmt();
        virtual ~SettingCmt() = default;

        const char* getKey() override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj) override;

    public:
        bool enabled;
        uint8_t pinSclk;
        uint8_t pinSdio;
        uint8_t pinCsb;
        uint8_t pinFcsb;
        uint8_t pinIrq;

    private:
        constexpr static const char* const key = "cmt";
};

#endif /*__SETTING_CMT_H__*/
