//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_ZE_GROUP_H__
#define __SETTING_ZE_GROUP_H__

#pragma once

#include "../../SettingBase.h"
#include "SettingZeroExportGroupInverter.h"

class SettingZeroExportGroup : public SettingBase {
    public: /*types*/
        constexpr static uint8_t GroupMaxInverters = 3;
        constexpr static uint8_t MaxLengthPmSrc = 100;
        constexpr static uint8_t MaxLengthPmJsonPath = 100;

        enum class BatteryCfg : uint8_t {
            none,
            invUdc,
            mqttU,
            mqttSoC
        };

    private: /*types*/
        constexpr static uint8_t MaxLengthName = 25;
        constexpr static uint8_t MaxLengthPmUser = 25;
        constexpr static uint8_t MaxLengthPmPass = 25;
        constexpr static uint8_t MaxLengthPmCred = 68;
        constexpr static uint8_t MaxLengthBattTopic = 100;

        enum class PowermeterType : uint8_t {
            None,
            Shelly,
            Tasmota,
            Mqtt,
            Hichi,
            Tibber,
            Shrdzm
        };

        enum class PowermeterTarget : uint8_t {
            Sum,
            L1,
            L2,
            L3
        };

    public:
        SettingZeroExportGroup();
        virtual ~SettingZeroExportGroup() = default;

        const char* getKey() override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj) override;

    public:
        // General
        bool enabled;
        bool sleep;
        char name[MaxLengthName];

        // Powermeter
        uint8_t pm_refresh;
        unsigned long pm_peviousTsp;
        PowermeterType pm_type;
        char pm_src[MaxLengthPmSrc];
        char pm_jsonPath[MaxLengthPmJsonPath];
        char pm_user[MaxLengthPmUser];
        char pm_pass[MaxLengthPmPass];
        char pm_cred[MaxLengthPmCred];
        PowermeterTarget pm_target;

        // Inverters
        SettingZeroExportGroupInverter inverters[GroupMaxInverters];

        // Battery
        BatteryCfg battCfg;
        char battTopic[MaxLengthBattTopic];
        float battValue;
        float battLimitOn;
        float battLimitOff;

        // Advanced
        int16_t setPoint;
        bool minimum;
        float power;
        uint8_t powerTolerance;
        uint16_t powerMax;

        unsigned long lastRun;
        unsigned long lastRefresh;
        uint16_t wait;

        bool battSwitchInit;
        bool battSwitch;

        // PID controller
        float eSum;
        float eOld;
        uint8_t Kp;
        uint8_t Ki;
        uint8_t Kd;
        float y;
};

#endif /*__SETTING_ZE_GROUP_H__*/
