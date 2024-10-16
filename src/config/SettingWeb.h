//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_WEB_H__
#define __SETTING_WEB_H__

#pragma once

#include "SettingBase.h"


class SettingWeb : public SettingBase {
    private: /*types*/
        constexpr static uint8_t MaxLinkLength = 100;
        constexpr static uint8_t MaxLinkNameLength = 33;

    public:
        SettingWeb();
        virtual ~SettingWeb() = default;

        const char* getKey() override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj) override;

    public:
        char customLink[MaxLinkLength];
        char customLinkText[MaxLinkNameLength];

    private:
        constexpr static const char* const key = "web";
};

#endif /*__SETTING_WEB_H__*/
