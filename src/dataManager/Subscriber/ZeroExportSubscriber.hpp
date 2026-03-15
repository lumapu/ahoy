#ifndef __ZEROEXPORT_SUBSCRIBER_HPP__
#define __ZEROEXPORT_SUBSCRIBER_HPP__

#if defined(ENABLE_PLUGIN_ZEROEXPORT)

#include <functional>

#include "IDataSubscriber.hpp"
#include "../DataStore.hpp"
#include "../SubscriptionTopic.hpp"

namespace DataManagement {

// automatially subscribes once inverter added / removed
class ZeroExportSubscriber : public IDataSubscriber {
    public: /* types */
        using SubscriptionInverterCallback = std::function<void(const uint8_t, const DataPoint&)>;
        using SubscriptionPowermeterCallback = std::function<void(const uint8_t, const SubscriptionTopic::PowermeterField, const DataPoint&)>;

    public:
        ZeroExportSubscriber(SubscriptionInverterCallback onUpdateInverter, SubscriptionPowermeterCallback onUpdatePowermeter)
            : onUpdateInverter { onUpdateInverter }
            , onUpdatePowermeter { onUpdatePowermeter }
        {
            #warning evtl. nur powermeter subscriben, die auch in der ze group sind (wie bei den Invertern)
            subscriptions.push_back(
                SubscriptionTopic(
                    static_cast<uint8_t>(SubscriptionTopic::Category::Powermeter),
                    0,
                    SubscriptionTopic::ALL,
                    SubscriptionTopic::ALL
                )
            );
        }

        virtual ~ZeroExportSubscriber() = default;

        void onDataUpdate(const SubscriptionTopic& topic, const DataPoint& point) override {
            if(topic.category == static_cast<uint8_t>(SubscriptionTopic::Category::Inverter))
                onUpdateInverter(topic.index, point);
            else
                onUpdatePowermeter(topic.index, static_cast<SubscriptionTopic::PowermeterField>(topic.field), point);
        }

        void addInverter(uint8_t id) {
            // check if already subscribed
            if(std::find_if(subscriptions.begin(), subscriptions.end(), [id](const SubscriptionTopic& t) {
                return t.index == id;
            }) == subscriptions.end()) {
                this->subscriptions.push_back(DataManagement::SubscriptionTopic::makeInverter(id, AhoyLib::InverterCategory::AcChannel, AhoyLib::InverterField::Power));
                //this->subscriptions.push_back(DataManagement::SubscriptionTopic::makeInverter(id, AhoyLib::InverterCategory::AcChannel, AhoyLib::InverterField::MaxPower));
                this->subscriptions.push_back(DataManagement::SubscriptionTopic::makeInverter(id, AhoyLib::InverterCategory::Status, AhoyLib::InverterField::ActivePowerControl));
            }

            // resubscribe to update the subscription list in the DataRegistry
            Data.unsubscribe(this);
            Data.subscribe(this);
        }

        void removeInverter(uint8_t id) {
            subscriptions.erase(std::remove_if(subscriptions.begin(), subscriptions.end(), [id](const SubscriptionTopic& t) {
                return (t.index == id && t.category == static_cast<uint8_t>(SubscriptionTopic::Category::Inverter));
            }), subscriptions.end());

            // resubscribe to update the subscription list in the DataRegistry
            Data.unsubscribe(this);
            Data.subscribe(this);
        }

        SubscriberPriority getPriority() const override {
            return SubscriberPriority::Critical;
        }

        std::vector<SubscriptionTopic> getSubscriptions() const override {
            return this->subscriptions;
        }

    private:
        SubscriptionInverterCallback onUpdateInverter;
        SubscriptionPowermeterCallback onUpdatePowermeter;
        std::vector<SubscriptionTopic> subscriptions;
};

} // namespace DataManagement

#endif /* ENABLE_PLUGIN_ZEROEXPORT */

#endif /* __ZEROEXPORT_SUBSCRIBER_HPP__ */