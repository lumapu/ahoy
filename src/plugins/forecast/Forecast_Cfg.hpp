//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __FORECAST_CFG_HPP__
#define __FORECAST_CFG_HPP__

#if defined(ENABLE_PLUGIN_FORECAST)

//#include <cstdint>
//#include <vector>
#include <memory>
//#include <functional>
#include <atomic>

class Forecast_Cfg {
    public: /*types*/
        enum class ForecastService : uint8_t {
            None = 0U
            #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_MQTT)
            , MQTT = 1U
            #endif
            #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_FORECASTSOLAR)
            , ForecastSolar = 2U
            #endif
            #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_SOLCAST)
            , Solcast = 3U
            #endif
            #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_METEOMATICS)
            , Meteomatics = 4U
            #endif
        };

        static constexpr uint32_t refreshDisabled = 0; // seconds
        static constexpr uint32_t refreshInit = 30; // seconds
        static constexpr uint32_t refreshMin = 900; // seconds
        static constexpr uint32_t refreshMax = 86400; // seconds
        static constexpr uint32_t waitTimeout = 5; // seconds

        enum class ForecastState : uint8_t {
            NONE = 0U,
            SLEEP,
            ENABLED,
            REQUEST,
            WAIT,
            OK,
            FAILED,
            ERROR
        };

    public:
        Forecast_Cfg(uint8_t id);
        Forecast_Cfg(const Forecast_Cfg&) = delete; // copy constructor
        Forecast_Cfg(Forecast_Cfg&&) = default; // move constructor
        Forecast_Cfg& operator=(const Forecast_Cfg&) = delete; // copy assignment operator
        Forecast_Cfg& operator=(Forecast_Cfg&&) = default; // move assignment operator
        virtual ~Forecast_Cfg() = default;

    public:
        uint8_t id;
        uint8_t pos;
        std::atomic<uint8_t> generation; // used to identify the version of the configuration

        bool enabled;
        std::string name;

        float kwp;
        float lat;
        float lon;
        float azi;
        float ele;

        uint32_t refresh;
        ForecastService service;
        std::string apiKey;

        ForecastState state;
        std::string url;

        uint8_t errorState;

        uint32_t lastRun;
        uint32_t wait;

};

#endif /*ENABLE_PLUGIN_FORECAST*/

#endif /*__FORECAST_CFG_HPP__*/
