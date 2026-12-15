//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __PUBMQTTINVERTERDATA_HPP__
    #define __PUBMQTTINVERTERDATA_HPP__

    #if defined(ENABLE_MQTT)

        #include <array>
        #include <map>
        #include <unordered_set>
        #include <variant>

        #include "hm/HmInverter.hpp"
        #include "hm/HmSystem.hpp"

class PubMqttInverter {
    public: /*types*/
        using PublishFunc = std::function<bool(const char* subTopic, const char* payload, bool retained, uint8_t qos)>;
        using InverterStatus = Inverter::InverterStatus;

    private: /*types*/
        enum { QOS_0 = 0, QOS_1, QOS_2 };
        enum { MQTT_STATUS_OFFLINE = 0, MQTT_STATUS_PARTIAL, MQTT_STATUS_ONLINE };

        struct PairHasher {
                std::size_t operator()(const std::pair<Inverter*, unsigned char>& p) const {
                    auto h1 = std::hash<Inverter*> {}(p.first);
                    auto h2 = std::hash<unsigned char> {}(p.second);

                    return h1 ^ (h2 << 1);
                }
        };

    public:
        PubMqttInverter(IApp* app, HmSystem* sys, PublishFunc publish);
        virtual ~PubMqttInverter() = default;

        void setup(bool sendJson, uint8_t communicationInterval);
        void loop();

        void onPayloadEvent(uint8_t cmd, Inverter* iv);
        void alarmEvent(Inverter* iv);

    private:
        bool publishPayload();
        bool publishRadioStatistics(Inverter* iv);
        bool publishAlarm();

    private:
        IApp* app;
        HmSystem* sys;
        bool sendJson;
        PublishFunc publish;
        uint8_t communicationInterval;

        std::unordered_set<std::pair<Inverter*, uint8_t>, PairHasher> payloadQueue;
        std::unordered_set<Inverter*> alarmQueue;

        std::array<char, 150> val;
        std::array<char, (32 + MAX_NAME_LENGTH + 1)> subTopic;
};

    #endif /*ENABLE_MQTT*/

#endif /*__PUBMQTTINVERTERDATA_HPP__*/
