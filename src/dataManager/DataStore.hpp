//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __DATASTORE_HPP__
    #define __DATASTORE_HPP__

    #include "dataManager/DataRegistry.hpp"
    // #include "AggregationEngine.hpp"
    #include <functional>
    #include <map>
    #include <vector>

    #include "dataManager/SubscriptionTopic.hpp"
    #include "hm/common/InverterDataFields.hpp"
    #include "hm/HmInverter.hpp"

    #include "core/Component.hpp"

namespace DataManagement {

class DataStore : public Component {
    public: /* types */
        using InverterStatus  = Inverter::InverterStatus;
        using RefreshCallback = std::function<void(SubscriptionTopic::Category)>;

    private: /* types */
        static constexpr uint32_t MinRefreshInterval = 60000;

        using Topic    = SubscriptionTopic;
        using Category = Topic::Category;

        struct InverterStringStorage {
                std::vector<DcStringData> strings;
                uint32_t timestamp;
        };

    public:
        explicit DataStore(uint8_t maxInverters = 255);

        uint32_t loop();
        void clear();

        void set(const SubscriptionTopic& topic, float value, uint16_t ttl = DataPoint::Infinity);
        void setInverterData(uint8_t inverterId, AhoyLib::InverterCategory category, AhoyLib::InverterField field,
                             float value, uint32_t ts, uint16_t ttl = DataRegistry::DefaultTtlInverterData);
        void setAggregationData(const SubscriptionTopic& topic, float value, uint32_t ts);
        void setForecastData(uint8_t hour, uint8_t field, float value, uint32_t ts);

        bool getData(const SubscriptionTopic& topic, DataPoint& out) const;
        void getAllData(const SubscriptionTopic& topic, DataRegistry::GetAllCb cb) const;
        bool hasData(const SubscriptionTopic& topic) const;

        bool subscribe(IDataSubscriber* subscriber);
        bool unsubscribe(IDataSubscriber* subscriber);

        void registerRefreshCallback(SubscriptionTopic::Category category, RefreshCallback callback);
        void unregisterRefreshCallback(SubscriptionTopic::Category category);

        size_t getDataPointCount() const;
        uint8_t getActiveInverterCount() const;

    private:
        DataRegistry registry;
        // AggregationEngine aggregation;

        std::map<Category, RefreshCallback> refreshCallbacks;
        std::map<Category, uint32_t> lastRefreshTrigger;
};

} // namespace DataManagement

extern DataManagement::DataStore Data;

#endif /*__DATASTORE_HPP__*/
