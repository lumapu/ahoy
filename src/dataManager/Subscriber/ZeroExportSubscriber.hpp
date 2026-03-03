#ifndef __ZEROEXPORT_SUBSCRIBER_HPP__
#define __ZEROEXPORT_SUBSCRIBER_HPP__

#if defined(ENABLE_PLUGIN_ZEROEXPORT)

#include <functional>

#include "IDataSubscriber.hpp"
#include "../DataStore.hpp"
#include "../SubscriptionTopic.hpp"

namespace DataManagement {

class ZeroExportSubscriber : public IDataSubscriber {
    public: /* types */
        using SubscriptionCallback = std::function<void(const SubscriptionTopic& , DataPoint&)>;

    public:
        ZeroExportSubscriber(SubscriptionCallback onUpdate)
            : onUpdate { onUpdate }
        { }

        virtual ~ZeroExportSubscriber() = default;

        void onDataUpdate(const SubscriptionTopic& topic, const DataPoint& point) override {
            onUpdate({{topic, point}});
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

#endif /* ENABLE_PLUGIN_ZEROEXPORT */

#endif /* __ZEROEXPORT_SUBSCRIBER_HPP__ */