//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __FORECAST_HPP__
    #define __FORECAST_HPP__

    #if defined(ENABLE_PLUGIN_FORECAST)

        // #include <vector>
        // #include <memory>
        // #include <functional>
        #include <array>
        #include <map>

        #include "core/Component.hpp"

        #include "plugins/forecast/Forecast_Type.hpp"
        #include "plugins/forecast/Forecast_Cfg.hpp"

        #include "config/plugins/forecast/SettingForecast.h"

        #if defined(ENABLE_MQTT)
            #include "publisher/mqtt/PubMqtt.hpp"
            #include "utils/mqttHelper.h"
        #endif

        #include "utils/ConfigRegistry.hpp"
        #include "utils/HttpClient/HttpClientQueue.hpp"
        // #include "plugins/JsonHelper.hpp"

        // using namespace jsonHelper;
        #if defined(ENABLE_MQTT)
using namespace mqttHelper;
        #endif

class Forecast : public Component, public ConfigRegistry<Forecast_Cfg> {
    public: /* types */
        using NewDataCb                                = std::function<void(void)>;
        static constexpr uint32_t DeferedDeleteTimeout = 10 * 1000; // milliseconds

        enum class ForecastField : uint8_t { Hourly };

    private: /* types */
        static constexpr uint16_t HttpCodeOk              = 200;
        static constexpr uint16_t HttpCodeTooManyRequests = 429;

    public:
        Forecast(IApp* app, HmSystem* sys, std::shared_ptr<HttpClientQueue> httpQueue, NewDataCb newDataCb = nullptr);
        virtual ~Forecast() = default;

        #if defined(ENABLE_MQTT)
        void setup(SettingForecast* cfg, const std::string mqttBaseTopic, bool mqttSendDataAsJSON, PubMqtt* mqtt);
        #else
        void setup(SettingForecast* cfg);
        #endif
        uint32_t loop();
        #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_MQTT)
        void loop_Type_Mqtt(Forecast_Cfg& cfg, uint8_t cfgId, uint8_t cfgGeneration);
        #endif /* defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_MQTT) */
        #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_FORECASTSOLAR)
        void loop_Type_ForecastSolar(Forecast_Cfg& cfg, uint8_t cfgId, uint8_t cfgGeneration);
        #endif /* defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_FORECASTSOLAR) */
        #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_SOLCAST)
        void loop_Type_Solcast(Forecast_Cfg& cfg, uint8_t cfgId, uint8_t cfgGeneration);
        #endif /* defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_SOLCAST) */
        #if defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_METEOMATICS)
        void loop_Type_Meteomatics(Forecast_Cfg& cfg, uint8_t cfgId, uint8_t cfgGeneration);
        #endif /* defined(ENABLE_PLUGIN_FORECAST_ENABLE_TYPE_METEOMATICS) */

        void onNetworkConnectionChanged(bool connected);
        #if defined(ENABLE_MQTT)
        bool onMqttMessage(const std::string& topic, const std::string& payload);
        #endif /*ENABLE_MQTT*/

    private:
        IApp* app;
        HmSystem* sys;

        SettingForecast* cfg;

        #if defined(ENABLE_MQTT)
        std::string mqttTopic;
        //            bool mqttSendData;
        //            bool mqttSendDataAsJSON;
        PubMqtt* mqtt;
        #endif /*ENABLE_MQTT*/

        bool isInitialized;

        uint32_t lastRun;

        std::shared_ptr<HttpClientQueue> httpQueue;

        bool newData;
        NewDataCb newDataCb;

    private:
        std::vector<std::unique_ptr<Forecast_Cfg>> cfgs;
        std::queue<std::pair<Forecast_Cfg*, uint32_t>> deferredCfgDeletes;
        //        std::map<std::string, float> sumConsum;
        //        std::map<std::string, float> sumDeliver;

        //        std::array<char, 1000> val;
        //        std::string txTopic;
        //        std::string txPayload;

        bool networkConnected;
};

    #endif /*ENABLE_PLUGIN_FORECAST*/

#endif /*__FORECAST_HPP__*/
