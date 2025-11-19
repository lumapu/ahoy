//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_CASHFLOW)

#ifndef __ENABLE_PLUGIN_CASHFLOW_HPP__
#define __ENABLE_PLUGIN_CASHFLOW_HPP__

//#include <vector>
//#include <memory>
//#include <functional>
#include <array>

#include "../../core/Component.hpp"

#include "CashflowCfg.h"

#include "../../config/plugin/cashflow/SettingCashflow.h"

//#include "utils/mqttHelper.h"
#include "../../publisher/mqtt/PubMqtt.hpp"

#include "../../utils/ConfigRegistry.hpp"
#include "../../utils/HttpClientQueue.hpp"
//#include "../JsonHelper.hpp"

//using namespace jsonHelper;

class Cashflow : public Component, public ConfigRegistry<CashflowCfg> {
    public: /* types */
        using NewDataCb = std::function<void(void)>;
        static constexpr uint32_t DeferedDeleteTimeout = 10 * 1000; // milliseconds

//    private: /* types */

    public:
        Cashflow(IApp *app, HmSystem *sys, HttpClientQueue* httpQueue, NewDataCb newDataCb = nullptr);
        virtual ~Cashflow() = default;

        void setup(SettingCashflow *cfg, const std::string mqttBaseTopic, bool mqttSendDataAsJSON, PubMqtt *mqtt);
        void loop();

        void onNetworkConnectionChanged(bool connected);
        bool onMqttMessage(const std::string& topic, const std::string& payload);
//        bool onMqttMessage(const std::string& topic, const uint8_t* payload, size_t len);

    private:
        IApp *app;
        HmSystem *sys;

        SettingCashflow *cfg;

//        std::string mqttTopic;
//        bool mqttSendData;
//        bool mqttSendDataAsJSON;
        PubMqtt *mqtt;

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

#endif /*__ENABLE_PLUGIN_CASHFLOW_HPP__*/

#endif /*#if defined(ENABLE_PLUGIN_CASHFLOW)*/