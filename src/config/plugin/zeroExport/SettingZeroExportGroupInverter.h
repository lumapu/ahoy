//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_ZE_GROUP_INVERTER_H__
#define __SETTING_ZE_GROUP_INVERTER_H__

#pragma once

#include "../../SettingBase.h"

class SettingZeroExportGroupInverter : public SettingBase {
    public: /* types */
        enum class Action : uint8_t {
            doNone = 0,
            doRestart,
            doTurnOn,
            doTurnOff,
            doActivePowerContr
        };

    public:
        SettingZeroExportGroupInverter();
        virtual ~SettingZeroExportGroupInverter() = default;

        const char* getKey() override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj) override;

    public:
        bool enabled;
        int8_t id;
        uint16_t powerMin;
        uint16_t powerMax;
        bool turnOff;

        Action action;
        int8_t actionTimer;
        uint32_t actionTimestamp;
        uint16_t power;
        uint16_t MaxPower;
        int32_t limit;
        int32_t limitNew;
        uint8_t waitAck;

        float dcVoltage;
};

#endif /*__SETTING_ZE_GROUP_INVERTER_H__*/
