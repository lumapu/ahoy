//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_POWERMETER)

#ifndef __PLUGIN_POWERMETER_CFG_HPP__
#define __PLUGIN_POWERMETER_CFG_HPP__

#include <cstdint>
#include <vector>
#include <memory>
#include <functional>

class PowermeterCfg {
    public: /*types*/
        constexpr static uint8_t MaxLengthName = 25;
        constexpr static uint8_t MaxLengthUrl = 100;
        constexpr static uint8_t MaxLengthUser = 25;
        constexpr static uint8_t MaxLengthPass = 25;
        constexpr static uint8_t MaxLengthCred = 64 + 1;    // Ein vollständiger SHA256-Hash ist 64 Zeichen lang, also muss MaxLengthCred mindestens 65 Zeichen sein (inkl. \0).
        constexpr static uint8_t MaxLengthJsonPath = 100;
        constexpr static uint8_t powerBufferMax = 5;

        enum class PowermeterType : uint8_t {
            None = 0U
            #if defined(PM_TYPE_SHELLY)
            , Shelly = 1U
            #endif
            #if defined(PM_TYPE_TASMOTA)
            , Tasmota = 2U
            #endif
            #if defined(PM_TYPE_MQTT)
            , Mqtt = 3U
            #endif
            #if defined(PM_TYPE_HICHI)
            , Hichi = 4U
            #endif
            #if defined(PM_TYPE_TIBBER)
            , Tibber = 5U
            #endif
            #if defined(PM_TYPE_SHRDZM)
            , Shrdzm = 6U
            #endif
        };

    public:
        PowermeterCfg(uint8_t id);
        virtual ~PowermeterCfg() = default;

        void setPower(int16_t power = 0, uint8_t target = 0);
        int16_t getPower(uint8_t target = 0);
        int16_t getPowerMin(uint8_t target = 0);
        int16_t getPowerAvg(uint8_t target = 0);
        int16_t getPowerMax(uint8_t target = 0);

    public:
        uint8_t id;

        bool enabled;
        char name[MaxLengthName];

        PowermeterType type;
        uint8_t refresh;
        uint32_t previousTsp;

        char url[MaxLengthUrl];

        char user[MaxLengthUser];
        char pass[MaxLengthPass];
        char cred[MaxLengthCred];

        char jsonPathPowerSum[MaxLengthJsonPath];
        char jsonPathPowerL1[MaxLengthJsonPath];
        char jsonPathPowerL2[MaxLengthJsonPath];
        char jsonPathPowerL3[MaxLengthJsonPath];
        char jsonPathConsum[MaxLengthJsonPath];
        char jsonPathDeliver[MaxLengthJsonPath];
//        PowermeterTarget pm_target;
        float powerSum;
        float powerL1;
        float powerL2;
        float powerL3;
        uint8_t powerNew;
        float consum;
        float deliver;

        int16_t powerBuffer[4][powerBufferMax];
        uint8_t powerBufferPos[4];

        uint8_t error;
};

#endif /*__PLUGIN_POWERMETER_CFG_HPP__*/

#endif /*PLUGIN_POWERMETER*/