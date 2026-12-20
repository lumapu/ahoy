//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __CONSUMERCFG_HPP__
    #define __CONSUMERCFG_HPP__

    #if defined(ENABLE_PLUGIN_CONSUMER)

        #include <cstdint>
        #include <vector>
        #include <memory>
        #include <functional>
        #include <atomic>

class ConsumerCfg {
    public: /*types*/
        constexpr static uint8_t MaxLengthName     = 25;
        constexpr static uint8_t MaxLengthUrl      = 100;
        constexpr static uint8_t MaxLengthUser     = 25;
        constexpr static uint8_t MaxLengthPass     = 25;
        constexpr static uint8_t MaxLengthCred     = 64;
        constexpr static uint8_t MaxLengthJsonpath = 100;

        enum class targetType : uint8_t { Sum = 0U, L1 = 1U, L2 = 2U, L3 = 3U };

        enum class consumerType : uint8_t {
            None = 0U
            //            #if defined(ENABLE_PLUGIN_CONSUMER_TYPE_SHELLY)
            ,
            Shelly = 1U
            //            #endif
            //            #if defined(CON_TYPE_TASMOTA)
            ,
            Tasmota = 2U
            //            #endif
            //            #if defined(CON_TYPE_MQTT)
            ,
            Mqtt = 3U
            //            #endif
            //            #if defined(ZEROEXPORT_POWERMETER_HICHI)
            //            , Hichi = 4U
            //            #endif
            //            #if defined(ZEROEXPORT_POWERMETER_TIBBER)
            //            , Tibber = 5U
            //            #endif
            //            #if defined(ZEROEXPORT_POWERMETER_SHRDZM)
            //            , Shrdzm = 6U
            //            #endif
        };

    public:
        ConsumerCfg(uint8_t id);
        virtual ~ConsumerCfg() = default;

    public:
        uint8_t id;
        uint8_t pos;
        std::atomic<uint8_t> generation; // used to identify the version of the configuration

        // General
        bool enabled;
        std::string name;
        // Powermeter
        uint8_t pmId;
        targetType pmTarget;
        // Properties
        consumerType type;
        uint8_t refresh;
        // Properties State
        std::string urlState;
        std::string jsonPathState;
        std::string jsonPathPercent;
        std::string jsonPathPower;
        // Properties Get
        std::string urlSet;
        std::string varState;
        std::string varPercent;
        // var General
        uint8_t error;
        // var Properties
        // var Properties State
        float power;
        // var Properties Set

        // uint8_t powermeterId;

        bool costEnabled;
        float costMin;
        float costMax;

        uint32_t istwertTsp;
        uint8_t istwertValue;

        // char url[MaxLengthUrl];

        uint32_t sollwertTsp;
        uint8_t sollwertValue;

        // char sollwertUrl[MaxLengthUrl];

        uint32_t previousTsp;
        //        char user[MaxLengthUser];
        //        char pass[MaxLengthPass];
        //        char cred[MaxLengthCred];
        //        char jsonpath[MaxLengthJsonpath];
        //        consumerTarget con_target;
};

    #endif /*ENABLE_PLUGIN_CONSUMER*/

#endif /*__CONSUMERCFG_HPP__*/
