//-----------------------------------------------------------------------------
// 2025 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_SERIAL_H__
#define __SETTING_SERIAL_H__

#pragma once

#include "SettingBase.h"
#include "../utils/DebugPrint.hpp"

class SettingSerial : public SettingBase {
    public:
        SettingSerial();
        virtual ~SettingSerial() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;

    public:
        bool showIv;
        bool debug;
        bool privacyLog;
        bool printWholeTrace;
        bool log2mqtt;
        DebugPrint::Function functionFilter;

        bool syslogEnabled;
        uint8_t syslogIp[4];
        uint16_t syslogPort;
};

#endif /*__SETTING_SERIAL_H__*/
