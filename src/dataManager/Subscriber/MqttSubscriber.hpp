#ifndef __MQTT_SUBSCRIBER_HPP__
#define __MQTT_SUBSCRIBER_HPP__

#include <functional>
#include <map>

#include "IDataSubscriber.hpp"
#include "../DataStore.hpp"
#include "../SubscriptionTopic.hpp"

namespace DataManagement {

class MqttSubscriber : public IDataSubscriber {
    public: /* types */
        using SubscriptionCallback = std::function<void(std::map<SubscriptionTopic, DataPoint>&)>;

    public:
        MqttSubscriber(SubscriptionCallback onUpdate)
            : onUpdate { onUpdate }
        { }

        virtual ~MqttSubscriber() = default;

        void onDataUpdate(const SubscriptionTopic& topic, const DataPoint& point) override {
            if(topic.field == static_cast<uint8_t>(AhoyLib::InverterField::PayloadComplete)) { // both inverter and invertersum
                onUpdate(data);
                data.clear();
            } else if(topic.category == static_cast<uint8_t>(SubscriptionTopic::Category::Inverter)
                || (topic.category == static_cast<uint8_t>(SubscriptionTopic::Category::InverterSum)))
            {
                if(topic.field != static_cast<uint8_t>(AhoyLib::InverterField::LastHeartbeat))
                    data[topic] = point;
            }
        }

        void getAllData() {
            std::map<SubscriptionTopic, DataPoint> collection;

            std::vector<SubscriptionTopic> subscriptions = getSubscriptions();
            for(auto search : subscriptions) {
                Data.getAllData(search, [this, &collection](const SubscriptionTopic& topic, const DataPoint& point) {
                    if((topic.field != static_cast<uint8_t>(AhoyLib::InverterField::PayloadComplete))) {
                        collection[topic] = point;
                    }
                });
            }

            onUpdate(collection);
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
                    SubscriptionTopic::ALL)
            };
        }

    private:
        SubscriptionCallback onUpdate;
        std::map<SubscriptionTopic, DataPoint> data;
};

} // namespace DataManagement

#endif /* __MQTT_SUBSCRIBER_HPP__ */