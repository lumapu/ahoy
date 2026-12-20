//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SETTINGSERIAL_HPP__
    #define __SETTINGSERIAL_HPP__

    #include "config/SettingBase.h"
    #include "utils/DebugPrint.hpp"

class SettingSerial : public SettingBase {
    public:
        SettingSerial();
        virtual ~SettingSerial() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;

    public:
        bool debug;
        bool privacyLog;
        bool printWholeTrace;
        uint16_t module_mask;
};

#endif /*__SETTINGSERIAL_HPP__*/
