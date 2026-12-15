//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __PUBMQTTMESSAGE_HPP__
    #define __PUBMQTTMESSAGE_HPP__

    #include <cstdint>
    #include <cstring>
    #include <vector>

    #include "publisher/mqtt/PubMqtt.hpp"

class rxPubMqttMessage {
    public:
        // Konstruktor
        rxPubMqttMessage(const std::string& topic, std::string&& payload, size_t index, size_t total)
            : topic(topic)
            , payload(std::move(payload))
            , index(index)
            , total(total) {}

        // Move-Konstruktor
        rxPubMqttMessage(rxPubMqttMessage&& other) noexcept = default;

        // Move-Zuweisungsoperator
        rxPubMqttMessage& operator=(rxPubMqttMessage&& other) noexcept = default;

        // Kopieren verhindern
        rxPubMqttMessage(const rxPubMqttMessage&)            = delete;
        rxPubMqttMessage& operator=(const rxPubMqttMessage&) = delete;

    public:
        std::string topic;
        std::string payload;

        size_t index;
        size_t total;
};
class txPubMqttMessage {
    public:
        // Konstruktor
        txPubMqttMessage(std::string&& topic, const std::string& payload, size_t index, size_t total, uint8_t qos,
                         bool retain = false, uint16_t packetId = 0, uint32_t maxAge = 0)
            : topic(std::move(topic))
            , payload(std::move(payload))
            , index(index)
            , total(total)
            , qos(qos)
            , retain(retain)
            , packetId(packetId)
            , maxAge(maxAge) {}

        // Move-Konstruktor
        txPubMqttMessage(txPubMqttMessage&& other) noexcept = default;

        // Move-Zuweisungsoperator
        txPubMqttMessage& operator=(txPubMqttMessage&& other) noexcept = default;

        // Kopieren verhindern
        txPubMqttMessage(const txPubMqttMessage&)            = delete;
        txPubMqttMessage& operator=(const txPubMqttMessage&) = delete;

    public:
        std::string topic;
        std::string payload;

        size_t index;
        size_t total;
        uint8_t qos;
        bool retain;

        uint16_t packetId;
        uint32_t maxAge;
};

#endif /*__PUBMQTTMESSAGE_HPP__*/
