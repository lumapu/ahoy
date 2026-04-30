//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_HISTORY)

#include "History.hpp"
#include <LittleFS.h>
#include "utils/LittleFs.hpp"
#include "utils/Scheduler.hpp"
#if defined(ENABLE_UTIL_RTCMEMORY)
#include "utils/RTCmemory.h"
#endif

//#include "mbedtls/base64.h"

namespace {
    constexpr uint16_t kHistoryVersion = 2;
#if defined(ENABLE_UTIL_RTCMEMORY)
    constexpr uint32_t kRtcSaveIntervalPowerDayMs = 5UL * 60UL * 1000UL;
    constexpr uint32_t kRtcSaveIntervalYieldHourMs = 5UL * 60UL * 1000UL;
#endif

    struct HistoryFileHeader {
        uint16_t version;
    };

    static bool readExact(File &fp, uint8_t *data, size_t len) {
        return fp.read(data, len) == static_cast<int>(len);
    }

    static bool writeExact(File &fp, const uint8_t *data, size_t len) {
        return fp.write(data, len) == static_cast<int>(len);
    }
}


HistoryData::HistoryData(IApp *app, HmSystem *sys, OnUpdateEvent onUpdateEvent)
    : app {app}
    , sys {sys}

    , subscriber { [this](std::map<SubscriptionTopic, DataManagement::DataPoint>& data) { onDataUpdate(data); }}

    , curPwrDay {}
    , yieldHour {}

    , yieldDaySum {0.0}
    , lastHistoryTs {0}
    , yieldHourDayKey {0}
    , yieldHourCurrentHour {255}
    , yieldHourStartValue {0.0f}

    , powerGraphState {GraphState::NoTimeSync}
    , pwrGraphStartTime {0}
    , pwrGraphEndTime {0}
    , pwrGraphPeriod {0}
    , initialCalcDone {false}
    , periodDay24h {true}

    , onUpdateEvent {onUpdateEvent}
{
}

void HistoryData::setup(SettingDtu *config) {
    this->curPwrDay.refreshCycle = config->sendInterval;
    this->yieldHour.refreshCycle = 3600;
    this->yieldHour.reset();

#if defined(ENABLE_UTIL_RTCMEMORY)
    this->rtcRestored = restoreFromRtc();
    this->rtcBootLogAtMs = millis() + 30000;
    this->rtcDelayedLogDone = false;

    if (this->rtcRestored) {
        this->lastRtcSavePowerMs = millis();
        this->lastRtcSaveYieldMs = millis();
        Log.debug(DebugPrint::Function::History, "RTC, restore successful");
        Data.subscribe(&this->subscriber);
        return;
    }

    Log.debug(DebugPrint::Function::History, "RTC, no valid data");
#endif

    auto lock = LittleFs::instance().lock(2000);
    if (lock) {
        File fp = LittleFS.open(StoragePath, "rb");
        if(fp) {
            bool loaded = false;
            HistoryFileHeader header {};
            if(readExact(fp, reinterpret_cast<uint8_t*>(&header), sizeof(header))
                && (header.version == kHistoryVersion)) {
                loaded = readExact(fp,
                                   reinterpret_cast<uint8_t*>(this->curPwrDay.data.data()),
                                   DataLength * sizeof(uint16_t));

                loaded = loaded && readExact(fp,
                    reinterpret_cast<uint8_t*>(this->yieldHour.data.data()),
                    24 * sizeof(uint16_t));

                loaded = loaded && readExact(fp,
                    reinterpret_cast<uint8_t*>(&this->curPwrDay.lastTimestamp),
                    sizeof(this->curPwrDay.lastTimestamp));
                loaded = loaded && readExact(fp,
                    reinterpret_cast<uint8_t*>(&this->lastHistoryTs),
                    sizeof(this->lastHistoryTs));
                loaded = loaded && readExact(fp,
                    reinterpret_cast<uint8_t*>(&this->yieldDaySum),
                    sizeof(this->yieldDaySum));
                loaded = loaded && readExact(fp,
                    reinterpret_cast<uint8_t*>(&this->yieldHourDayKey),
                    sizeof(this->yieldHourDayKey));
                loaded = loaded && readExact(fp,
                    reinterpret_cast<uint8_t*>(&this->yieldHourCurrentHour),
                    sizeof(this->yieldHourCurrentHour));
                loaded = loaded && readExact(fp,
                    reinterpret_cast<uint8_t*>(&this->yieldHourStartValue),
                    sizeof(this->yieldHourStartValue));
            }

            if(!loaded) {
                this->yieldHour.reset();
                this->lastHistoryTs = 0;
                this->yieldDaySum = 0.0f;
                this->yieldHourDayKey = 0;
                this->yieldHourCurrentHour = 255;
                this->yieldHourStartValue = 0.0f;
            }

            fp.close();
            LittleFS.remove(StoragePath);
        }
    } else
        Log.error(DebugPrint::Function::History, "LFS lock timeout.");

    Data.subscribe(&this->subscriber);
}

