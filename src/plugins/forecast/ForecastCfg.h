//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_FORECAST)

#ifndef __ENABLE_PLUGIN_FORECAST_CFG_HPP__
#define __ENABLE_PLUGIN_FORECAST_CFG_HPP__

//#include <cstdint>
//#include <vector>
#include <memory>
//#include <functional>
#include <atomic>

class ForecastCfg {
    public: /*types*/
        enum class ForecastState : uint8_t {
            NONE = 0U,
            ENABLED,
            SEND_REQUEST,
            WAIT_FOR_RESPONSE,
            OK,
            FAILED,
            ERROR
        };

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

    public:
        ForecastCfg(uint8_t id);
        ForecastCfg(const ForecastCfg&) = delete; // copy constructor
        ForecastCfg(ForecastCfg&&) = default; // move constructor
        ForecastCfg& operator=(const ForecastCfg&) = delete; // copy assignment operator
        ForecastCfg& operator=(ForecastCfg&&) = default; // move assignment operator
        virtual ~ForecastCfg() = default;

    public:
        uint8_t id;
        std::atomic<uint8_t> generation; // used to identify the version of the configuration

        ForecastState state;
        uint8_t errorState;

        bool enabled;
        std::string name;

        float kwp;
        float lat;
        float lon;
        float dec;
        float alt;

        ForecastService service;
        std::string apiKey;

        uint8_t refresh;
        uint32_t previousTsp;
        uint8_t wait;

};

#endif /*__ENABLE_PLUGIN_FORECAST_CFG_HPP__*/

#endif /*ENABLE_PLUGIN_FORECAST*/