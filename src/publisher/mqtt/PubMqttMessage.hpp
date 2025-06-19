//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __PUB_MQTT_MESSAGE_H__
#define __PUB_MQTT_MESSAGE_H__

#include <cstdint>
#include <cstring>
#include <vector>

#include "PubMqtt.hpp"
class PubMqttMessage {
    public:
        PubMqttMessage()
        : topic { nullptr }
        , payload { nullptr }
        , len { 0 }
        , index { 0 }
        , total { 0 }
        {}

        PubMqttMessage(const char* topic, const uint8_t* payload, size_t len, size_t index, size_t total) {
            uint8_t topic_len = strlen(topic) + 1;
            this->topic = new char[topic_len];
            this->payload = new uint8_t[len];

            memcpy(this->topic, topic, topic_len);
            memcpy(this->payload, payload, len);
            this->len = len;
            this->index = index;
            this->total = total;
        }

        PubMqttMessage(const PubMqttMessage &) = delete;

        PubMqttMessage(PubMqttMessage && other) : PubMqttMessage {}  {
            this->swap( other );
        }

        ~PubMqttMessage() {
            delete[] this->topic;
            delete[] this->payload;
        }

        PubMqttMessage  &operator = (const PubMqttMessage &) = delete;

        PubMqttMessage  &operator = (PubMqttMessage &&other) {
            this->swap(other);
            return *this;
        }

    private:
        void swap(PubMqttMessage &other) {
            std::swap(this->topic, other.topic);
            std::swap(this->payload, other.payload);
            std::swap(this->len, other.len);
            std::swap(this->index, other.index);
            std::swap(this->total, other.total);
        }

    public:
        char *topic;
        uint8_t *payload;
        size_t len;
        size_t index;
        size_t total;
};


class PubMqttMessage_Send {
public:
    // Konstruktor
    PubMqttMessage_Send(const std::string topic, const std::string payload, size_t index, size_t total, uint8_t qos, bool retain = false)
    : topic(topic)  // sicher
    , payload(payload)
    , index(index)
    , total(total)
    , qos(qos)
    , retain(retain)
    {}

    // Move-Konstruktor
    PubMqttMessage_Send(PubMqttMessage_Send&& other) noexcept = default;

    // Move-Zuweisungsoperator
    PubMqttMessage_Send& operator=(PubMqttMessage_Send&& other) noexcept = default;

    // Kopieren verhindern
    PubMqttMessage_Send(const PubMqttMessage_Send&) = delete;
    PubMqttMessage_Send& operator=(const PubMqttMessage_Send&) = delete;

public:
    std::string topic;
    std::string payload;

    size_t index;
    size_t total;
    uint8_t qos;
    bool retain;
};


#endif /*__PUB_MQTT_MESSAGE_H__*/