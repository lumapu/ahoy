#ifndef __HISTORY_SUBSCRIBER_HPP__
#define __HISTORY_SUBSCRIBER_HPP__

#include <functional>

#include "IDataSubscriber.hpp"
#include "../DataStore.hpp"
#include "../SubscriptionTopic.hpp"

namespace DataManagement {

class HistorySubscriber : public IDataSubscriber {
    public: /* types */
        using SubscriptionCallback = std::function<void(std::map<SubscriptionTopic, DataPoint>&)>;

    public:
        HistorySubscriber(SubscriptionCallback onUpdate)
            : onUpdate { onUpdate }
        { }

        virtual ~HistorySubscriber() = default;

        void onDataUpdate(const SubscriptionTopic& topic, const DataPoint& point) override {
            // collect field from all inverters to calculate sum
            std::map<SubscriptionTopic, DataPoint> collection;

            SubscriptionTopic search = SubscriptionTopic::makeInverter(
                SubscriptionTopic::ALL,
                static_cast<AhoyLib::InverterCategory>(topic.subCategory),
                static_cast<AhoyLib::InverterField>(topic.field)
            );

            Data.getAllData(search, [this, &collection](const SubscriptionTopic& topic, const DataPoint& point) {
                collection[topic] = point;
            });

            onUpdate(collection);
        }

        void onCycleComplete(const SubscriptionTopic& topic) override {

        }

        SubscriberPriority getPriority() const override {
            return SubscriberPriority::Low;
        }

        std::vector<SubscriptionTopic> getSubscriptions() const override {
            #warning subscribe total values from aggregator once available!
            return {
                SubscriptionTopic(
                    SubscriptionTopic::Category::Inverter,
                    static_cast<uint8_t>(AhoyLib::InverterCategory::AcChannel),
                    static_cast<uint8_t>(AhoyLib::InverterField::Power),
                    SubscriptionTopic::ALL)
                , SubscriptionTopic(
                    SubscriptionTopic::Category::Inverter,
                    static_cast<uint8_t>(AhoyLib::InverterCategory::Total),
                    static_cast<uint8_t>(AhoyLib::InverterField::YieldDay),
                    SubscriptionTopic::ALL)
            };
        }

    private:
        SubscriptionCallback onUpdate;
};

} // namespace DataManagement

#endif /* __HISTORY_SUBSCRIBER_HPP__ */