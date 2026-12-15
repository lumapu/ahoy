//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SETTINGWEB_HPP__
    #define __SETTINGWEB_HPP__

    #include "config/SettingBase.h"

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

#endif /*__SETTINGWEB_HPP__*/
