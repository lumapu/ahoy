//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __BATTERY_CFG_HPP__
    #define __BATTERY_CFG_HPP__

    #if defined(ENABLE_PLUGIN_BATTERY)

        #include <Arduino.h>
        #include <cstdint>
        #include <vector>
        #include <memory>
        #include <functional>

        #include "defines.h"
        #include "plugins/battery/Battery_Type.h"

class BatteryCfg {
    public: /*types*/
        constexpr static uint8_t MaxLengthName  = 25;
        constexpr static uint8_t MaxLengthTopic = 100;

    public:
        BatteryCfg(uint8_t id);
        BatteryCfg(const BatteryCfg&)            = delete;  // copy constructor
        BatteryCfg(BatteryCfg&&)                 = default; // move constructor
        BatteryCfg& operator=(const BatteryCfg&) = delete;  // copy assignment operator
        BatteryCfg& operator=(BatteryCfg&&)      = default; // move assignment operator
        virtual ~BatteryCfg()                    = default;

    public:
        uint8_t id;
        uint8_t pos;
        uint8_t generation; // used to identify the version of the configuration

        bool enabled;
        std::string name;

        Battery_Type type;
        uint8_t ivId;
        uint64_t ivSerial;
        std::string topicSoC;
        std::string topicU;
        std::string topicP;
        float limitOn;
        float limitOff;

        tristate state;

        float value;
        bool valueIsValid;

        float SoC;
        float U;
        float P;
};

    #endif /*ENABLE_PLUGIN_BATTERY*/

#endif /*__BATTERY_CFG_HPP__*/
