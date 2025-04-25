//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_BATTERY)

#ifndef __PLUGIN_BATTERY_CFG_HPP__
#define __PLUGIN_BATTERY_CFG_HPP__

#include <Arduino.h>
#include <cstdint>
#include <vector>
#include <memory>
#include <functional>

class BatteryCfg {
    public: /*types*/
        constexpr static uint8_t MaxLengthName = 25;
        constexpr static uint8_t MaxLengthTopic = 100;

        enum class BatteryType_t : uint8_t {
            None = 0U
            #if defined(BAT_TYPE_HOYMILES)
            , Hoymiles = 1U
            #endif
            #if defined(BAT_TYPE_MQTT)
            , MqttU = 2U
            , MqttSoC = 3U
            #endif
        };

//        enum class BatteryStateType : uint8_t {
//            Normal = 0U,
//            Alarm = 1U
//         };

        enum class BatterySwitch_t : uint8_t {
            Off = 0U,
            Charge = 1U,
            Discharge = 2U,
        };

    public:
        BatteryCfg(uint8_t id);
        BatteryCfg(const BatteryCfg&) = delete; // copy constructor
        BatteryCfg(BatteryCfg&&) = default; // move constructor
        BatteryCfg& operator=(const BatteryCfg&) = delete; // copy assignment operator
        BatteryCfg& operator=(BatteryCfg&&) = default; // move assignment operator
        virtual ~BatteryCfg() = default;

    public:
        uint8_t id;
        uint8_t generation; // used to identify the version of the configuration

        bool enabled;
        char name[MaxLengthName];

        BatteryType_t type;
        uint8_t ivId;
        char topicSoC[MaxLengthTopic];
        char topicU[MaxLengthTopic];
        char topicP[MaxLengthTopic];
        float limitOn;
        float limitOff;

        bool state;

        float value;
        bool mainSwitch;
        bool mainSwitchInitialized;

        float SoC;
        float U;
        float P;
};

#endif /*__PLUGIN_BATTERY_CFG_HPP__*/

#endif /*PLUGIN_BATTERY*/