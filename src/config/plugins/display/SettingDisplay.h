//-----------------------------------------------------------------------------
// 2025 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_DISPLAY_H__
#define __SETTING_DISPLAY_H__

#pragma once

#if defined(ENABLE_PLUGIN_DISPLAY)

#include "./../../SettingBase.h"

class SettingDisplay : public SettingBase {
    private: /*types*/
        constexpr static uint8_t PinDisabled = 255;

    public:
        SettingDisplay();
        virtual ~SettingDisplay() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;

    public:
        uint8_t type;
        bool pwrSaveAtIvOffline;
        uint8_t screenSaver;
        uint8_t graph_ratio;
        uint8_t graph_size;
        uint8_t rot;
        //uint16_t wakeUp;
        //uint16_t sleepAt;
        uint8_t contrast;
        uint8_t disp_data;
        uint8_t disp_clk;
        uint8_t disp_cs;
        uint8_t disp_reset;
        uint8_t disp_busy;
        uint8_t disp_dc;
        uint8_t pirPin;
};

#endif /*ENABLE_PLUGIN_DISPLAY*/

#endif /*__SETTING_DISPLAY_H__*/
