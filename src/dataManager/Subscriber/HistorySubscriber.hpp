#ifndef __HISTORY_SUBSCRIBER_HPP__
#define __HISTORY_SUBSCRIBER_HPP__

#include <functional>

#include "IDataSubscriber.hpp"
#include "../DataStore.hpp"
#include "../SubscriptionTopic.hpp"

namespace DataManagement {

class HistorySubscriber : public IDataSubscriber {
    public: /* types */
        using SubscriptionCallback = std::function<void(const SubscriptionTopic& topic, const DataPoint& point)>;

    public:
        HistorySubscriber(std::vector<SubscriptionTopic> subscriptions, SubscriptionCallback onUpdate)
            : subscriptions{ subscriptions }
            , onUpdate { onUpdate }
        { }

        virtual ~HistorySubscriber() = default;

        void onDataUpdate(const SubscriptionTopic& topic, const DataPoint& point) override {
            onUpdate(topic, point);
        }

        void onCycleComplete(const SubscriptionTopic& topic) override {

        }

        SubscriberPriority getPriority() const override {
            return SubscriberPriority::Low;
        }

        std::vector<SubscriptionTopic> getSubscriptions() const override {
            return this->subscriptions;
        }

    private:
        std::vector<SubscriptionTopic> subscriptions;
        SubscriptionCallback onUpdate;
};

} // namespace DataManagement

#endif /* __HISTORY_SUBSCRIBER_HPP__ */