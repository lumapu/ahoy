//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_ZERO_EXPORT_H__
#define __SETTING_ZERO_EXPORT_H__

#pragma once

#include "../../SettingBase.h"


class SettingZeroExport : public SettingBase {
    public:
        SettingZeroExport();
        virtual ~SettingZeroExport() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;

    public:
        bool enabled;
        bool sleep;
        // bool log_over_webserial;
        // bool log_over_mqtt;
        bool debug;
};

#endif /*__SETTING_ZERO_EXPORT_H__*/
