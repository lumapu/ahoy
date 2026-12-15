//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __RESTAPIHELPER_HPP__
    #define __RESTAPIHELPER_HPP__

    #include <functional>
    #include <map>

    #include "dataManager/DataStore.hpp"
    #include "dataManager/SubscriptionTopic.hpp"

namespace DataManagement {

class RestApiHelper {
    public: /* types */
        using SubscriptionCallback = std::function<void(std::map<SubscriptionTopic, DataPoint>&&)>;

    public:
        RestApiHelper()          = default;
        virtual ~RestApiHelper() = default;

        void getInverter(uint8_t id, SubscriptionCallback cb) {
            std::map<SubscriptionTopic, DataPoint> collection;

            SubscriptionTopic search = SubscriptionTopic(static_cast<uint8_t>(SubscriptionTopic::Category::Inverter),
                                                         SubscriptionTopic::ALL, SubscriptionTopic::ALL, id);

            Data.getAllData(search, [this, &collection](const SubscriptionTopic& topic, const DataPoint& point) {
                collection[topic] = point;
            });

            cb(std::move(collection));
        }
};

} // namespace DataManagement

#endif /*__RESTAPIHELPER_HPP__*/
