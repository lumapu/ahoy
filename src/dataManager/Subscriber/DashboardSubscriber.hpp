//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __DASHBOARDSUBSCRIBER_HPP__
#define __DASHBOARDSUBSCRIBER_HPP__

#include <functional>

#include "dataManager/Subscriber/IDataSubscriber.hpp"
#include "dataManager/DataStore.hpp"
#include "dataManager/SubscriptionTopic.hpp"

namespace DataManagement {

class DashboardSubscriber : public IDataSubscriber {
    public: /* types */
        using SubscriptionCallback = std::function<void(std::map<SubscriptionTopic, DataPoint>&&)>;

    public:
        DashboardSubscriber(SubscriptionCallback onUpdate)
            : onUpdate { onUpdate }
        { }

        virtual ~DashboardSubscriber() = default;

        void onDataUpdate(const SubscriptionTopic& topic, const DataPoint& point) override {
            std::map<SubscriptionTopic, DataPoint> collection {{topic, point}};
            onUpdate(std::move(collection));
        }

        void getAllData() {
            std::map<SubscriptionTopic, DataPoint> collection;

            SubscriptionTopic search = SubscriptionTopic::makeInverter(
                SubscriptionTopic::ALL,
                AhoyLib::InverterCategory::All,
                AhoyLib::InverterField::All
            );

            Data.getAllData(search, [this, &collection](const SubscriptionTopic& topic, const DataPoint& point) {
                if((topic.subCategory == static_cast<uint8_t>(AhoyLib::InverterCategory::AcChannel))
                    && (topic.field == static_cast<uint8_t>(AhoyLib::InverterField::Power))) {
                        collection[topic] = point;
                } else if((topic.subCategory == static_cast<uint8_t>(AhoyLib::InverterCategory::Total))
                    && (topic.field == static_cast<uint8_t>(AhoyLib::InverterField::YieldDay))) {
                        collection[topic] = point;
                } else if((topic.field == static_cast<uint8_t>(AhoyLib::InverterField::PowerState))
                    || (topic.field == static_cast<uint8_t>(AhoyLib::InverterField::LastHeartbeat))) {
                    collection[topic] = point;
                }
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
                    static_cast<uint8_t>(AhoyLib::InverterCategory::Total),
                    static_cast<uint8_t>(AhoyLib::InverterField::YieldDay),
                    SubscriptionTopic::ALL),
                SubscriptionTopic(
                    SubscriptionTopic::Category::Inverter,
                    static_cast<uint8_t>(AhoyLib::InverterCategory::Status),
                    static_cast<uint8_t>(AhoyLib::InverterField::PowerState),
                    SubscriptionTopic::ALL),
                SubscriptionTopic(
                    SubscriptionTopic::Category::Inverter,
                    static_cast<uint8_t>(AhoyLib::InverterCategory::Status),
                    static_cast<uint8_t>(AhoyLib::InverterField::LastHeartbeat),
                    SubscriptionTopic::ALL)
            };
        }

    private:
        SubscriptionCallback onUpdate;
};

} // namespace DataManagement

#endif /*__DASHBOARDSUBSCRIBER_HPP__*/
