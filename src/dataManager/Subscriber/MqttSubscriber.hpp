//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __MQTTSUBSCRIBER_HPP__
#define __MQTTSUBSCRIBER_HPP__

#include <functional>
#include <map>

#include "dataManager/Subscriber/IDataSubscriber.hpp"
#include "dataManager/DataStore.hpp"
#include "dataManager/SubscriptionTopic.hpp"

namespace DataManagement {

class MqttSubscriber : public IDataSubscriber {
    public: /* types */
        using SubscriptionCallback = std::function<void(std::map<SubscriptionTopic, DataPoint>&&)>;

    public:
        MqttSubscriber(SubscriptionCallback onUpdate)
            : onUpdate { onUpdate }
        { }

        virtual ~MqttSubscriber() = default;

        void onDataUpdate(const SubscriptionTopic& topic, const DataPoint& point) override {
            if(topic.field == static_cast<uint8_t>(AhoyLib::InverterField::PayloadComplete)) { // both inverter and inverter-sum
                onUpdate(std::move(data));
                data.clear();
            } else if(topic.category == static_cast<uint8_t>(SubscriptionTopic::Category::Inverter)
                || (topic.category == static_cast<uint8_t>(SubscriptionTopic::Category::InverterSum))
                || (topic.category == static_cast<uint8_t>(SubscriptionTopic::Category::InverterInfo)))
            {
                data[topic] = point;
            }
        }

        void getAllData(SubscriptionCallback cb = nullptr) {
            std::map<SubscriptionTopic, DataPoint> collection;

            std::vector<SubscriptionTopic> subscriptions = getSubscriptions();
            for(auto search : subscriptions) {
                Data.getAllData(search, [this, &collection](const SubscriptionTopic& topic, const DataPoint& point) {
                    if((topic.field != static_cast<uint8_t>(AhoyLib::InverterField::PayloadComplete))) {
                        collection[topic] = point;
                    }
                });

                if(collection.size() > 10) {
                    if(nullptr == cb)
                        onUpdate(std::move(collection));
                    else
                        cb(std::move(collection));

                    collection.clear();
                }
            }

            if(nullptr == cb)
                onUpdate(std::move(collection));
            else
                cb(std::move(collection));
        }

        SubscriberPriority getPriority() const override {
            return SubscriberPriority::Low;
        }

        std::vector<SubscriptionTopic> getSubscriptions() const override {
            return {
                SubscriptionTopic(
                    static_cast<uint8_t>(SubscriptionTopic::Category::Inverter),
                    SubscriptionTopic::ALL,
                    SubscriptionTopic::ALL,
                    SubscriptionTopic::ALL),
                SubscriptionTopic(
                    static_cast<uint8_t>(SubscriptionTopic::Category::InverterSum),
                    SubscriptionTopic::ALL,
                    SubscriptionTopic::ALL,
                    SubscriptionTopic::ALL),
                SubscriptionTopic(
                    static_cast<uint8_t>(SubscriptionTopic::Category::InverterInfo),
                    SubscriptionTopic::ALL,
                    SubscriptionTopic::ALL,
                    SubscriptionTopic::ALL)
            };
        }

    private:
        SubscriptionCallback onUpdate;
        std::map<SubscriptionTopic, DataPoint> data;
};

} // namespace DataManagement

#endif /*__MQTTSUBSCRIBER_HPP__*/
