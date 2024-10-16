//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_DTU_H__
#define __SETTING_DTU_H__

#pragma once

#include "SettingBase.h"
#include "SettingInverter.h"

class SettingDtu : public SettingBase {
    private: /*types*/

    public:
        SettingDtu();
        virtual ~SettingDtu() = default;

        const char* getKey() override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj) override;

    public:
        SettingInverter iv[MAX_NUM_INVERTERS];

        uint16_t sendInterval;
        bool rstValsAtMidNight;
        bool rstValsNotAvail;
        bool rstValsCommStop;
        bool rstValsCommStart;
        bool rstIncludeMaxVals;
        bool startWithoutTime;
        bool readGrid;

    private:
        constexpr static const char* const key = "dtu";
};

#endif /*__SETTING_DTU_H__*/
