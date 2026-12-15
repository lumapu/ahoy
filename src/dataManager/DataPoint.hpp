//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __DATAPOINT_HPP__
    #define __DATAPOINT_HPP__

    #include "dataManager/SubscriptionTopic.hpp"
    #include <cstdint>

namespace DataManagement {

struct DataPoint {
        static constexpr uint16_t Infinity = 0xffff;

        float value;
        uint32_t timestamp;           // Last update
        uint32_t lastChangeTimestamp; // Last actual value change
        uint16_t ttl;                 // Time-to-live in s
        bool wasResent;               // shows if value was automatically resent becaue no update happend

        DataPoint()
            : value(0.0f)
            , timestamp(0)
            , lastChangeTimestamp(0)
            , ttl(0)
            , wasResent(false) {}

        bool isValid(uint32_t currentTime) const { return (currentTime - timestamp) < ttl; }

        bool isExpired(uint32_t currentTime) const { return !isValid(currentTime); }
};

enum class SubscriberPriority : uint8_t { Critical = 0, High = 1, Normal = 2, Low = 3 };

struct DcStringData {
        float power;
        float voltage;
        float current;

        DcStringData()
            : power(0.0f)
            , voltage(0.0f)
            , current(0.0f) {}

        DcStringData(float p, float v, float c)
            : power(p)
            , voltage(v)
            , current(c) {}
};

} // namespace DataManagement

#endif /*__DATAPOINT_HPP__*/
