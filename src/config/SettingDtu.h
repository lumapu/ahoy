//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_DTU_H__
#define __SETTING_DTU_H__

#pragma once

#include "SettingBase.h"

class SettingDtu : public SettingBase {
    private: /*types*/

    public:
        SettingDtu();
        virtual ~SettingDtu() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj) override;

    public:
        uint16_t sendInterval;
        bool rstValsAtMidNight;
        bool rstValsNotAvail;
        bool rstValsCommStop;
        bool rstValsCommStart;
        bool rstIncludeMaxVals;
        bool readGrid;
        bool showAlarm223;
};

#endif /*__SETTING_DTU_H__*/
