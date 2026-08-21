//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __AGGREGATORSUBSCRIBER_HPP__
#define __AGGREGATORSUBSCRIBER_HPP__

#include <algorithm>
#include <functional>
#include <map>
#include <vector>

#include "dataManager/Subscriber/IDataSubscriber.hpp"
#include "dataManager/DataStore.hpp"
#include "dataManager/SubscriptionTopic.hpp"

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
            SubscriptionTopic search = SubscriptionTopic::makeInverter(
                SubscriptionTopic::ALL,
                static_cast<AhoyLib::InverterCategory>(topic.subCategory),
                static_cast<AhoyLib::InverterField>(topic.field)
            );

            if(std::find(pendingAggregations.begin(), pendingAggregations.end(), search) == pendingAggregations.end())
                pendingAggregations.push_back(search);
        }

        void processPending() {
            if(pendingAggregations.empty())
                return;

            std::vector<SubscriptionTopic> pending;
            pending.swap(pendingAggregations);

            for(const auto& search : pending) {
                // collect field from all inverters to calculate sum
                std::map<SubscriptionTopic, DataPoint> collection;

                Data.getAllData(search, [&collection](const SubscriptionTopic& topic, const DataPoint& point) {
                    collection[topic] = point;
                });

                if(!collection.empty())
                    onUpdate(std::move(collection));
            }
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
        std::vector<SubscriptionTopic> pendingAggregations;
};

} // namespace DataManagement

#endif /*__AGGREGATORSUBSCRIBER_HPP__*/
