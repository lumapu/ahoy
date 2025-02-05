//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __PUB_MQTT_MESSAGE_H__
#define __PUB_MQTT_MESSAGE_H__

#include <cstdint>
#include <cstring>
#include <vector>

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

#endif /*__PUB_MQTT_MESSAGE_H__*/