#ifndef __SUBSCRIPTION_TOPIC_HPP__
#define __SUBSCRIPTION_TOPIC_HPP__

#include <cstdint>
#include "../hm/common/InverterDataFields.hpp"

namespace DataManagement {

struct SubscriptionTopic {
    enum class Category : uint8_t {
        Inverter = 1,
        InverterSum,
        InverterInfo,
        Powermeter,
        Forecast,
        System
    };

    enum class PowermeterField : uint8_t {
        Power = 1,
        PowerL1,
        PowerL2,
        PowerL3,
        Import,
        Export,
        All = 0xFF
    };

    enum class ForecastField : uint8_t {
        All = 0xFF
    };

    enum class SystemField : uint8_t {
        //Uptime = 1,
        All = 0xFF
    };

    static constexpr uint8_t ALL = 0xFF;

    uint8_t category;
    uint8_t subCategory;
    uint8_t field;
    uint8_t index;

    SubscriptionTopic()
        : category(0)
        , subCategory(0)
        , field(0)
        , index(0)
    {}

    SubscriptionTopic(uint8_t cat, uint8_t sub, uint8_t fld, uint8_t idx)
        : category(cat)
        , subCategory(sub)
        , field(fld)
        , index(idx)
    {}

    SubscriptionTopic(Category cat, uint8_t sub, uint8_t fld, uint8_t idx)
        : category(static_cast<uint8_t>(cat))
        , subCategory(sub)
        , field(fld)
        , index(idx)
    {}

    uint32_t toUint32() const {
        return (static_cast<uint32_t>(category) << 24) |
               (static_cast<uint32_t>(subCategory) << 16) |
               (static_cast<uint32_t>(field) << 8) |
               static_cast<uint32_t>(index);
    }

    static SubscriptionTopic fromUint32(uint32_t value) {
        return SubscriptionTopic(
            (value >> 24) & 0xFF,
            (value >> 16) & 0xFF,
            (value >> 8) & 0xFF,
            value & 0xFF
        );
    }

    bool operator<(const SubscriptionTopic& other) const {
        if (category != other.category) return category < other.category;
        if (subCategory != other.subCategory) return subCategory < other.subCategory;
        if (field != other.field) return field < other.field;
        return index < other.index;
    }

    bool operator==(const SubscriptionTopic& other) const {
        return category == other.category &&
               subCategory == other.subCategory &&
               field == other.field &&
               index == other.index;
    }

    bool operator!=(const SubscriptionTopic& other) const {
        return !(*this == other);
    }

    bool matches(const SubscriptionTopic& subscription) const {
        if (subscription.category != category) return false;

        if (subscription.subCategory != ALL &&
            subscription.subCategory != subCategory) return false;

        if (subscription.field != ALL &&
            subscription.field != field) return false;

        if (subscription.index != ALL &&
            subscription.index != index) return false;

        return true;
    }

    static SubscriptionTopic makeInverter(uint8_t inverterId, AhoyLib::InverterCategory subCategory, AhoyLib::InverterField fld) {
        return SubscriptionTopic(
            static_cast<uint8_t>(Category::Inverter),
            static_cast<uint8_t>(subCategory),
            static_cast<uint8_t>(fld),
            inverterId
        );
    }

    static SubscriptionTopic makePowermeter(uint8_t index, PowermeterField fld) {
        return SubscriptionTopic(
            static_cast<uint8_t>(Category::Powermeter),
            0,
            static_cast<uint8_t>(fld),
            index
        );
    }

    static SubscriptionTopic makeForecast(ForecastField fld) {
        return SubscriptionTopic(
            static_cast<uint8_t>(Category::Forecast),
            0,
            static_cast<uint8_t>(fld),
            0
        );
    }

    static SubscriptionTopic makeSystem(SystemField fld) {
        return SubscriptionTopic(
            static_cast<uint8_t>(Category::System),
            0,
            static_cast<uint8_t>(fld),
            0
        );
    }
};

} // namespace DataManagement

#endif // __SUBSCRIPTION_TOPIC_HPP__
