//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_SERIAL_H__
#define __SETTING_SERIAL_H__

#pragma once

#include "SettingBase.h"
#include "../utils/DebugPrint.hpp"

class SettingSerial : public SettingBase {
    private: /*types*/
        constexpr static float LatMidGermany = 51.1;
        constexpr static float LongMidGermany = 10.5;

    public:
        SettingSerial();
        virtual ~SettingSerial() = default;

        const char* getKey() override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj) override;

    public:
        bool showIv;
        bool debug;
        bool privacyLog;
        bool printWholeTrace;
        bool log2mqtt;
        DebugPrint::Function functionFilter;
};

#endif /*__SETTING_SERIAL_H__*/