void HistoryData::getHistoryValues(StorageType type, JsonObject obj) {
    obj["refresh"] = getPeriod(type);
    obj["lastValueTs"] = (type == StorageType::PowerDay) ? this->curPwrDay.lastTimestamp : this->lastHistoryTs;
    obj["yieldDay"] = ah::round2(this->yieldDaySum);

    if(type == StorageType::PowerDay) {
        obj["startTime"] = this->pwrGraphStartTime;
        obj["endTime"] = this->pwrGraphEndTime;
    }

    JsonArray data = obj.createNestedArray("value");
    getValues(type, data);
}


bool HistoryData::getLocalTime(uint32_t utcTs, struct tm &outTm) const {
    time_t ts = static_cast<time_t>(utcTs);
#if defined(ESP32) || defined(ESP8266) || defined(__unix__) || defined(__APPLE__)
    if(nullptr != localtime_r(&ts, &outTm))
        return true;
#endif

    time_t localTs = static_cast<time_t>(utcTs + this->app->getTimezoneOffset());
    struct tm *tmPtr = gmtime(&localTs);
    if(nullptr == tmPtr)
        return false;
    outTm = *tmPtr;
    return true;
}

bool HistoryData::isDataValid(void) {
    return ((0 != this->pwrGraphStartTime) && (0 != this->pwrGraphEndTime));
}

void HistoryData::backupToFile() {
    auto lock = LittleFs::instance().lock(2000);
    if (lock) {
        File fp = LittleFS.open(StoragePath, "wb");
        if(fp) {
            const HistoryFileHeader header {
                kHistoryVersion
            };

            bool ok = writeExact(fp, reinterpret_cast<const uint8_t*>(&header), sizeof(header));
            ok = ok && writeExact(fp,
                reinterpret_cast<const uint8_t*>(this->curPwrDay.data.data()),
                DataLength * sizeof(uint16_t));
            ok = ok && writeExact(fp,
                reinterpret_cast<const uint8_t*>(this->yieldHour.data.data()),
                24 * sizeof(uint16_t));
            ok = ok && writeExact(fp,
                reinterpret_cast<const uint8_t*>(&this->curPwrDay.lastTimestamp),
                sizeof(this->curPwrDay.lastTimestamp));
            ok = ok && writeExact(fp,
                reinterpret_cast<const uint8_t*>(&this->lastHistoryTs),
                sizeof(this->lastHistoryTs));
            ok = ok && writeExact(fp,
                reinterpret_cast<const uint8_t*>(&this->yieldDaySum),
                sizeof(this->yieldDaySum));
            ok = ok && writeExact(fp,
                reinterpret_cast<const uint8_t*>(&this->yieldHourDayKey),
                sizeof(this->yieldHourDayKey));
            ok = ok && writeExact(fp,
                reinterpret_cast<const uint8_t*>(&this->yieldHourCurrentHour),
                sizeof(this->yieldHourCurrentHour));
            ok = ok && writeExact(fp,
                reinterpret_cast<const uint8_t*>(&this->yieldHourStartValue),
                sizeof(this->yieldHourStartValue));
            fp.flush(); // write cached data to disk
            fp.close();

            if(!ok)
                Log.error(DebugPrint::Function::History, "history.bin write failed");
        }
    } else
        Log.error(DebugPrint::Function::History, "LFS lock timeout.");
}

