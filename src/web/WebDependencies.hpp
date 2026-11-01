//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __WEBDEPENDENCIES_HPP__
#define __WEBDEPENDENCIES_HPP__

 class ZeroExport;
 class Powermeter;
 class Consumer;
 class Battery;
 class Forecast;
 class Cashflow;

struct WebDependencies {
    #if defined(ENABLE_PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)
            ZeroExport* zeroExport = nullptr;
    #endif

    #if defined(ENABLE_PLUGIN_POWERMETER)
            Powermeter* powermeter = nullptr;
    #endif

    #if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
            Consumer* consumer = nullptr;
    #endif

    #if defined(ENABLE_PLUGIN_BATTERY)
            Battery* battery = nullptr;
    #endif

    #if defined(ENABLE_PLUGIN_FORECAST)
            Forecast* forecast = nullptr;
    #endif

    #if defined(ENABLE_PLUGIN_CASHFLOW)
            Cashflow* cashflow = nullptr;
    #endif
};

#endif /*__WEBDEPENDENCIES_HPP__*/