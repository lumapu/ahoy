//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __HISTORYSUBSCRIBER_HPP__
#define __HISTORYSUBSCRIBER_HPP__

#include <functional>

#include "dataManager/Subscriber/IDataSubscriber.hpp"
#include "dataManager/DataStore.hpp"
#include "dataManager/SubscriptionTopic.hpp"

#include "plugins/forecast/Forecast.hpp"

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
            std::map<SubscriptionTopic, DataPoint> collection;
            collection[topic] = point;
            onUpdate(collection);
        }

        SubscriberPriority getPriority() const override {
            return SubscriberPriority::Low;
        }

        std::vector<SubscriptionTopic> getSubscriptions() const override {
            return {
                SubscriptionTopic(
                    SubscriptionTopic::Category::InverterSum,
                    static_cast<uint8_t>(AhoyLib::InverterCategory::Total),
                    static_cast<uint8_t>(AhoyLib::InverterField::YieldTotal),
                    SubscriptionTopic::ALL),
#if defined(ENABLE_PLUGIN_FORECAST)
                SubscriptionTopic(
                    SubscriptionTopic::Category::Forecast,
                    SubscriptionTopic::ALL,
                    static_cast<uint8_t>(Forecast::ForecastField::Hourly),
                    SubscriptionTopic::ALL),
#endif /*ENABLE_PLUGIN_FORECAST*/
                    SubscriptionTopic(
                    SubscriptionTopic::Category::Powermeter,
                    SubscriptionTopic::ALL,
                    SubscriptionTopic::ALL,
                    // static_cast<uint8_t>(Powermeter_DataField::EnergyImport),
                    SubscriptionTopic::ALL)
            };
        }

    private:
        SubscriptionCallback onUpdate;
};

} // namespace DataManagement

#endif /*__HISTORYSUBSCRIBER_HPP__*/
