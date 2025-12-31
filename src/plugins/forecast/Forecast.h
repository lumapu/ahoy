//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_FORECAST)

#ifndef __ENABLE_PLUGIN_FORECAST_HPP__
#define __ENABLE_PLUGIN_FORECAST_HPP__

//#include <vector>
//#include <memory>
//#include <functional>
#include <array>
#include <map>

#include "../../core/Component.hpp"

#include "ForecastCfg.h"

#include "../../config/plugin/forecast/SettingForecast.h"

#if defined(ENABLE_MQTT)
//    #include "../../utils/mqttHelper.h"
    #include "../../publisher/mqtt/PubMqtt.hpp"
#endif

#include "../../utils/ConfigRegistry.hpp"
#include "../../utils/HttpClient/HttpClientQueue.hpp"
//#include "../JsonHelper.hpp"

//using namespace jsonHelper;

class Forecast : public Component, public ConfigRegistry<ForecastCfg> {
    public: /* types */
        using NewDataCb = std::function<void(void)>;
        static constexpr uint32_t DeferedDeleteTimeout = 10 * 1000; // milliseconds

    private: /* types */
        static constexpr uint8_t noWaitTime = 0; // seconds
        static constexpr uint8_t minWaitTime = 2; // seconds
        static constexpr uint8_t maxWaitTime = 60; // seconds
        static constexpr uint16_t HttpCodeOk = 200;

    public:
        Forecast(IApp *app, HmSystem *sys, HttpClientQueue* httpQueue, NewDataCb newDataCb = nullptr);
        virtual ~Forecast() = default;

        #if defined(ENABLE_MQTT)
            void setup(SettingForecast *cfg, const std::string mqttBaseTopic, bool mqttSendDataAsJSON, PubMqtt *mqtt);
        #else
            void setup(SettingForecast *cfg);
        #endif
        void loop();
        #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_MQTT)
            void loop_Type_Mqtt(ForecastCfg& cfg, uint8_t cfgId, uint8_t cfgGeneration);
        #endif /* defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_MQTT) */
        #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_FORECASTSOLAR)
            void loop_Type_ForecastSolar(ForecastCfg& cfg, uint8_t cfgId, uint8_t cfgGeneration);
        #endif /* defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_FORECASTSOLAR) */
        #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_SOLCAST)
            void loop_Type_Solcast(ForecastCfg& cfg, uint8_t cfgId, uint8_t cfgGeneration);
        #endif /* defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_SOLCAST) */
        #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_METEOMATICS)
            void loop_Type_Meteomatics(ForecastCfg& cfg, uint8_t cfgId, uint8_t cfgGeneration);
        #endif /* defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_METEOMATICS) */

        void onNetworkConnectionChanged(bool connected);
        #if defined(ENABLE_MQTT)
            bool onMqttMessage(const std::string& topic, const std::string& payload);
        #endif /*ENABLE_MQTT*/

    private:
        IApp *app;
        HmSystem *sys;

        SettingForecast *cfg;

        #if defined(ENABLE_MQTT)
//            std::string mqttTopic;
//            bool mqttSendData;
//            bool mqttSendDataAsJSON;
            PubMqtt *mqtt;
        #endif /*ENABLE_MQTT*/

        bool isInitialized;

        uint32_t previousTsp;

//        HttpClientHelper* httpHelper;

        bool newData;
        NewDataCb newDataCb;

    private:
        std::vector<std::unique_ptr<ForecastCfg>> cfgs;
        std::queue<std::pair<ForecastCfg*, uint32_t>> deferredCfgDeletes;
        std::map<std::string, float> sumConsum;
        std::map<std::string, float> sumDeliver;

//        std::array<char, 1000> val;
//        std::string txTopic;
//        std::string txPayload;

        bool networkConnected;

};

#endif /*__ENABLE_PLUGIN_FORECAST_HPP__*/

#endif /*#if defined(ENABLE_PLUGIN_FORECAST)*/