//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "dataManager/DataRegistry.hpp"
#include <Arduino.h>
#include <algorithm>

#include "utils/Scheduler.hpp"
#include "utils/DebugPrint.hpp"

namespace DataManagement {

DataRegistry::DataRegistry()
    : subscribers {std::make_shared<const SubscriberList>()} {
    mutex = xSemaphoreCreateMutex();
}

DataRegistry::~DataRegistry() { vSemaphoreDelete(mutex); }

bool DataRegistry::update(const SubscriptionTopic& topic, float value, uint32_t ttl, uint32_t currentTime) {
    if (currentTime == 1)
        currentTime = Timer.getTimestamp();

    if (xSemaphoreTake(mutex, portMAX_DELAY) != pdTRUE)
        return false;

    bool valueChanged = false;
    bool isNewKey     = false;

    auto it = data.find(topic);
    if (it != data.end()) {
        DataPoint& existing = it->second;

        // Check for value change
        if ((topic.category == static_cast<uint8_t>(SubscriptionTopic::Category::Inverter)) ||
            (topic.category == static_cast<uint8_t>(SubscriptionTopic::Category::InverterSum))) {
            auto field   = static_cast<AhoyLib::InverterField>(topic.field);
            valueChanged = hasValueChanged(field, existing.value, value);
        } else
            valueChanged = (existing.value != value);

        existing.timestamp = currentTime;
        existing.ttl       = ttl;

        if (valueChanged) {
            existing.value               = value;
            existing.lastChangeTimestamp = currentTime;
            existing.wasResent           = false;
        } else {
            uint32_t ts = Timer.getTimestamp();

            if (existing.ttl != DataPoint::Infinity) {
                if (existing.lastChangeTimestamp <= (ts - existing.ttl * FactorResentTtl)) {
                    existing.wasResent           = true;
                    existing.lastChangeTimestamp = ts;
                    valueChanged                 = true; // send new value to subscribers
                }
            }
        }
    } else {
        isNewKey     = true;
        valueChanged = true;

        DataPoint newPoint;
        newPoint.value               = value;
        newPoint.timestamp           = currentTime;
        newPoint.lastChangeTimestamp = currentTime;
        newPoint.ttl                 = ttl;

        // Log.info("set: %d -> %d: %.2f", (uint8_t)topic.field, (uint8_t)topic.subCategory, (float) newPoint.value);
        data[topic] = newPoint;
    }

    DataPoint notifyData = data[topic];

    xSemaphoreGive(mutex);

    if (valueChanged || isNewKey)
        notifySubscribers(topic, notifyData);

    return true;
}

bool DataRegistry::get(const SubscriptionTopic& topic, DataPoint& out) const {
    if (xSemaphoreTake(mutex, portMAX_DELAY) != pdTRUE)
        return false;

    auto it    = data.find(topic);
    bool found = (it != data.end());

    if (found) {
        out = it->second;
    }

    xSemaphoreGive(mutex);

    return found;
}

void DataRegistry::getAll(const SubscriptionTopic& triggerTopic, GetAllCb cb) const {
    if (xSemaphoreTake(mutex, portMAX_DELAY) != pdTRUE)
        return;

    for (const auto& [topic, dataPoint] : data) {
        if (!topic.matches(triggerTopic))
            continue;

        cb(topic, dataPoint);
        yield();
    }

    xSemaphoreGive(mutex);
}

bool DataRegistry::exists(const SubscriptionTopic& topic) const {
    if (xSemaphoreTake(mutex, portMAX_DELAY) != pdTRUE)
        return false;

    bool found = (data.find(topic) != data.end());

    xSemaphoreGive(mutex);

    return found;
}

bool DataRegistry::remove(const SubscriptionTopic& topic) {
    if (xSemaphoreTake(mutex, portMAX_DELAY) != pdTRUE)
        return false;

    size_t removed = data.erase(topic);

    xSemaphoreGive(mutex);

    return removed > 0;
}

bool DataRegistry::addSubscriber(IDataSubscriber* subscriber) {
    if (subscriber == nullptr)
        return false;

    if (xSemaphoreTake(mutex, portMAX_DELAY) != pdTRUE)
        return false;

    // Check if already registered
    for (const auto& entry : *subscribers) {
        if (entry.subscriber == subscriber) {
            xSemaphoreGive(mutex);
            return false;
        }
    }

    auto list = std::make_shared<SubscriberList>(*subscribers);
    list->reserve(list->size() + 1);

    SubscriberEntry entry;
    entry.subscriber    = subscriber;
    entry.subscriptions = subscriber->getSubscriptions();

    list->push_back(std::move(entry));
    sortSubscribers(*list);
    subscribers = std::move(list);

    xSemaphoreGive(mutex);

    return true;
}

bool DataRegistry::removeSubscriber(IDataSubscriber* subscriber) {
    if (subscriber == nullptr)
        return false;

    if (xSemaphoreTake(mutex, portMAX_DELAY) != pdTRUE)
        return false;

    auto it = std::find_if(subscribers->begin(), subscribers->end(),
                           [subscriber](const SubscriberEntry& entry) { return entry.subscriber == subscriber; });

    bool found = (it != subscribers->end());

    if (found) {
        auto list = std::make_shared<SubscriberList>();
        list->reserve(subscribers->size() - 1);
        for (const auto& entry : *subscribers) {
            if (entry.subscriber != subscriber)
                list->push_back(entry);
        }
        subscribers = std::move(list);
    }

    xSemaphoreGive(mutex);

    return found;
}

std::vector<SubscriptionTopic> DataRegistry::getExpiredKeys(uint32_t currentTime,
                                                            const SubscriptionTopic& filter) const {
    std::vector<SubscriptionTopic> expiredKeys;

    if (xSemaphoreTake(mutex, portMAX_DELAY) != pdTRUE)
        return expiredKeys;

    bool useFilter = (filter.category != 0);

    for (const auto& pair : data) {
        const SubscriptionTopic& topic = pair.first;
        const DataPoint& data          = pair.second;

        if (useFilter && !topic.matches(filter))
            continue;

        if (data.isExpired(currentTime))
            expiredKeys.push_back(topic);
    }

    xSemaphoreGive(mutex);

    return expiredKeys;
}

size_t DataRegistry::size() const {
    if (xSemaphoreTake(mutex, portMAX_DELAY) != pdTRUE)
        return 0;

    size_t count = data.size();

    xSemaphoreGive(mutex);

    return count;
}

void DataRegistry::clear() {
    if (xSemaphoreTake(mutex, portMAX_DELAY) != pdTRUE)
        return;

    data.clear();

    xSemaphoreGive(mutex);
}

void DataRegistry::notifySubscribers(const SubscriptionTopic& topic, const DataPoint& data, bool withMutex) const {
    if (withMutex) {
        if (xSemaphoreTake(mutex, portMAX_DELAY) != pdTRUE)
            return;
    }

    std::shared_ptr<const SubscriberList> list = subscribers;

    if (withMutex)
        xSemaphoreGive(mutex);

    for (const auto& entry : *list) {
        for (const auto& subscription : entry.subscriptions) {
            if (topic.matches(subscription)) {
                entry.subscriber->onDataUpdate(topic, data);
                break; // Only notify once per subscriber
            }
        }
    }
}

void DataRegistry::sortSubscribers(SubscriberList& list) {
    std::sort(list.begin(), list.end(), [](const SubscriberEntry& a, const SubscriberEntry& b) {
        return compareSubscriberPriority(a.subscriber, b.subscriber);
    });
}

bool DataRegistry::hasValueChanged(AhoyLib::InverterField field, float oldValue, float newValue) {
    using Field = AhoyLib::InverterField;

    if ((field == Field::YieldTotal) && (oldValue > 0.0f) && (newValue < oldValue))
        return false;

    // Always propagate an explicit reset to zero
    if ((newValue == 0.0f) && (oldValue != 0.0f))
        return true;

    float delta = std::abs(newValue - oldValue);

    switch (field) {
        case Field::Power:
            [[fallthrough]];
        case Field::MaxPower:
            return delta >= ChangeThresholdWatt;

        case Field::Voltage:
            return delta >= ChangeThresholdVolt;

        case Field::Current:
            return delta >= ChangeThresholdAmp;

        case Field::Frequency:
            return delta >= ChangeThresholdHz;

        case Field::YieldDay:
            return delta >= ChangeThresholdWh;
        case Field::YieldTotal:
            return delta >= ChangeThresholdkWh;

        case Field::Temperature:
            [[fallthrough]];
        case Field::MaxTemperature:
            return delta >= ChangeThresholdTemp;

        case Field::Irradiation:
            return delta >= ChangeThresholdPct;

        case Field::ActivePowerControl:
            [[fallthrough]];
        case Field::Efficiency:
            return delta >= ChangeThresholdPct;

        case Field::QAc:
            return delta >= ChangeThresholdQAc;

        case Field::Powerfactor:
            return delta >= ChangeThresholdPowerfactor;

        case Field::AlarmId:
            return delta > 0;

        case Field::Rssi:
            return delta >= ChangeThresholdRssi;

        case Field::PowerState:
            return oldValue != newValue;

        // always changed
        case Field::PayloadComplete:
            [[fallthrough]];
        default:
            return true;
    }
}

} // namespace DataManagement
