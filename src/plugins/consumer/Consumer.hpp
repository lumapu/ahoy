//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_CONSUMER) && defined(ENABLE_MQTT)

#ifndef __PLUGIN_CONSUMER_HPP__
#define __PLUGIN_CONSUMER_HPP__

#include <vector>
#include <memory>
#include <functional>

#include "../../core/Component.hpp"

#include "ConsumerCfg.hpp"

#include "../../config/plugin/consumer/SettingConsumer.h"
#include "../powermeter/Powermeter.hpp"
#include "../powermeter/PowermeterCfg.hpp"
#include "../../publisher/mqtt/PubMqtt.hpp"
#include "../HttpClientHelper.hpp"

class Consumer : public Component {
    public: /* types */
        using NewDataCb = std::function<void(void)>;
        static constexpr uint32_t DeferedDeleteTimeout = 10 * 1000; // milliseconds

    public:
        Consumer(IApp *app, HmSystem *sys, HttpClientHelper* httpHelper, NewDataCb newDataCb = nullptr);
        virtual ~Consumer() = default;

        void setup(SettingConsumer *cfg, Powermeter *pm, const std::string mqttTopic, PubMqtt *mqtt);
        void loop();

        void cleanDeferredCfgDeletes();
        uint8_t getNumberOfCfgs();
        uint8_t getNextId();
        ConsumerCfg* addCfg(std::unique_ptr<ConsumerCfg> cfg);
        bool replaceCfg(std::unique_ptr<ConsumerCfg> newCfg);
        bool removeCfg(ConsumerCfg* cfg);
        ConsumerCfg* findCfgById(uint8_t id);
        void loopThroughCfgs(std::function<bool(ConsumerCfg* cfg)> cb);

        bool parseJsonBool(DynamicJsonDocument& jsonDoc, const std::string& jsonPath);
        int parseJsonInt(DynamicJsonDocument& jsonDoc, const std::string& jsonPath);
        float parseJsonFloat(DynamicJsonDocument& jsonDoc, const std::string& jsonPath);
        std::string parseJsonString(DynamicJsonDocument& jsonDoc, const std::string& jsonPath);

        void onNetworkConnectionChanged(bool connected);
        bool onMqttMessage(const std::string& topic, const std::string& payload);
        bool onMqttMessage(const char* topic, const uint8_t* payload, size_t len);

    private:
        IApp *app;
        HmSystem *sys;

        SettingConsumer *cfg;

        std::string mqttTopic;
        PubMqtt *mqtt;

        bool isInitialized;

        uint32_t previousTsp;

        HttpClientHelper* httpHelper;

        bool newData;
        NewDataCb newDataCb;

        Powermeter* pm;

        std::vector<std::unique_ptr<ConsumerCfg>> cfgs;
        std::queue<std::pair<ConsumerCfg*, uint32_t>> deferredCfgDeletes;

        bool networkConnected;
};

#endif /*__PLUGIN_CONSUMER_HPP__*/

#endif /*#if defined(PLUGIN_CONSUMER)*/