//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __PUB_MQTT_INVERTER_DATA_HPP__
#define __PUB_MQTT_INVERTER_DATA_HPP__

#if defined(ENABLE_MQTT)

#include <queue>
#include <array>
#include <map>

#include "../../hm/HmInverter.hpp"
#include "../../hm/HmSystem.hpp"

class PubMqttInverter {
    public: /*types*/
        using PublishFunc = std::function<void(const char *subTopic, const char *payload, bool retained, uint8_t qos)>;
        using InverterStatus = Inverter::InverterStatus;

    private: /*types*/
        enum { QOS_0 = 0, QOS_1, QOS_2 };
        enum { MQTT_STATUS_OFFLINE = 0, MQTT_STATUS_PARTIAL, MQTT_STATUS_ONLINE };

    public:
        PubMqttInverter(IApp *app, HmSystem *sys, uint32_t* utcTimestamp, PublishFunc publish);
        ~PubMqttInverter();

        void setup(bool sendJson, uint8_t communicationInterval);
        void loop();

        void payloadEventListener(uint8_t cmd, Inverter *iv);
        void alarmEvent(Inverter *iv);
        void onInveterStateChange(Inverter *iv, InverterStatus oldState, InverterStatus newState);
        void setPowerLimitAck(Inverter *iv);

    private:
        void publishPayload();
        void publishTotal();
        void publishRadioStatistics(Inverter* iv);
        void publishAlarm();
        void publishInveterStateChange();
        void publishPowerLimitAck();

    private:
        IApp *app;
        HmSystem *sys;
        uint32_t* utcTimestamp;
        bool sendJson;
        PublishFunc publish;
        uint8_t communicationInterval;
        uint32_t sendTotalTs;

        std::queue<std::pair<uint8_t, Inverter*>> payloadQueue;
        std::queue<Inverter*> alarmQueue;
        std::queue<std::pair<Inverter*, InverterStatus>> stateChangeQueue;
        std::queue<Inverter*> powerLimitAckQueue;

        std::array<char, 250> val; // 200 was too small for some payloads
        std::array<char, (32 + MAX_NAME_LENGTH + 1)> subTopic;
        std::map<uint8_t, uint32_t> totalTimestamp; // inverter id, timestamp

        SemaphoreHandle_t mutex;
        StaticSemaphore_t mutexBuffer;
};

#endif /*ENABLE_MQTT*/
#endif /*__PUB_MQTT_INVERTER_DATA_HPP__*/