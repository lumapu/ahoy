//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __FORECAST_TYPE_HPP__
    #define __FORECAST_TYPE_HPP__

    #if defined(ENABLE_PLUGIN_FORECAST)

enum class Forecast_Service : uint8_t {
    None = 0U
        #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_MQTT)
    ,
    MQTT = 1U
        #endif
        #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_FORECASTSOLAR)
    ,
    ForecastSolar = 2U
        #endif
        #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_SOLCAST)
    ,
    Solcast = 3U
        #endif
        #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_METEOMATICS)
    ,
    Meteomatics = 4U
        #endif
};

    #endif /*ENABLE_PLUGIN_FORECAST*/

#endif /*__FORECAST_TYPE_HPP__*/
