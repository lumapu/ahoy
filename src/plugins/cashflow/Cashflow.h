//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __CASHFLOW_HPP__
    #define __CASHFLOW_HPP__

    #if defined(ENABLE_PLUGIN_CASHFLOW)

        // #include <vector>
        // #include <memory>
        // #include <functional>
        #include <array>
        #include <map>

        #include "core/Component.hpp"

        #include "CashflowCfg.h"

        #include "config/plugins/cashflow/SettingCashflow.h"

        #if defined(ENABLE_MQTT)
        //    #include "utils/mqttHelper.h"
            #include "publisher/mqtt/PubMqtt.hpp"
        #endif

        #include "utils/ConfigRegistry.hpp"
        #include "utils/HttpClient/HttpClientQueue.hpp"
// #include "plugins/JsonHelper.hpp"

// using namespace jsonHelper;

class Cashflow : public Component, public ConfigRegistry<CashflowCfg> {
    public: /* types */
        using NewDataCb                                = std::function<void(void)>;
        static constexpr uint32_t DeferedDeleteTimeout = 10 * 1000; // milliseconds

        //    private: /* types */

    public:
        Cashflow(IApp* app, HmSystem* sys, std::shared_ptr<HttpClientQueue> httpQueue, NewDataCb newDataCb = nullptr);
        virtual ~Cashflow() = default;

        #if defined(ENABLE_MQTT)
        void setup(SettingCashflow* cfg, const std::string mqttBaseTopic, bool mqttSendDataAsJSON, PubMqtt* mqtt);
        #else
        void setup(SettingCashflow* cfg);
        #endif
        uint32_t loop();

        void onNetworkConnectionChanged(bool connected);
        #if defined(ENABLE_MQTT)
        bool onMqttMessage(const std::string& topic, const std::string& payload);
        #endif /*ENABLE_MQTT*/

    private:
        IApp* app;
        HmSystem* sys;

        SettingCashflow* cfg;

        #if defined(ENABLE_MQTT)
        //            std::string mqttTopic;
        //            bool mqttSendData;
        //            bool mqttSendDataAsJSON;
        PubMqtt* mqtt;
        #endif /*ENABLE_MQTT*/

        bool isInitialized;

        uint32_t previousTsp;

        //        HttpClientHelper* httpHelper;

        bool newData;
        NewDataCb newDataCb;

    private:
        std::vector<std::unique_ptr<CashflowCfg>> cfgs;
        std::queue<std::pair<CashflowCfg*, uint32_t>> deferredCfgDeletes;
        std::map<std::string, float> sumConsum;
        std::map<std::string, float> sumDeliver;

        //        std::array<char, 1000> val;
        //        std::string txTopic;
        //        std::string txPayload;

        bool networkConnected;
};

    #endif /*ENABLE_PLUGIN_CASHFLOW*/

#endif /*__CASHFLOW_HPP__*/
