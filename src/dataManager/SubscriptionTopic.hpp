#ifndef __SUBSCRIPTION_TOPIC_HPP__
#define __SUBSCRIPTION_TOPIC_HPP__

#include <cstdint>
#include "../hm/common/InverterDataFields.hpp"

namespace DataManagement {

struct SubscriptionTopic {
    enum class Category : uint8_t {
        Inverter = 1,
        InverterSum = 2,
        InverterInfo = 3,
        Powermeter = 4,
        Forecast = 5,
        System = 6
    };

    enum class SumField : uint8_t {
        AcPower = 1,
        DcPower = 2,
        YieldDay = 3,
        YieldTotal = 4,
        ActiveInverters = 5,
        Efficiency = 6,
        All = 0xFF
    };

    enum class PowermeterField : uint8_t {
        GridPower = 1,
        GridVoltage = 2,
        GridCurrent = 3,
        GridFrequency = 4,
        Consumption = 5,
        Production = 6,
        YieldDay = 7,
        YieldTotal = 8,
        ImportDay = 9,
        ExportDay = 10,
        All = 0xFF
    };

    enum class ForecastField : uint8_t {
        TodayYield = 1,
        TomorrowYield = 2,
        CurrentHour = 3,
        NextHour = 4,
        RemainingToday = 5,
        LastUpdate = 6,
        PeakPowerToday = 7,
        PeakTimeToday = 8,
        All = 0xFF
    };

    enum class SystemField : uint8_t {
        Uptime = 1,
        WifiRssi = 2,
        FreeHeap = 3,
        Temperature = 4,
        CpuLoad = 5,
        LoopTime = 6,
        TaskCount = 7,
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

    static SubscriptionTopic makeSum(SumField fld) {
        return SubscriptionTopic(
            static_cast<uint8_t>(Category::InverterSum),
            0,
            static_cast<uint8_t>(fld),
            0
        );
    }

    static SubscriptionTopic makePowermeter(PowermeterField fld) {
        return SubscriptionTopic(
            static_cast<uint8_t>(Category::Powermeter),
            0,
            static_cast<uint8_t>(fld),
            0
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