void HistoryData::tickMidnight() {
    addValueDay(&this->curPwrDay, 0);
}

void HistoryData::onDataUpdate(std::map<SubscriptionTopic, DataManagement::DataPoint>& data) {
    if(!this->initialCalcDone)
        calcPeriodDay();

    uint32_t nowTs = Timer.getTimestamp();
#if defined(ENABLE_UTIL_RTCMEMORY)
    uint32_t nowMs = millis();
#endif

    for(auto& [topic, point] : data) {
        if(topic.field == static_cast<uint8_t>(AhoyLib::InverterField::Power)) {
            if((Timer.getTimestamp() - this->curPwrDay.lastTimestamp) >= this->curPwrDay.refreshCycle) {
                this->curPwrDay.lastTimestamp = Timer.getTimestamp();

                addValueDay(&this->curPwrDay, static_cast<uint16_t>(point.value));
#if defined(ENABLE_UTIL_RTCMEMORY)
                this->rtcPowerDirty = true;
#endif
                if(nullptr != onUpdateEvent)
                    onUpdateEvent(StorageType::PowerDay);
            }
        }
        else if(topic.field == static_cast<uint8_t>(AhoyLib::InverterField::YieldDay)) {
            this->yieldDaySum = point.value;
            this->lastHistoryTs = nowTs;
            this->yieldHour.lastTimestamp = nowTs;

            struct tm tmNow {};
            if(getLocalTime(nowTs, tmNow)) {
                uint32_t dayKey = (static_cast<uint32_t>(tmNow.tm_year + 1900) * 1000u) + static_cast<uint32_t>(tmNow.tm_yday);
                uint8_t hour = static_cast<uint8_t>(tmNow.tm_hour);

                if(this->yieldHourDayKey != dayKey) {
                    this->yieldHour.reset();
                    this->yieldHourDayKey = dayKey;
                    this->yieldHourCurrentHour = hour;
                    this->yieldHourStartValue = point.value;
                }
                else if(this->yieldHourCurrentHour == 255) {
                    float storedHourValue = this->yieldHour.data[hour];
                    this->yieldHourCurrentHour = hour;
                    this->yieldHourStartValue = point.value - storedHourValue;

                    if(this->yieldHourStartValue < 0.0f)
                        this->yieldHourStartValue = point.value;
                }

                if(this->yieldHourCurrentHour != hour) {
                    this->yieldHourCurrentHour = hour;
                    this->yieldHourStartValue = point.value;
                }

                float curHourYield = point.value - this->yieldHourStartValue;
                if(curHourYield < 0.0f)
                    curHourYield = 0.0f;

                uint16_t newHourValue = static_cast<uint16_t>(roundf(curHourYield));
                this->yieldHour.data[hour] = std::max(this->yieldHour.data[hour], newHourValue);

#if defined(ENABLE_UTIL_RTCMEMORY)
                this->rtcYieldDirty = true;
#endif
                if(nullptr != onUpdateEvent)
                    onUpdateEvent(StorageType::YieldHour);
            }
        }
    }

#if defined(ENABLE_UTIL_RTCMEMORY)
    if (!this->rtcDelayedLogDone && millis() >= this->rtcBootLogAtMs)
        this->rtcDelayedLogDone = true;

    if (this->rtcPowerDirty && ((nowMs - this->lastRtcSavePowerMs) >= kRtcSaveIntervalPowerDayMs)) {
        savePowerDayToRtc("cyclic_power_day");
        this->lastRtcSavePowerMs = nowMs;
        this->rtcPowerDirty = false;
    }
    if (this->rtcYieldDirty && ((nowMs - this->lastRtcSaveYieldMs) >= kRtcSaveIntervalYieldHourMs)) {
        saveYieldHourToRtc("cyclic_yield_hour");
        this->lastRtcSaveYieldMs = nowMs;
        this->rtcYieldDirty = false;
    }
#endif
}

