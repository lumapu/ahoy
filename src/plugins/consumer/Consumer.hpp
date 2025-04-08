//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_CONSUMER)

#ifndef __PLUGIN_CONSUMER_HPP__
#define __PLUGIN_CONSUMER_HPP__

#include <vector>
#include <memory>
#include <functional>

#include "ConsumerCfg.hpp"

#include "../../config/plugin/consumer/SettingConsumer.h"
#include "../powermeter/Powermeter.hpp"
#include "../powermeter/PowermeterCfg.hpp"
#include "../../publisher/mqtt/PubMqtt.hpp"
#include "../HttpClientHelper.hpp"

class Consumer {
    public: /* types */
        using NewDataCb = std::function<void(void)>;

    public:
        Consumer(IApp *app, HmSystem *sys, uint32_t *timestamp, HttpClientHelper* httpHelper, NewDataCb newDataCb = nullptr);
        virtual ~Consumer() = default;

        void setup(SettingConsumer *cfg, Powermeter *pm, const char mqttTopic[], PubMqtt *mqtt);
        void loop();

        uint8_t getNumberOfCfgs();
        ConsumerCfg* addCfg(uint8_t id);
        bool removeCfg(ConsumerCfg* cfg);
        ConsumerCfg* findCfgById(uint8_t id);
        void loopThroughCfgs(std::function<bool(ConsumerCfg* cfg)> cb);

        bool parseJsonBool(DynamicJsonDocument& jsonDoc, const char* jsonPath);
        int parseJsonInt(DynamicJsonDocument& jsonDoc, const char* jsonPath);
        float parseJsonFloat(DynamicJsonDocument& jsonDoc, const char* jsonPath);
        std::string parseJsonString(DynamicJsonDocument& jsonDoc, const char* jsonPath);

        void onMqttConnect();
        bool onMqttMessage(const char* topic, const uint8_t* payload, size_t len);

    private:

    private:
        IApp *app;
        HmSystem *sys;
        uint32_t *timestamp;

        SettingConsumer *cfg;

        char mqttTopic[SettingMqtt::MqttMaxTopicLength];
        PubMqtt *mqtt;

        bool isInitialized;
        uint32_t previousTsp;

        HttpClientHelper* httpHelper;
        bool newData;
        NewDataCb newDataCb;

        std::vector<std::unique_ptr<ConsumerCfg>> cfgs;
        Powermeter* pm;
//        Powermeter pm;
//        PowermeterCfg* pmCfg;
};

#endif /*__PLUGIN_CONSUMER_HPP__*/

#endif /*#if defined(PLUGIN_CONSUMER)*/