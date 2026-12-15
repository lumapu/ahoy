//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "dataManager/DataStore.hpp"
#include <Arduino.h>

#include "utils/DebugPrint.hpp"
#include "utils/Scheduler.hpp"

namespace DataManagement {

DataStore::DataStore(uint8_t maxInverters)
    : Component(Component::Type::DataStore) {}

uint32_t DataStore::loop() {
    if (this->refreshCallbacks.empty())
        return 0;

    const uint32_t nowMs  = millis();
    const uint32_t nowSec = Timer.getTimestamp();

    for (const auto& pair : refreshCallbacks) {
        Category category               = pair.first;
        const RefreshCallback& callback = pair.second;

        auto triggerIt = lastRefreshTrigger.find(category);
        if (triggerIt != lastRefreshTrigger.end()) {
            uint32_t timeSinceLastTrigger = nowMs - triggerIt->second;
            if (timeSinceLastTrigger < MinRefreshInterval) {
                continue;
            }
        }

        // Create filter topic for this category
        Topic filter(static_cast<uint8_t>(category), Topic::ALL, Topic::ALL, Topic::ALL);
        std::vector<Topic> expiredKeys = registry.getExpiredKeys(nowSec, filter);

        if (!expiredKeys.empty()) {
            callback(category);
            lastRefreshTrigger[category] = nowMs;
        }
    }
    return 0;
}

void DataStore::clear() {
    registry.clear();
    lastRefreshTrigger.clear();
}
void DataStore::set(const SubscriptionTopic& topic, float value, uint16_t ttl) {
    registry.update(topic, value, ttl, DataRegistry::Now);
}

void DataStore::setInverterData(uint8_t inverterId, AhoyLib::InverterCategory category, AhoyLib::InverterField field,
                                float value, uint32_t ts, uint16_t ttl) {
    SubscriptionTopic topic = SubscriptionTopic::makeInverter(inverterId, category, field);
    registry.update(topic, value, ttl, ts);
}

void DataStore::setAggregationData(const SubscriptionTopic& topic, float value, uint32_t ts) {
    SubscriptionTopic newTopic = topic;

    newTopic.category = static_cast<uint8_t>(SubscriptionTopic::Category::InverterSum);
    newTopic.index    = DataManagement::SubscriptionTopic::ALL;
    registry.update(newTopic, value, DataRegistry::DefaultTtlInverterData, ts);
}

void DataStore::setForecastData(uint8_t hour, uint8_t field, float value, uint32_t ts) {
    SubscriptionTopic topic;

    topic.category = static_cast<uint8_t>(SubscriptionTopic::Category::Forecast);
    topic.field    = field;
    topic.index    = hour;
    registry.update(topic, value, DataRegistry::DefaultTtlInverterData, ts);
}

bool DataStore::getData(const SubscriptionTopic& topic, DataPoint& out) const { return registry.get(topic, out); }

void DataStore::getAllData(const SubscriptionTopic& topic, DataRegistry::GetAllCb cb) const {
    registry.getAll(topic, cb);
}

bool DataStore::hasData(const SubscriptionTopic& topic) const { return registry.exists(topic); }

bool DataStore::subscribe(IDataSubscriber* subscriber) { return registry.addSubscriber(subscriber); }

bool DataStore::unsubscribe(IDataSubscriber* subscriber) { return registry.removeSubscriber(subscriber); }

void DataStore::registerRefreshCallback(SubscriptionTopic::Category category, RefreshCallback callback) {
    refreshCallbacks[category] = callback;
}

void DataStore::unregisterRefreshCallback(SubscriptionTopic::Category category) {
    refreshCallbacks.erase(category);
    lastRefreshTrigger.erase(category);
}

size_t DataStore::getDataPointCount() const { return registry.size(); }

uint8_t DataStore::getActiveInverterCount() const {
    // return aggregation.getActiveInverterCount();
    return 0;
}

} // namespace DataManagement

// generate global instance
DataManagement::DataStore Data;
