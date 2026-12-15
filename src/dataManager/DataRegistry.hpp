//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __DATAREGISTRY_HPP__
    #define __DATAREGISTRY_HPP__

    #include "dataManager/DataPoint.hpp"
    #include "dataManager/FlatMap.hpp"
    #include "dataManager/Subscriber/IDataSubscriber.hpp"
    #include <map>
    #include <memory>
    #include <vector>
    #include <functional>
    #include <freertos/FreeRTOS.h>
    #include <freertos/semphr.h>

namespace DataManagement {

class DataRegistry {
    public: /* types */
        static constexpr uint16_t DefaultTtlInverterData = 10;
        static constexpr uint16_t DefaultTtlPowermeter   = 15;
        static constexpr uint16_t DefaultTtlForecast     = 3600;
        static constexpr uint16_t DefaultTtlSystem       = 30;

        static constexpr uint8_t FactorResentTtl =
            10;                            // x times the TTL value needs to be passed before value will be resent
        static constexpr uint32_t Now = 1; // tells logic to take current timestamp

        using GetAllCb = std::function<void(const SubscriptionTopic&, const DataPoint&)>;

    private: /* types */
        struct SubscriberEntry {
                IDataSubscriber* subscriber;
                std::vector<SubscriptionTopic> subscriptions;
        };
        using SubscriberList = std::vector<SubscriberEntry>;

        static constexpr float ChangeThresholdWatt        = 1.0f;
        static constexpr float ChangeThresholdVolt        = 0.5f;
        static constexpr float ChangeThresholdAmp         = 0.1f;
        static constexpr float ChangeThresholdHz          = 0.1f;
        static constexpr float ChangeThresholdkWh         = 0.001f;
        static constexpr float ChangeThresholdWh          = 10.0f;
        static constexpr float ChangeThresholdTemp        = 0.5f;
        static constexpr float ChangeThresholdPct         = 1.0f;
        static constexpr float ChangeThresholdQAc         = 0.1f;
        static constexpr float ChangeThresholdPowerfactor = 0.1f;
        static constexpr float ChangeThresholdRssi        = 2.0f;

    public:
        DataRegistry();
        ~DataRegistry();

        DataRegistry(const DataRegistry&)            = delete;
        DataRegistry& operator=(const DataRegistry&) = delete;

        bool update(const SubscriptionTopic& topic, float value, uint32_t ttl, uint32_t currentTime = 0);
        bool get(const SubscriptionTopic& topic, DataPoint& out) const;
        void getAll(const SubscriptionTopic& topic, GetAllCb cb) const;
        bool exists(const SubscriptionTopic& topic) const;
        bool remove(const SubscriptionTopic& topic);

        bool addSubscriber(IDataSubscriber* subscriber);
        bool removeSubscriber(IDataSubscriber* subscriber);

        std::vector<SubscriptionTopic> getExpiredKeys(uint32_t currentTime,
                                                      const SubscriptionTopic& filter = SubscriptionTopic()) const;

        size_t size() const;
        void clear();

    private:
        void notifySubscribers(const SubscriptionTopic& topic, const DataPoint& data, bool withMutex = true) const;
        static void sortSubscribers(SubscriberList& list);
        bool hasValueChanged(AhoyLib::InverterField field, float oldValue, float newValue);

    private:
        FlatMap<SubscriptionTopic, DataPoint> data;
        std::shared_ptr<const SubscriberList> subscribers;
        mutable SemaphoreHandle_t mutex;
};

} // namespace DataManagement

#endif /*__DATAREGISTRY_HPP__*/
