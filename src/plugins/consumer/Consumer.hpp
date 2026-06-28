//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)

#ifndef __ENABLE_PLUGIN_CONSUMER_HPP__
#define __ENABLE_PLUGIN_CONSUMER_HPP__

#include <vector>
#include <memory>
#include <functional>

#include "../../core/Component.hpp"

#include "ConsumerCfg.hpp"
#include "../../utils/ConfigRegistry.hpp"
#include "../../utils/HttpClient/HttpClientQueue.hpp"

#include "../../config/plugins/consumer/SettingConsumer.h"
#include "../powermeter/Powermeter.hpp"
#include "../powermeter/PowermeterCfg.hpp"
#include "../../publisher/mqtt/PubMqtt.hpp"

class Consumer : public Component, public ConfigRegistry<ConsumerCfg> {
    public: /* types */
        using NewDataCb = std::function<void(void)>;

    private: /* types */
        static constexpr uint16_t HttpCodeOk = 200;

    public:
        Consumer(IApp *app, HmSystem *sys, std::shared_ptr<HttpClientQueue> httpQueue, NewDataCb newDataCb = nullptr);
        virtual ~Consumer() = default;

        void setup(SettingConsumer *cfg, Powermeter *pm, const std::string mqttTopic, PubMqtt *mqtt);
        void loop();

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

        std::shared_ptr<HttpClientQueue> httpQueue;

        bool newData;
        NewDataCb newDataCb;

        Powermeter* pm;

        bool networkConnected;
};

#endif /*__ENABLE_PLUGIN_CONSUMER_HPP__*/

#endif /*#if defined(ENABLE_PLUGIN_CONSUMER)*/