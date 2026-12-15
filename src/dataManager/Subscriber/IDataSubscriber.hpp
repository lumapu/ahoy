//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __IDATASUBSCRIBER_HPP__
    #define __IDATASUBSCRIBER_HPP__

    #include <vector>
    #include "dataManager/DataPoint.hpp"

namespace DataManagement {

class IDataSubscriber {
    public:
        virtual ~IDataSubscriber() = default;

        virtual void onDataUpdate(const SubscriptionTopic& topic, const DataPoint& data) = 0;

        virtual SubscriberPriority getPriority() const                  = 0;
        virtual std::vector<SubscriptionTopic> getSubscriptions() const = 0;
};

inline bool compareSubscriberPriority(const IDataSubscriber* a, const IDataSubscriber* b) {
    return a->getPriority() < b->getPriority();
}

} // namespace DataManagement

#endif /*__IDATASUBSCRIBER_HPP__*/
