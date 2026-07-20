//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_DTU_H__
#define __SETTING_DTU_H__

#pragma once

#include "SettingBase.h"

class SettingDtu : public SettingBase {
    public:	
        static constexpr uint8_t MaxAlarmFilterCodes = 16;

    public:
        SettingDtu();
        virtual ~SettingDtu() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;

    public:
        uint16_t sendInterval;
        uint8_t resetTimeHour;
        uint8_t resetTimeMinute;
        bool readGrid;
        bool alarmFilterEnabled;
        uint16_t alarmFilterCodes[MaxAlarmFilterCodes];
        uint8_t alarmFilterCount;
};

#endif /*__SETTING_DTU_H__*/
