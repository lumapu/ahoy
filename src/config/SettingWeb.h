//-----------------------------------------------------------------------------
// 2025 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_WEB_H__
#define __SETTING_WEB_H__

#pragma once

#include "SettingBase.h"


class SettingWeb : public SettingBase {
    public:
        SettingWeb();
        virtual ~SettingWeb() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;

    public:
        std::string customLink;
        std::string customLinkText;
};

#endif /*__SETTING_WEB_H__*/
