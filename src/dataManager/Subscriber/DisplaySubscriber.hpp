//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __DISPLAYSUBSCRIBER_HPP__
    #define __DISPLAYSUBSCRIBER_HPP__

    #if defined(ENABLE_PLUGIN_DISPLAY)

        #include <functional>

        #include "dataManager/Subscriber/IDataSubscriber.hpp"
        #include "dataManager/DataStore.hpp"
        #include "dataManager/SubscriptionTopic.hpp"

namespace DataManagement {

class DisplaySubscriber : public IDataSubscriber {
    public: /* types */
        using SubscriptionCallback = std::function<void(std::map<SubscriptionTopic, DataPoint>&&)>;

    public:
        DisplaySubscriber(SubscriptionCallback onUpdate)
            : onUpdate {onUpdate} {}

        virtual ~DisplaySubscriber() = default;

        void onDataUpdate(const SubscriptionTopic& topic, const DataPoint& point) override {
            std::map<SubscriptionTopic, DataPoint> collection {{topic, point}};
            onUpdate(std::move(collection));
        }

        void getAllData(SubscriptionCallback cb = nullptr) {
            std::map<SubscriptionTopic, DataPoint> collection;

            std::vector<SubscriptionTopic> subscriptions = getSubscriptions();
            for (auto search : subscriptions) {
                Data.getAllData(search, [this, &collection](const SubscriptionTopic& topic, const DataPoint& point) {
                    collection[topic] = point;
                });
            }

            if (nullptr == cb)
                onUpdate(std::move(collection));
            else
                cb(std::move(collection));
        }

        SubscriberPriority getPriority() const override { return SubscriberPriority::Low; }

        std::vector<SubscriptionTopic> getSubscriptions() const override {
            return {SubscriptionTopic(SubscriptionTopic::Category::InverterSum,
                                      static_cast<uint8_t>(AhoyLib::InverterCategory::AcChannel),
                                      static_cast<uint8_t>(AhoyLib::InverterField::Power), SubscriptionTopic::ALL),
                    SubscriptionTopic(SubscriptionTopic::Category::InverterSum,
                                      static_cast<uint8_t>(AhoyLib::InverterCategory::Total),
                                      static_cast<uint8_t>(AhoyLib::InverterField::YieldDay), SubscriptionTopic::ALL),
                    SubscriptionTopic(SubscriptionTopic::Category::InverterSum,
                                      static_cast<uint8_t>(AhoyLib::InverterCategory::Total),
                                      static_cast<uint8_t>(AhoyLib::InverterField::YieldTotal), SubscriptionTopic::ALL),
                    SubscriptionTopic(SubscriptionTopic::Category::Inverter,
                                      static_cast<uint8_t>(AhoyLib::InverterCategory::Status),
                                      static_cast<uint8_t>(AhoyLib::InverterField::Rssi), SubscriptionTopic::ALL),
                    SubscriptionTopic(SubscriptionTopic::Category::InverterSum,
                                      static_cast<uint8_t>(AhoyLib::InverterCategory::Total),
                                      static_cast<uint8_t>(AhoyLib::InverterField::NumberOfActiveInverters),
                                      SubscriptionTopic::ALL)};
        }

    private:
        SubscriptionCallback onUpdate;
};

} // namespace DataManagement

    #endif /*ENABLE_PLUGIN_DISPLAY*/

#endif /*__DISPLAYSUBSCRIBER_HPP__*/
