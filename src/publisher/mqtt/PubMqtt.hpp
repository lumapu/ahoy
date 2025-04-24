//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __PUB_MQTT_HPP__
#define __PUB_MQTT_HPP__

#if defined(ENABLE_MQTT)

#include <queue>
#include <array>

#include <espMqttClient.h>
#include <ArduinoJson.h>

#include "../../utils/DebugPrint.hpp"
#include "../../config/SettingMqtt.h"
#include "../../hm/HmSystem.hpp"

#include "PubMqttInverterData.hpp"
#include "PubMqttDiscovery.hpp"
#include "PubMqttMessage.hpp"

class PubMqtt {
    public: /*types*/
        using SubscriptionCb = std::function<void(const char*, const uint8_t*, size_t, size_t, size_t)>;
        using ConnectionCb = std::function<void(void)>;

        using DisconnectReason = espMqttClientTypes::DisconnectReason;

        using InverterStatus = Inverter::InverterStatus;

        enum { QOS_0 = 0, QOS_1, QOS_2 };

    private: /*types*/
        constexpr static const char* const subscriptionSetTime = "setup/set_time";

        enum class Status : uint8_t {
            Offline,
            Partial,
            Online
        };

    public:
        PubMqtt(IApp* app, HmSystem* sys, uint32_t* utcTimestamp, uint32_t* uptime, SubscriptionCb subscriptionCb, ConnectionCb connectionCb);
        ~PubMqtt();

        void setup(SettingMqtt* config, const char* devName, const char* version, uint8_t communicationInterval);
        void loop();
        void tickerSecond();
        void tickerMinute();
        void tickerSun(uint32_t sunrise, uint32_t sunset, int16_t offsM, int16_t offsE, bool isSunrise = false);
        void tickerComm(bool disabled);
        void tickerMidnight();


        bool isConnected();
        uint32_t getRxCnt(void);
        uint32_t getTxCnt(void);
        uint32_t getNotConnectedCnt(void);
        DisconnectReason getDisconnectReason();

        void publish(const char *subTopic, const char *payload, bool retained = false, bool addTopic = true, uint8_t qos = QOS_0);
        void subscribe(const char *subTopic, uint8_t qos = QOS_0);
        void subscribeExtern(const char *subTopic, uint8_t qos = QOS_0);
        void unsubscribeExtern(const char *subTopic);
        void sendDiscoveryConfig();

        void payloadEventListener(uint8_t cmd, Inverter *iv);
        void alarmEvent(Inverter *iv);
        void onInveterStateChange(Inverter *iv, InverterStatus oldState, InverterStatus newState);
        void setPowerLimitAck(Inverter *iv);

    private:
        void setLastWill();
        void setClientId(const char* devName);

        void onConnect(bool sessionPreset);

    protected:
        IApp* app;
        HmSystem* sys;
        uint32_t* utcTimestamp;
        uint32_t* uptime;

        ConnectionCb connectionCb;
        SubscriptionCb subscriptionCb;

        espMqttClient client;
        char clientId[24]; // number of chars is limited to 23 up to v3.1 of MQTT
        SettingMqtt* config;
        String deviceName;
        String ahoyVersion;

        char *lwtTopic;
        DisconnectReason disconnectReason;
        std::queue<PubMqttMessage> receiveQueue;
        uint32_t rxCnt;
        uint32_t txCnt;
        uint32_t notConnectedCnt;
        std::array<char, 100> val;
        std::array<char, (SettingMqtt::MqttMaxTopicLength + 32 + MAX_NAME_LENGTH + 1)> topic;
        std::array<char, (32 + MAX_NAME_LENGTH + 1)> subTopic;

        SemaphoreHandle_t mutex;
        StaticSemaphore_t mutexBuffer;

        PubMqttInverter inverterData;
        PubMqttDiscovery discovery;
};

#endif /*ENABLE_MQTT*/
#endif /*__PUB_MQTT_HPP__*/
