#include "DataStore.hpp"
#include <Arduino.h>

#include "../utils/DebugPrint.hpp"

namespace DataManagement {

DataStore::DataStore(uint8_t maxInverters)
    : Component(Component::Type::DataStore)
    //: aggregation(registry, maxInverters)
{
}

void DataStore::loop() {
    uint32_t currentTime = millis();

    for (const auto& pair : refreshCallbacks) {
        Category category = pair.first;
        const RefreshCallback& callback = pair.second;

        auto triggerIt = lastRefreshTrigger.find(category);
        if (triggerIt != lastRefreshTrigger.end()) {
            uint32_t timeSinceLastTrigger = currentTime - triggerIt->second;
            if (timeSinceLastTrigger < MinRefreshInterval) {
                continue;
            }
        }

        // Create filter topic for this category
        Topic filter(static_cast<uint8_t>(category), Topic::ALL, Topic::ALL, Topic::ALL);
        std::vector<Topic> expiredKeys = registry.getExpiredKeys(currentTime, filter);

        if (!expiredKeys.empty()) {
            callback(category);
            lastRefreshTrigger[category] = currentTime;
        }
    }
}

void DataStore::clear() {
    registry.clear();
    lastRefreshTrigger.clear();
}

/*
void DataStore::beginInverterCycle() {
    aggregation.beginInverterCycle();
}

void DataStore::endInverterCycle() {
    aggregation.endInverterCycle();
}*/

void DataStore::setInverterData(uint8_t inverterId, AhoyLib::InverterCategory category, AhoyLib::InverterField field, float value) {
    //aggregation.updateInverter(inverterId, field, value);

    //Log.info("set: %d -> %d: %.2f", (uint8_t)category, (uint8_t)field, (float) value);

    SubscriptionTopic topic = SubscriptionTopic::makeInverter(inverterId, category, field);
    registry.update(topic, value, 5000);
}

void DataStore::setPowermeterData(SubscriptionTopic::PowermeterField field, float value) {
    Topic topic = Topic::makePowermeter(field);
    registry.update(topic, value, DataRegistry::DefaultTtlPowermeter);
}

void DataStore::setForecastData(SubscriptionTopic::ForecastField field, float value) {
    Topic topic = Topic::makeForecast(field);
    registry.update(topic, value, DataRegistry::DefaultTtlForecast);
}

void DataStore::setSystemData(SubscriptionTopic::SystemField field, float value) {
    Topic topic = Topic::makeSystem(field);
    registry.update(topic, value, DataRegistry::DefaultTtlSystem);
}

bool DataStore::getData(const SubscriptionTopic& topic, DataPoint& out) const {
    return registry.get(topic, out);
}

void DataStore::getAllData(const SubscriptionTopic& topic, DataRegistry::GetAllCb cb) const {
    registry.getAll(topic, cb);
}

bool DataStore::hasData(const SubscriptionTopic& topic) const {
    return registry.exists(topic);
}

bool DataStore::subscribe(IDataSubscriber* subscriber) {
    return registry.addSubscriber(subscriber);
}

bool DataStore::unsubscribe(IDataSubscriber* subscriber) {
    return registry.removeSubscriber(subscriber);
}

void DataStore::registerRefreshCallback(SubscriptionTopic::Category category, RefreshCallback callback) {
    refreshCallbacks[category] = callback;
}

void DataStore::unregisterRefreshCallback(SubscriptionTopic::Category category) {
    refreshCallbacks.erase(category);
    lastRefreshTrigger.erase(category);
}

size_t DataStore::getDataPointCount() const {
    return registry.size();
}

uint8_t DataStore::getActiveInverterCount() const {
    //return aggregation.getActiveInverterCount();
    return 0;
}

} // namespace DataManagement

// generate global instance
DataManagement::DataStore Data;