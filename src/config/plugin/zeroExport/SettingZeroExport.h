//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_ZERO_EXPORT_H__
#define __SETTING_ZERO_EXPORT_H__

#pragma once

#include "../../SettingBase.h"
#include "SettingZeroExportGroup.h"

class SettingZeroExport : public SettingBase {
    public: /*types*/
        constexpr static uint8_t MaxGroupCnt = 8;

    public:
        SettingZeroExport();
        virtual ~SettingZeroExport() = default;

        const char* getKey() override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj) override;

    public:
        bool enabled;
        bool sleep;
        bool log_over_webserial;
        bool log_over_mqtt;
        bool debug;
        SettingZeroExportGroup groups[MaxGroupCnt];
};

#endif /*__SETTING_ZERO_EXPORT_H__*/
