//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SETTINGCMT_HPP__
    #define __SETTINGCMT_HPP__

    #include "config/SettingBase.h"

class SettingCmt : public SettingBase {
    public:
        SettingCmt();
        virtual ~SettingCmt() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;

    public:
        bool enabled;
        uint8_t pinSclk;
        uint8_t pinSdio;
        uint8_t pinCsb;
        uint8_t pinFcsb;
        uint8_t pinIrq;
};

#endif /*__SETTINGCMT_HPP__*/
