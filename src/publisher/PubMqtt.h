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
        using SubscriptionCb = std::function<void(JsonObject)>;

    private: /*types*/
        struct discovery_t {
            bool running;
            uint8_t lastIvId;
            uint8_t sub;
            uint8_t foundIvCnt;
        } ;

    public:
        PubMqtt(IApp* app, HmSystem* sys, uint32_t* utcTimestamp, uint32_t* uptime);
        ~PubMqtt();

        void setup(SettingMqtt* cfg, const char* devName, const char* version);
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

        void setSubscriptionCb(SubscriptionCb cb);

        void sendDiscoveryConfig(void);

        void setPowerLimitAck(Inverter *iv);

        void onInveterStateChange(Inverter *iv, InverterStatus oldState, InverterStatus newState);

    public:
        inline bool isConnected() {
            return mClient.connected();
        }

        inline uint32_t getTxCnt(void) {
            return mTxCnt;
        }

        inline uint32_t getRxCnt(void) {
            return mRxCnt;
        }

    private:
        void onConnect(bool sessionPreset);
        void onDisconnect(espMqttClientTypes::DisconnectReason reason);
        void onMessage(const espMqttClientTypes::MessageProperties& properties, const char* topic, const uint8_t* payload, size_t len, size_t index, size_t total);
        inline void handleMessage(const char* topic, const uint8_t* payload, size_t len, size_t index, size_t total);

        void discoveryConfigLoop(void);
        void checkDiscoveryEnd(void);

        const char *getFieldDeviceClass(uint8_t fieldId);
        const char *getFieldStateClass(uint8_t fieldId);

        bool processIvStatus();
        void sendAlarmData();
        void sendDataWasProducting(Inverter *iv, uint8_t curInfoCmd);
        void sendIvData();

    private:
        enum {MQTT_STATUS_OFFLINE = 0, MQTT_STATUS_PARTIAL, MQTT_STATUS_ONLINE};

    private:
        espMqttClient mClient;
        SettingMqtt* mCfgMqtt;
        IApp* mApp;
        HmSystem* mSys;
        uint32_t* mUtcTimestamp;
        uint32_t* mUptime;

        #if defined(ESP8266)
        WiFiEventHandler mHWifiCon, mHWifiDiscon;
        volatile bool mutex;
        #else
        SemaphoreHandle_t mutex;
        StaticSemaphore_t mutexBuffer;
        #endif

        PubMqttIvData SendIvData;

        uint32_t mRxCnt = 0, mTxCnt = 0;
        std::queue<sendListCmdIv> mSendList;
        std::queue<Inverter*> sendAlarm;
        SubscriptionCb mSubscriptionCb = nullptr;
        bool mLastAnyAvail = false;
        uint16_t mIntervalTimeout = 0;

        std::queue<PubMqttMessage> mReceiveQueue;

        // last will topic and payload must be available through lifetime of 'espMqttClient'
        std::array<char, (SettingMqtt::MqttMaxTopicLength + 5)> mLwtTopic;
        const char *mDevName = nullptr, *mVersion = nullptr;
        std::array<char, 24> mClientId; // number of chars is limited to 23 up to v3.1 of MQTT
        // global buffer for mqtt topic. Used when publishing mqtt messages.
        std::array<char, (SettingMqtt::MqttMaxTopicLength + 32 + MAX_NAME_LENGTH + 1)> mTopic;
        std::array<char, (32 + MAX_NAME_LENGTH + 1)> mSubTopic;
        std::array<char, 100> mVal;
        discovery_t mDiscovery = {true, 0, 0, 0};
};

#endif /*ENABLE_MQTT*/
#endif /*__PUB_MQTT_H__*/
