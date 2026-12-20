//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __ZEROEXPORTSUBSCRIBER_HPP__
    #define __ZEROEXPORTSUBSCRIBER_HPP__

    #if defined(ENABLE_PLUGIN_ZEROEXPORT)

        #include <functional>

        #include "dataManager/Subscriber/IDataSubscriber.hpp"
        #include "dataManager/DataStore.hpp"
        #include "dataManager/SubscriptionTopic.hpp"

namespace DataManagement {

// automatially subscribes once inverter added / removed
class ZeroExportSubscriber : public IDataSubscriber {
    public: /* types */
        using SubscriptionInverterCallback = std::function<void(const uint8_t, const AhoyLib::InverterCategory,
                                                                const AhoyLib::InverterField, const DataPoint&)>;
        using SubscriptionPowermeterCallback =
            std::function<void(const uint8_t, const Powermeter_DataField, const DataPoint&)>;

    public:
        ZeroExportSubscriber(SubscriptionInverterCallback onUpdateInverter,
                             SubscriptionPowermeterCallback onUpdatePowermeter)
            : onUpdateInverter {onUpdateInverter}
            , onUpdatePowermeter {onUpdatePowermeter} {
            // TODO: evtl. nur powermeter subscriben, die auch in der ze group sind (wie bei den Invertern)
            subscriptions.push_back(SubscriptionTopic(static_cast<uint8_t>(SubscriptionTopic::Category::Powermeter), 0,
                                                      SubscriptionTopic::ALL, SubscriptionTopic::ALL));
        }

        virtual ~ZeroExportSubscriber() = default;

        void onDataUpdate(const SubscriptionTopic& topic, const DataPoint& point) override {
            if (topic.category == static_cast<uint8_t>(SubscriptionTopic::Category::Inverter))
                onUpdateInverter(topic.index, static_cast<AhoyLib::InverterCategory>(topic.subCategory),
                                 static_cast<AhoyLib::InverterField>(topic.field), point);
            else
                onUpdatePowermeter(topic.index, static_cast<Powermeter_DataField>(topic.field), point);
        }

        void addInverter(uint8_t id) {
            // check if already subscribed
            if (std::find_if(subscriptions.begin(), subscriptions.end(),
                             [id](const SubscriptionTopic& t) { return t.index == id; }) == subscriptions.end()) {
                this->subscriptions.push_back(DataManagement::SubscriptionTopic::makeInverter(
                    id, AhoyLib::InverterCategory::AcChannel, AhoyLib::InverterField::Power));
                this->subscriptions.push_back(DataManagement::SubscriptionTopic::makeInverter(
                    id, AhoyLib::InverterCategory::AcChannel, AhoyLib::InverterField::Voltage));
                this->subscriptions.push_back(DataManagement::SubscriptionTopic::makeInverter(
                    id, AhoyLib::InverterCategory::Status, AhoyLib::InverterField::ActivePowerControl));
                this->subscriptions.push_back(DataManagement::SubscriptionTopic::makeInverter(
                    id, AhoyLib::InverterCategory::Status, AhoyLib::InverterField::Temperature));
                this->subscriptions.push_back(DataManagement::SubscriptionTopic::makeInverter(
                    id, AhoyLib::InverterCategory::DcChannel1, AhoyLib::InverterField::Voltage));
            }

            // resubscribe to update the subscription list in the DataRegistry
            Data.unsubscribe(this);
            Data.subscribe(this);
        }

        void removeInverter(uint8_t id) {
            subscriptions.erase(
                std::remove_if(subscriptions.begin(), subscriptions.end(),
                               [id](const SubscriptionTopic& t) {
                                   return (t.index == id &&
                                           t.category == static_cast<uint8_t>(SubscriptionTopic::Category::Inverter));
                               }),
                subscriptions.end());

            // resubscribe to update the subscription list in the DataRegistry
            Data.unsubscribe(this);
            Data.subscribe(this);
        }

        SubscriberPriority getPriority() const override { return SubscriberPriority::Critical; }

        std::vector<SubscriptionTopic> getSubscriptions() const override { return this->subscriptions; }

    private:
        SubscriptionInverterCallback onUpdateInverter;
        SubscriptionPowermeterCallback onUpdatePowermeter;
        std::vector<SubscriptionTopic> subscriptions;
};

} // namespace DataManagement

    #endif /* ENABLE_PLUGIN_ZEROEXPORT */

#endif /*__ZEROEXPORTSUBSCRIBER_HPP__*/