void HistoryData::addValueDay(Storage *s, uint16_t value) {
    bool storeStartEndTimes = false;
    bool store_entry = false;
    uint32_t timestamp = Timer.getTimestamp();
    uint32_t pGraphStartTime = 0;
    uint32_t pGraphEndTime = 0;
    uint32_t localSecondsSinceMidnight = 0;

    struct tm tmNow {};
    if(getLocalTime(timestamp, tmNow)) {
        localSecondsSinceMidnight =
            (static_cast<uint32_t>(tmNow.tm_hour) * 3600u) +
            (static_cast<uint32_t>(tmNow.tm_min) * 60u) +
            static_cast<uint32_t>(tmNow.tm_sec);

        struct tm tmMidnight = tmNow;
        tmMidnight.tm_hour = 0;
        tmMidnight.tm_min = 0;
        tmMidnight.tm_sec = 0;

        time_t localMidnightTs = mktime(&tmMidnight);
        if(localMidnightTs != static_cast<time_t>(-1)) {
            pGraphStartTime = static_cast<uint32_t>(localMidnightTs);
            pGraphEndTime = pGraphStartTime + 86400u;
        } else {
            pGraphStartTime = timestamp - localSecondsSinceMidnight;
            pGraphEndTime = pGraphStartTime + 86400u;
        }
    } else {
        pGraphStartTime = timestamp - (timestamp % 86400u);
        pGraphEndTime = pGraphStartTime + 86400u;
    }

    switch (this->powerGraphState) {
        case GraphState::NoTimeSync:
            if ((pGraphStartTime > 0)
                && (pGraphEndTime > 0)      // wait until period data is available ...
                && (timestamp >= pGraphStartTime)
                && (timestamp < pGraphEndTime)) // and current time is in period
            {
                storeStartEndTimes = true;  // period was received -> store
                store_entry = true;
                this->powerGraphState = GraphState::InPeriod;
            }
            break;
        case GraphState::InPeriod:
            if (timestamp > this->pwrGraphEndTime)                             // check if end of day is reached ...
                this->powerGraphState = GraphState::Wait4NewPeriod;  // then wait for new period setting
            else
                store_entry = true;
            break;
        case GraphState::Wait4NewPeriod:
            if ((this->pwrGraphStartTime != pGraphStartTime) || (this->pwrGraphEndTime != pGraphEndTime)) { // wait until new time period was received ...
                storeStartEndTimes = true;                                            // and store it for next period
                this->powerGraphState = GraphState::Wait4Restart;
            }
            break;
        case GraphState::Wait4Restart:
            if ((timestamp >= this->pwrGraphStartTime) && (timestamp < this->pwrGraphEndTime)) { // wait until current time is in period again ...
                this->curPwrDay.reset();                                // then reset power graph data
                store_entry = true;
                this->powerGraphState = GraphState::InPeriod;
            }
            break;
    }

    // store start and end times of current time period and calculate period length
    if (storeStartEndTimes)
        calcPeriodDay();

    if (store_entry) {
        Log.debug(DebugPrint::Function::History, "addValueDay store_entry %d", value);
        uint16_t pgPos = static_cast<uint16_t>(localSecondsSinceMidnight * (DataLength - 1) / 86400u);
        s->listIdx = std::min(pgPos, static_cast<uint16_t>(DataLength - 1));
        Log.debug(DebugPrint::Function::History, "addValueDay store_entry idx=%d", s->listIdx);
        s->data[s->listIdx] = std::max(s->data[s->listIdx], value);  // update current datapoint to maximum of all seen values
        for(int i = ((s->listIdx + 1) % DataLength); i < (DataLength - 1); i++) {
            s->data[i] = 0; // clear all future values beginning from the most recent one
        }
    }
}

