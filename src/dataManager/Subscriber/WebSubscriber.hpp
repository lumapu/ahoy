#ifndef __WEB_SUBSCRIBER_HPP__
#define __WEB_SUBSCRIBER_HPP__

#include <functional>

#include "../IDataSubscriber.hpp"
#include "../DataStore.hpp"
#include "../SubscriptionTopic.hpp"

#include "../../utils/DebugPrint.hpp"

namespace DataManagement {

class WebSubscriber : public IDataSubscriber {
    public: /* types */
        using SubscriptionCallback = std::function<void(std::map<SubscriptionTopic, DataPoint>&)>;

    public:
        WebSubscriber(SubscriptionCallback onUpdate)
            : onUpdate { onUpdate }
        { }

        virtual ~WebSubscriber() = default;

        void onDataUpdate(const SubscriptionTopic& topic, const DataPoint& point) override {
            //Log.info("onDataUpdate %2d %2d: %.2f", (uint8_t) topic.field, (uint8_t) topic.subCategory, point.value);

            if(topic.field == static_cast<uint8_t>(AhoyLib::InverterField::PayloadComplete)) {
                onUpdate(data);
                data.clear();
            } else if(topic.category ==  static_cast<uint8_t>(SubscriptionTopic::Category::Inverter))
                data[topic] = point;
        }

        void getAllData() {
            std::map<SubscriptionTopic, DataPoint> collection;

            SubscriptionTopic search = SubscriptionTopic::makeInverter(
                SubscriptionTopic::ALL,
                AhoyLib::InverterCategory::All,
                AhoyLib::InverterField::All
            );

            Data.getAllData(search, [this, &collection](const SubscriptionTopic& topic, const DataPoint& point) {
                if((topic.field != static_cast<uint8_t>(AhoyLib::InverterField::PayloadComplete))) {
                    collection[topic] = point;
                }
            });

            onUpdate(collection);
        }

        void onCycleComplete(const SubscriptionTopic& topic) override {
            Log.info("onCycleComplete");
        }

        SubscriberPriority getPriority() const override {
            return SubscriberPriority::Low;
        }

        std::vector<SubscriptionTopic> getSubscriptions() const override {
            return {
                SubscriptionTopic(static_cast<uint8_t>(SubscriptionTopic::Category::Inverter),
                    SubscriptionTopic::ALL, SubscriptionTopic::ALL, SubscriptionTopic::ALL)
            };
        }

    private:
        SubscriptionCallback onUpdate;
        std::map<SubscriptionTopic, DataPoint> data;
};

} // namespace DataManagement

#endif /* __WEB_SUBSCRIBER_HPP__ */