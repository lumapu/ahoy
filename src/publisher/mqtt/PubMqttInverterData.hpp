//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __PUB_MQTT_INVERTER_DATA_HPP__
#define __PUB_MQTT_INVERTER_DATA_HPP__

#if defined(ENABLE_MQTT)

#include <queue>
#include <array>

#include "../../hm/hmInverter.h"

class PubMqttInverter {
    public: /*types*/
        using PublishFunc = std::function<void(const char *subTopic, const char *payload, bool retained, uint8_t qos)>;

    private: /*types*/
        enum { QOS_0 = 0, QOS_1, QOS_2 };

    public:
        PubMqttInverter(PublishFunc publish);
        ~PubMqttInverter();

        void loop();

        void payloadEventListener(uint8_t cmd, Inverter *iv);
        void alarmEvent(Inverter *iv);
        void onInveterStateChange(Inverter *iv, InverterStatus oldState, InverterStatus newState);
        void setPowerLimitAck(Inverter *iv);
        void resetYieldDayStore();
        void wasProducing(Inverter *iv);

    private:
        void publishPayload();
        void publishAlarm();

    private:
        PublishFunc publish;

        std::queue<std::tuple<uint8_t, Inverter*>> payloadQueue;
        std::queue<Inverter*> alarmQueue;
        float yieldTotalStore;

        std::array<char, 100> val;
        std::array<char, (32 + MAX_NAME_LENGTH + 1)> subTopic;

        SemaphoreHandle_t mutex;
        StaticSemaphore_t mutexBuffer;
};

#endif /*ENABLE_MQTT*/
#endif /*__PUB_MQTT_INVERTER_DATA_HPP__*/