void HistoryData::calcPeriodDay() {
    uint32_t timestamp = Timer.getTimestamp();

    if(this->app->getSunrise() > 0)
        this->initialCalcDone = true;

    struct tm tmNow {};
    if(getLocalTime(timestamp, tmNow)) {
        struct tm tmMidnight = tmNow;
        tmMidnight.tm_hour = 0;
        tmMidnight.tm_min = 0;
        tmMidnight.tm_sec = 0;

        time_t localMidnightTs = mktime(&tmMidnight);
        if(localMidnightTs != static_cast<time_t>(-1)) {
            this->pwrGraphStartTime = static_cast<uint32_t>(localMidnightTs);
            this->pwrGraphEndTime = this->pwrGraphStartTime + 86400u;
        } else {
            uint32_t secondsSinceLocalMidnight =
                (static_cast<uint32_t>(tmNow.tm_hour) * 3600u) +
                (static_cast<uint32_t>(tmNow.tm_min) * 60u) +
                static_cast<uint32_t>(tmNow.tm_sec);

            this->pwrGraphStartTime = timestamp - secondsSinceLocalMidnight;
            this->pwrGraphEndTime = this->pwrGraphStartTime + 86400u;
        }
    } else {
        this->pwrGraphStartTime = timestamp - (timestamp % 86400u);
        this->pwrGraphEndTime = this->pwrGraphStartTime + 86400u;
    }

    this->pwrGraphPeriod = 86400u;

    if(this->pwrGraphPeriod > 0)
        this->curPwrDay.refreshCycle = static_cast<uint16_t>(this->pwrGraphPeriod / DataLength);
}

uint32_t HistoryData::getPeriod(StorageType type) {
    switch (type) {
        case StorageType::PowerDay:
            return this->curPwrDay.refreshCycle;
        case StorageType::YieldHour:
            return 3600;
    }
    return 0;
}

void HistoryData::getValues(StorageType type, JsonArray data) {
    Storage *storage;
    uint16_t offs = 0;
    switch (type) {
        default:
            [[fallthrough]];
        case StorageType::PowerDay:
            storage = &this->curPwrDay;
            data[0] = storage->data[0]; // first value stays absolute
            for (uint16_t i = 1; i < DataLength; i++) {
                data[i] = storage->data[i] - storage->data[i - 1];
            }
            return;
        case StorageType::YieldHour:
            storage = &this->yieldHour;
            for (uint16_t i = 0; i < 24; i++) {
                data[i] = storage->data[i];
            }
            return;
    }
}


#if defined(ENABLE_UTIL_RTCMEMORY)
bool HistoryData::restoreFromRtc() {
    bool restored = false;
    RTCmemory::instance().read([this, &restored](const RTCstorage& data) {
        std::copy_n(data.historyPowerDay.begin(), DataLength, this->curPwrDay.data.begin());
        std::copy_n(data.historyYieldHour.begin(), 24, this->yieldHour.data.begin());

        restored = true;
    });

    return restored;
}

void HistoryData::savePowerDayToRtc(const char *reason) {
    RTCmemory::instance().modify([this, reason](RTCstorage& data) {
        std::copy_n(this->curPwrDay.data.begin(), DataLength, data.historyPowerDay.begin());
    });
}

void HistoryData::saveYieldHourToRtc(const char *reason) {
    RTCmemory::instance().modify([this, reason](RTCstorage& data) {
        std::copy_n(this->yieldHour.data.begin(), 24, data.historyYieldHour.begin());
    });
}
#endif

#endif
