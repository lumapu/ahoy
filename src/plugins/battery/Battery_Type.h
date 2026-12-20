//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __BATTERY_TYPE_HPP__
    #define __BATTERY_TYPE_HPP__

    #if defined(ENABLE_PLUGIN_BATTERY)

        #include <cstdint>

// if idizies are updated, keep in mind to update setup.html as well
enum class Battery_DataField : uint8_t {
    None = 0,
    Hoymiles,
    MqttU,
    MqttSoC,
    // All = 0xFF
};

enum class Battery_State : uint8_t { None = 0, Off, On };

enum class Battery_Type : uint8_t {
    None = 0U
        #if defined(ENABLE_PLUGIN_BATTERY_TYPE_HOYMILES)
    ,
    Hoymiles = 1U
        #endif
        #if defined(ENABLE_PLUGIN_BATTERY_TYPE_MQTT)
    ,
    MqttU   = 2U,
    MqttSoC = 3U
        #endif
};

    #endif /*ENABLE_PLUGIN_BATTERY*/

#endif /*__BATTERY_TYPE_HPP__*/
