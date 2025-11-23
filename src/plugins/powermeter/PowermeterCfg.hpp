//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_POWERMETER)

#ifndef __PLUGIN_POWERMETER_CFG_HPP__
#define __PLUGIN_POWERMETER_CFG_HPP__

#include <cstdint>
#include <vector>
#include <memory>
#include <functional>
#include <atomic>

class PowermeterCfg {
    public: /*types*/
        constexpr static uint8_t MaxLengthName = 25;
        constexpr static uint8_t MaxLengthUrl = 100;
        constexpr static uint8_t MaxLengthUser = 25;
        constexpr static uint8_t MaxLengthPass = 25;
        constexpr static uint8_t MaxLengthCred = 64 + 1;    // Ein vollständiger SHA256-Hash ist 64 Zeichen lang, also muss MaxLengthCred mindestens 65 Zeichen sein (inkl. \0).
        constexpr static uint8_t MaxLengthJsonPath = 100;
        constexpr static uint8_t powerBufferMax = 5;

        typedef enum {
            NONE = 0U,
            ENABLED,
//            SHELLY,
//            SHELLY_CREATEREQUEST,
//            SHELLY_WAITFORRESPONSE,
//            SHELLY_RESPONSETIMEOUT,
//            TASMOTA,
//            MQTT,
//            TIBBER,
//            TIBBER_CREATEREQUEST,
//            TIBBER_WAITFORRESPONSE,
//            TIBBER_RESPONSETIMEOUT,
//            SHRDZM_SEND_REQUEST,
//            SHRDZM_WAIT_RESPONSE,
            SEND_REQUEST,
            WAIT_FOR_RESPONSE,
            OK,
            FAILED,
            ERROR
        } state_t;

        enum class PowermeterType : uint8_t {
            None = 0U
            #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY)
            , Shelly = 1U
            #endif
            #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA)
            , Tasmota = 2U
            #endif
            #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_MQTT)
            , Mqtt = 3U
            #endif
            #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_HICHI)
            , Hichi = 4U
            #endif
            #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER)
            , Tibber = 5U
            #endif
            #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHRDZM)
            , Shrdzm = 6U
            #endif
        };

        enum class TargetType : uint8_t {
            Sum = 0U,
            L1 = 1U,
            L2 = 2U,
            L3 = 3U,
            Unkown
         };

         enum class GetPowerType : uint8_t {
            GetPower = 0U,
            GetPowerMin = 1U,
            GetPowerMax = 2U,
            GetPowerAvg = 3U
         };

    public:
        PowermeterCfg(uint8_t id);
        PowermeterCfg(const PowermeterCfg&) = delete; // copy constructor
        PowermeterCfg(PowermeterCfg&&) = default; // move constructor
        PowermeterCfg& operator=(const PowermeterCfg&) = delete; // copy assignment operator
        PowermeterCfg& operator=(PowermeterCfg&&) = default; // move assignment operator
        virtual ~PowermeterCfg() = default;

        void setPower(int16_t power = 0, TargetType target = TargetType::Sum);
        int16_t getPower(TargetType target = TargetType::Sum);
        int16_t getPowerMin(TargetType target = TargetType::Sum);
        int16_t getPowerAvg(TargetType target = TargetType::Sum);
        int16_t getPowerMax(TargetType target = TargetType::Sum);

    public:
        uint8_t id;
        std::atomic<uint8_t> generation; // used to identify the version of the configuration

        bool enabled;
        std::string name;

        state_t state;
        uint8_t errorState;

        PowermeterType type;
        uint8_t refresh;
        uint32_t previousTsp;
        uint8_t wait;

        std::string url;

        std::string user;
        std::string pass;
        std::string cred;

        std::string jsonPathPowerSum;
        std::string jsonPathPowerL1;
        std::string jsonPathPowerL2;
        std::string jsonPathPowerL3;
        std::string jsonPathConsum;
        std::string jsonPathDeliver;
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

#endif /* __PLUGIN_POWERMETER_CFG_HPP__ */

#endif /* ENABLE_PLUGIN_POWERMETER */