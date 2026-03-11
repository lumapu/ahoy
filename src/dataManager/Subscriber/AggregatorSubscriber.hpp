#ifndef __AGGREGATOR_SUBSCRIBER_HPP__
#define __AGGREGATOR_SUBSCRIBER_HPP__

#include <functional>
#include <map>

#include "IDataSubscriber.hpp"
#include "../DataStore.hpp"
#include "../SubscriptionTopic.hpp"

namespace DataManagement {

class AggregatorSubscriber : public IDataSubscriber {
    public: /* types */
        using SubscriptionCallback = std::function<void(std::map<SubscriptionTopic, DataPoint>&&)>;

    public:
        AggregatorSubscriber(SubscriptionCallback onUpdate)
            : onUpdate { onUpdate }
        { }

        virtual ~AggregatorSubscriber() = default;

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

            onUpdate(std::move(collection));
        }

        SubscriberPriority getPriority() const override {
            return SubscriberPriority::Low;
        }

        std::vector<SubscriptionTopic> getSubscriptions() const override {
            return {
                SubscriptionTopic(
                    SubscriptionTopic::Category::Inverter,
                    static_cast<uint8_t>(AhoyLib::InverterCategory::AcChannel),
                    static_cast<uint8_t>(AhoyLib::InverterField::Power),
                    SubscriptionTopic::ALL),
                SubscriptionTopic(
                    SubscriptionTopic::Category::Inverter,
                    static_cast<uint8_t>(AhoyLib::InverterCategory::AcChannel),
                    static_cast<uint8_t>(AhoyLib::InverterField::MaxPower),
                    SubscriptionTopic::ALL),
                SubscriptionTopic(
                    SubscriptionTopic::Category::Inverter,
                    static_cast<uint8_t>(AhoyLib::InverterCategory::Total),
                    static_cast<uint8_t>(SubscriptionTopic::ALL), // YieldDay, YieldTotal, PowerDc
                    SubscriptionTopic::ALL),
                SubscriptionTopic(
                    SubscriptionTopic::Category::Inverter,
                    static_cast<uint8_t>(AhoyLib::InverterCategory::Status),
                    static_cast<uint8_t>(AhoyLib::InverterField::PowerState),
                    SubscriptionTopic::ALL),
                SubscriptionTopic(
                    SubscriptionTopic::Category::Inverter,
                    static_cast<uint8_t>(AhoyLib::InverterCategory::Status),
                    static_cast<uint8_t>(AhoyLib::InverterField::PayloadComplete),
                    SubscriptionTopic::ALL),
                SubscriptionTopic(
                    SubscriptionTopic::Category::Inverter,
                    static_cast<uint8_t>(AhoyLib::InverterCategory::Status),
                    static_cast<uint8_t>(AhoyLib::InverterField::Rssi),
                    SubscriptionTopic::ALL)
            };
        }

    private:
        SubscriptionCallback onUpdate;
};

} // namespace DataManagement

#endif /* __AGGREGATOR_SUBSCRIBER_HPP__ */