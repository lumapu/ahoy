#ifndef __DATA_SUBSCRIBER_HPP__
#define __DATA_SUBSCRIBER_HPP__

#include "DataPoint.hpp"
#include <vector>

namespace DataManagement {

class IDataSubscriber {
    public:
        virtual ~IDataSubscriber() = default;

        virtual void onDataUpdate(const SubscriptionTopic& topic, const DataPoint& data) = 0;
        virtual void onCycleComplete(const SubscriptionTopic& topic) {
            (void)topic;
        }

        virtual SubscriberPriority getPriority() const = 0;
        virtual std::vector<SubscriptionTopic> getSubscriptions() const = 0;
    };

    inline bool compareSubscriberPriority(const IDataSubscriber* a, const IDataSubscriber* b) {
        return a->getPriority() < b->getPriority();
    }

} // namespace DataManagement

#endif // __DATA_SUBSCRIBER_HPP__