//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __ONLINESTATISTICSSUBSCRIBER_HPP__
    #define __ONLINESTATISTICSSUBSCRIBER_HPP__

    #if defined(ENABLE_UTIL_ONLINESTATISTICS)

        #include <functional>

        #include "dataManager/Subscriber/IDataSubscriber.hpp"
        #include "dataManager/DataStore.hpp"
        #include "dataManager/SubscriptionTopic.hpp"

namespace DataManagement {

class OnlineStatisticsSubscriber : public IDataSubscriber {
    public: /* types */
        using SubscriptionCallback = std::function<void(std::map<SubscriptionTopic, DataPoint>&&)>;

    public:
        OnlineStatisticsSubscriber(SubscriptionCallback onUpdate)
            : onUpdate {onUpdate} {}

        virtual ~OnlineStatisticsSubscriber() = default;

        void onDataUpdate(const SubscriptionTopic& topic, const DataPoint& point) override {
            std::map<SubscriptionTopic, DataPoint> collection {{topic, point}};
            onUpdate(std::move(collection));
        }

        SubscriberPriority getPriority() const override { return SubscriberPriority::Low; }

        std::vector<SubscriptionTopic> getSubscriptions() const override {
            return {SubscriptionTopic(SubscriptionTopic::Category::InverterSum,
                                      static_cast<uint8_t>(AhoyLib::InverterCategory::Total),
                                      static_cast<uint8_t>(AhoyLib::InverterField::YieldDay), SubscriptionTopic::ALL),
                    SubscriptionTopic(SubscriptionTopic::Category::InverterSum,
                                      static_cast<uint8_t>(AhoyLib::InverterCategory::Total),
                                      static_cast<uint8_t>(AhoyLib::InverterField::YieldTotal),
                                      SubscriptionTopic::ALL)};
        }

    private:
        SubscriptionCallback onUpdate;
};

} // namespace DataManagement

    #endif /* ENABLE_UTIL_ONLINESTATISTICS */

#endif /*__ONLINESTATISTICSSUBSCRIBER_HPP__*/
