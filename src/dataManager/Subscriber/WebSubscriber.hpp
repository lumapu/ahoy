//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __WEBSUBSCRIBER_HPP__
#define __WEBSUBSCRIBER_HPP__

#include <functional>
#include <map>

#include "dataManager/Subscriber/IDataSubscriber.hpp"
#include "dataManager/DataStore.hpp"
#include "dataManager/SubscriptionTopic.hpp"

namespace DataManagement {

class WebSubscriber : public IDataSubscriber {
    public: /* types */
        using SubscriptionCallback = std::function<void(std::map<SubscriptionTopic, DataPoint>&&)>;

    public:
        WebSubscriber(SubscriptionCallback onUpdate)
            : onUpdate { onUpdate }
        { }

        virtual ~WebSubscriber() = default;

        void onDataUpdate(const SubscriptionTopic& topic, const DataPoint& point) override {
            if(topic.field == static_cast<uint8_t>(AhoyLib::InverterField::PayloadComplete)) {
                onUpdate(std::move(data));
                data.clear();
            } else if((topic.category ==  static_cast<uint8_t>(SubscriptionTopic::Category::Inverter))
                    || (topic.category ==  static_cast<uint8_t>(SubscriptionTopic::Category::InverterSum))) {
                data[topic] = point;
            }
        }

        void getAllData() {
            std::map<SubscriptionTopic, DataPoint> collection;

            for(auto& search : getSubscriptions()) {
                Data.getAllData(search, [this, &collection](const SubscriptionTopic& topic, const DataPoint& point) {
                    if((topic.field != static_cast<uint8_t>(AhoyLib::InverterField::PayloadComplete))) {
                        collection[topic] = point;
                    }
                });
            }

            onUpdate(std::move(collection));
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
                    SubscriptionTopic::Category::InverterSum,
                    static_cast<uint8_t>(AhoyLib::InverterCategory::AcChannel),
                    static_cast<uint8_t>(AhoyLib::InverterField::MaxPower),
                    SubscriptionTopic::ALL)
            };
        }

    private:
        SubscriptionCallback onUpdate;
        std::map<SubscriptionTopic, DataPoint> data;
};

} // namespace DataManagement

#endif /*__WEBSUBSCRIBER_HPP__*/
