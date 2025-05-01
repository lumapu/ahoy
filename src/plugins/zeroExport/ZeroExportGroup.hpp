//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_ZEROEXPORT)

#ifndef __ZEROEXPORT_GROUP_H__
#define __ZEROEXPORT_GROUP_H__

#include <cstdint>
#include <vector>
#include <memory>
#include <functional>

#include "ZeroExportGroupInverter.hpp"

class ZeroExportGroup {
    public: /*types*/
        constexpr static uint8_t MaxLengthPmSrc = 100;
        constexpr static uint8_t MaxLengthPmJsonPath = 100;

//        enum class BatteryCfg : uint8_t {
//            none,
//            invUdc,
//            mqttU,
//            mqttSoC
//        };

    public: /*types*/
        constexpr static uint8_t MaxLengthName = 25;
//        constexpr static uint8_t MaxLengthPmUser = 25;
//        constexpr static uint8_t MaxLengthPmPass = 25;
//        constexpr static uint8_t MaxLengthPmCred = 68;
//        constexpr static uint8_t MaxLengthBattTopic = 100;

        constexpr static uint8_t PowerMeterBufferLength = 5;

//        enum class PowermeterType : uint8_t {
//            None,
//            Shelly,
//            Tasmota,
//            Mqtt,
//            Hichi,
//            Tibber,
//            Shrdzm
//        };

        enum class PowermeterTarget : uint8_t {
            Sum,
            L1,
            L2,
            L3
        };

    public:
        ZeroExportGroup(uint8_t id);
        virtual ~ZeroExportGroup() = default;

        uint8_t getNumberOfInverters();
        ZeroExportGroupInverter* addInverter(uint8_t id);
        bool removeInverter(ZeroExportGroupInverter* inv);
        void clearInverters();
        ZeroExportGroupInverter* findInverterById(uint8_t id);
        void loopThroughInverters(std::function<bool(ZeroExportGroupInverter* iv)> cb);

    public:
        // json stored settings
        // General
        uint8_t id;
        bool enabled;
        char name[MaxLengthName];

        // Powermeter
        uint8_t pmId;
//        uint8_t pm_refresh;
//        PowermeterType pm_type;
//        char pm_src[MaxLengthPmSrc];
//        char pm_jsonPath[MaxLengthPmJsonPath];
//        char pm_user[MaxLengthPmUser];
//        char pm_pass[MaxLengthPmPass];
//        char pm_cred[MaxLengthPmCred];
        PowermeterTarget pmTarget;

        // Battery
        bool battEnabled;
        uint8_t battId;
//        BatteryCfg battCfg;
//        char battTopic[MaxLengthBattTopic];
//        float battLimitOn;
//        float battLimitOff;

        // Advanced
        int16_t setPoint;
        bool minimum;
        uint8_t powerTolerance;
        uint16_t powerMax;

        // PID controller
        uint8_t Kp;
        uint8_t Ki;
        uint8_t Kd;

    public:
        // runtime members
        bool sleep;
        uint32_t pm_peviousTsp;
        int16_t RegelabweichungSum;
        int16_t RegelabweichungL1;
        int16_t RegelabweichungL2;
        int16_t RegelabweichungL3;
        float powerSum;
        float powerL1;
        float powerL2;
        float powerL3;
        uint32_t lastRun;
        uint32_t lastRefresh;
        uint16_t wait;

//        float battValue;
//        bool battSwitchInit;
        bool mainSwitch;

        float eSum;
        float eOld;
        float y;


        float powerMeterBuffer[PowerMeterBufferLength];
        uint8_t powerMeterBufferPos;

    private:
        std::vector<std::unique_ptr<ZeroExportGroupInverter>> inverters;

};

#endif /*__ZEROEXPORT_GROUP_H__*/

#endif /*PLUGIN_ZEROEXPORT*/