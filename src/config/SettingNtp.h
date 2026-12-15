//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SETTINGNTP_HPP__
    #define __SETTINGNTP_HPP__

    #include "config/SettingBase.h"

class SettingNtp : public SettingBase {
    public:
        SettingNtp();
        virtual ~SettingNtp() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;

    public:
        std::string addr;
        uint16_t port;
        uint16_t interval; // in minutes
};

#endif /*__SETTINGNTP_HPP__*/
