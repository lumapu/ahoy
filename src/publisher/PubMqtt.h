//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __PUB_MQTT_H__
#define __PUB_MQTT_H__

#if defined(ENABLE_MQTT)
#ifdef ESP8266
    #include <ESP8266WiFi.h>
    #if !defined(vSemaphoreDelete)
        #define vSemaphoreDelete(a)
        #define xSemaphoreTake(a, b) { while(a) { yield(); } a = true; }
        #define xSemaphoreGive(a) { a = false; }
    #endif
#elif defined(ESP32)
    #include <WiFi.h>
#endif

#include <array>
#include "../utils/dbg.h"
#include "../config/config.h"
#include <espMqttClient.h>
#include <ArduinoJson.h>
#include "../defines.h"
#include "../hm/HmSystem.hpp"

#include "../config/SettingMqtt.h"
#include "pubMqttDefs.h"
#include "pubMqttIvData.h"
#include "PubMqttMessage.h"

class PubMqtt {
    public: /*types*/
        using SubscriptionCb = std::function<void(const char*, const uint8_t*, size_t, size_t, size_t)>;
        using ConnectionCb = std::function<void(void)>;

    private: /*types*/
        enum class Status : uint8_t {
            Offline,
            Partial,
            Online
        };

        struct MqttDiscovery {
            bool running;
            uint8_t lastIvId;
            uint8_t sub;
            uint8_t foundIvCnt;

            MqttDiscovery()
                : running {false}
                , lastIvId {0}
                , sub {0}
                , foundIvCnt {0}
            {}
        };

    public:
        PubMqtt(IApp* app, HmSystem* sys, uint32_t* utcTimestamp, uint32_t* uptime);
        ~PubMqtt();

        void setup(SettingMqtt* config, const char* devName, const char* version);
        void loop();

        void tickerSecond();
        void tickerMinute();
        bool tickerSun(uint32_t sunrise, uint32_t sunset, int16_t offsM, int16_t offsE, bool isSunrise = false);
        bool tickerComm(bool disabled);
        void tickerMidnight();

        void notAvailChanged(bool allNotAvail);

        void payloadEventListener(uint8_t cmd, Inverter *iv);
        void alarmEvent(Inverter *iv);

        void publish(const char *subTopic, const char *payload, bool retained = false, bool addTopic = true, uint8_t qos = QOS_0);
        void subscribe(const char *subTopic, uint8_t qos = QOS_0);
        void subscribeExtern(const char *subTopic, uint8_t qos = QOS_0);
        void unsubscribeExtern(const char *subTopic);

        void setConnectionCb(ConnectionCb cb);
        void setSubscriptionCb(SubscriptionCb cb);

        void sendDiscoveryConfig(void);

        void setPowerLimitAck(Inverter *iv);

        void onInveterStateChange(Inverter *iv, InverterStatus oldState, InverterStatus newState);

    public:
        inline bool isConnected() {
            return this->client.connected();
        }

        inline uint32_t getRxCnt(void) {
            return this->rxCnt;
        }

        inline uint32_t getTxCnt(void) {
            return this->txCnt;
        }

    private:
        void onConnect(bool sessionPreset);
        void onDisconnect(espMqttClientTypes::DisconnectReason reason);

        void discoveryConfigLoop(void);
        void checkDiscoveryEnd(void);

        const char *getFieldDeviceClass(uint8_t fieldId);
        const char *getFieldStateClass(uint8_t fieldId);

        bool processIvStatus();
        void sendAlarmData();
        void sendDataWasProducting(Inverter *iv, uint8_t curInfoCmd);
        void sendInverterData();

    private:
        espMqttClient client;
        SettingMqtt* config;
        IApp* app;
        HmSystem* sys;
        uint32_t* utcTimestamp;
        uint32_t* uptime;

        const char* devName;
        const char* version;
        PubMqttIvData sendIvData;
        uint32_t rxCnt;
        uint32_t txCnt;
        ConnectionCb connectionCb;
        SubscriptionCb subscriptionCb;
        MqttDiscovery discovery;
        bool lastAnyAvail;
        uint16_t intervalTimeout;

        std::array<char, 100> val;
        std::array<char, (SettingMqtt::MqttMaxTopicLength + 32 + MAX_NAME_LENGTH + 1)> topic;
        std::array<char, (32 + MAX_NAME_LENGTH + 1)> subTopic;
        std::array<char, 24> clientId; // number of chars is limited to 23 up to v3.1 of MQTT
        std::array<char, (SettingMqtt::MqttMaxTopicLength + 5)> lwtTopic;

        std::queue<sendListCmdIv> sendList;
        std::queue<Inverter*> sendAlarm;
        std::queue<PubMqttMessage> receiveQueue;

        #if defined(ESP8266)
        WiFiEventHandler mHWifiCon, mHWifiDiscon;
        volatile bool mutex;
        #else
        SemaphoreHandle_t mutex;
        StaticSemaphore_t mutexBuffer;
        #endif
};

#endif /*ENABLE_MQTT*/
#endif /*__PUB_MQTT_H__*/
