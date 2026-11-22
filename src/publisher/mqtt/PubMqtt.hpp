//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __PUBMQTT_HPP__
    #define __PUBMQTT_HPP__

    #if defined(ENABLE_MQTT)

        #include <queue>
        #include <algorithm>
        #include <deque>
        #include <array>
        #include <atomic>

        #include <freertos/FreeRTOS.h>
        #include <freertos/semphr.h>

        #include <espMqttClientAsync.h>
        #include <WiFi.h>
        #include <ArduinoJson.h>

        #include "core/Component.hpp"

        #include "utils/SemaphoreLock.hpp"
        #include "utils/DebugPrint.hpp"
        #include "config/SettingMqtt.h"
        #include "hm/HmSystem.hpp"

        #include "dataManager/Subscriber/MqttSubscriber.hpp"

        #include "publisher/mqtt/PubMqttInverterData.hpp"
        #include "publisher/mqtt/PubMqttDiscovery.hpp"
        #include "publisher/mqtt/PubMqttMessage.hpp"

        #include "utils/SwapBuffer.hpp"

class PubMqtt : public Component {
    public: /*types*/
        using SubscriptionCb   = std::function<void(const std::string&, const std::string&, size_t, size_t)>;
        using DisconnectReason = espMqttClientTypes::DisconnectReason;
        using InverterStatus   = Inverter::InverterStatus;

        enum QoS_t { QOS_0 = 0, QOS_1, QOS_2 };

    private: /*types*/
        static constexpr const char* const SubscriptionSetTime = "setup/set_time";
        static constexpr uint16_t MaxAgePublishMessageMs       = 10000;
        static constexpr uint16_t MutexTimeout                 = 500;
        static constexpr size_t TxQueueMaxSize                 = 128;
        static constexpr uint16_t TxQueuePublishPauseMs        = 5;
        static constexpr uint32_t ReconnectIntervalMs          = 10000;
        static constexpr uint32_t PlausibleTimestamp           = 1577836800; // 2020-01-01, below = NTP not synced

        struct TxQueueEntry {
                std::string topic;
                std::string payload;
                bool retained;
                bool addTopic;
                uint8_t qos;
        };

        enum class Status : uint8_t { Offline, Partial, Online };

    public:
        PubMqtt(IApp* app, HmSystem* sys, SubscriptionCb subscriptionCb);
        ~PubMqtt();

        void setup(const SettingMqtt& config, const std::string devName, uint16_t communicationInterval);
        uint32_t loop();
        void tickerSun(uint32_t sunrise, uint32_t sunset, int16_t offsM, int16_t offsE, bool isSunrise = false);
        void tickerComm(bool disabled);

        bool isConnected() const;
        void getInfos(std::function<void(bool connected, uint8_t reason, const uint32_t rx, const uint32_t tx,
                                         const uint32_t notConnected, const uint32_t publishDelay[])>
                          cb) const;

        bool publish(const char* subTopic, const char* payload, bool retained = false, bool addTopic = true,
                     uint8_t qos = QOS_0);
        bool publishMetric(const char* suffix, uint32_t value, bool retained = false);
        bool publishWithDevName(const char* suffix, const char* payload, bool retained = false);
        bool publishStaticWithDevName(const char* suffix, const char* payload);
        void subscribe(const std::string& subTopic, uint8_t qos = QOS_0);
        void subscribeExtern(const std::string& subTopic, uint8_t qos = QOS_0);
        void unsubscribeExtern(const std::string subTopic);
        void unsubscribeAll();
        bool sendDiscoveryConfig();
        void getSubscriptionList(JsonObject obj);

        void onNetworkConnectionChanged(bool connected);
        void setPowerLimitAck(Inverter* iv);

    private:
        void setLastWill();
        void setClientId();

        void onConnect(bool sessionPreset);
        void publishLastBoot();
        bool doesSubscriptionExist(const std::string& topic, uint8_t qos);
        void removeOwnSubscriptions();
        void onDataUpdate(std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data);
        void enqueueDataPublish(std::string&& topic, const char* payload, bool retained, bool addTopic, uint8_t qos);
        void processTxQueue();
        void clearTxQueue();

    protected:
        IApp* app;
        HmSystem* sys;
        uint8_t idTimerMinute;

        SubscriptionCb subscriptionCb;
        DataManagement::MqttSubscriber dataSubscriber;

        bool enabled;
        std::atomic<bool> networkConnected;
        uint32_t lastReconnectAttempt;
        std::atomic<bool> reconnectRequested;

        espMqttClientAsync client;
        char clientId[24]; // number of chars is limited to 23 up to v3.1 of MQTT
        const SettingMqtt* config;
        std::string deviceName;

        char* lwtTopic;
        const char lwtPayload[8];
        DisconnectReason disconnectReason;

        SwapBuffer<rxPubMqttMessage, 10> rxBuffer;
        std::deque<TxQueueEntry> txQueue;
        SemaphoreHandle_t txQueueMutex;
        uint32_t txQueueNextPublish;
        std::atomic<bool> txPending;
        std::atomic<bool> rxPending;
        std::atomic<bool> connectPending;
        std::atomic<bool> disconnectPending;

        uint32_t rxCnt;
        uint32_t txCnt;
        uint32_t notConnectedCnt;

        std::array<char, 400> val;
        std::string topic;
        std::array<char, (32 + MAX_NAME_LENGTH + 1)> subTopic;
        uint32_t publishDelay[3];

        PubMqttInverter inverterData;
        PubMqttDiscovery discovery;

        std::vector<std::tuple<std::string, uint8_t, uint32_t>> subscribedTopics;
        std::vector<std::string> ownTopics;
        
        bool lastBootPending;
};

    #endif /*ENABLE_MQTT*/

#endif /*__PUBMQTT_HPP__*/
