//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_HISTORY)

#include "History.hpp"
#include <LittleFS.h>
#include "utils/LittleFs.hpp"
#include "utils/Scheduler.hpp"

//#include "mbedtls/base64.h"

HistoryData::HistoryData(IApp *app, HmSystem *sys, OnUpdateEvent onUpdateEvent)
    : app {app}
    , sys {sys}

    , subscriber {
        {
            SubscriptionTopic(
                SubscriptionTopic::Category::Inverter,
                static_cast<uint8_t>(AhoyLib::InverterCategory::AcChannel),
                static_cast<uint8_t>(AhoyLib::InverterField::Power),
                SubscriptionTopic::ALL)
            , SubscriptionTopic(
                SubscriptionTopic::Category::Inverter,
                static_cast<uint8_t>(AhoyLib::InverterCategory::Total),
                static_cast<uint8_t>(AhoyLib::InverterField::YieldDay),
                SubscriptionTopic::ALL)
        },
        [this](std::map<SubscriptionTopic, DataManagement::DataPoint>& data) { onDataUpdate(data); }
    }

    , curPwrDay {}
    #if defined(ENABLE_PLUGIN_HISTORY_YIELD_PER_DAY)
    , yieldDay {}
    #endif

    , acPowerSum {0.0}
    , yieldDaySum {0.0}
    , dayStored {false}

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
    #if defined(ENABLE_PLUGIN_HISTORY_YIELD_PER_DAY)
    this->yieldDay.refreshCycle = 60;
    #endif

    auto lock = LittleFs::instance().lock(2000);
    if (lock) {
        File fp = LittleFS.open(StoragePath, "rb");
        if(fp) {
            uint8_t* ptr = reinterpret_cast<uint8_t*>(this->curPwrDay.data.data());
            fp.read(ptr, DataLength * sizeof(uint16_t));
            fp.close();
            LittleFS.remove(StoragePath);
        }
    } else
        Log.error("LFS lock timeout.");

    Data.subscribe(&this->subscriber);
}

void HistoryData::getHistoryValues(StorageType type, JsonObject obj) {
    obj["refresh"] = getPeriod(type);
    obj["lastValueTs"] = this->pwrGraphEndTime;
    obj["yld"] = ah::round2(this->yieldDaySum);

    JsonArray data = obj.createNestedArray("value");
    getValues(type, data);
}

bool HistoryData::isDataValid(void) {
    return ((0 != this->pwrGraphStartTime) && (0 != this->pwrGraphEndTime));
}

void HistoryData::backupToFile() {
    auto lock = LittleFs::instance().lock(2000);
    if (lock) {
        File fp = LittleFS.open(StoragePath, "wb");
        if(fp) {
            uint8_t* ptr = reinterpret_cast<uint8_t*>(this->curPwrDay.data.data());
            fp.write(ptr, DataLength * sizeof(uint16_t));
            fp.close();
            fp.flush(); // write cached data to disk
        }
    } else
        Log.error("LFS lock timeout.");
}

void HistoryData::onDataUpdate(std::map<SubscriptionTopic, DataManagement::DataPoint>& data) {
    if(!this->initialCalcDone)
        calcPeriodDay();

    bool firstPower = true;
    bool firstYield = true;
    for(auto& [topic, point] : data) {
        if(topic.field == static_cast<uint8_t>(AhoyLib::InverterField::Power)) {
            this->acPowerSum = (firstPower) ? point.value : this->acPowerSum + point.value;
            firstPower = false;
        }
        else if(topic.field == static_cast<uint8_t>(AhoyLib::InverterField::YieldDay)) {
            this->yieldDaySum = (firstYield) ? point.value : this->yieldDaySum + point.value;
            firstYield = false;
        }
    }

    if (this->acPowerSum > 0) {
        if((Timer.getTimestamp() - this->curPwrDay.lastTimestamp) >= this->curPwrDay.refreshCycle) {
            this->curPwrDay.lastTimestamp = Timer.getTimestamp();

            addValueDay(&this->curPwrDay, static_cast<uint16_t>(this->acPowerSum));
            if(nullptr != onUpdateEvent)
                onUpdateEvent(StorageType::PowerDay);
        }
    }

    #if defined(ENABLE_PLUGIN_HISTORY_YIELD_PER_DAY)
    if(this->yieldDaySum > 0) {
        if(((++(this->yieldDay.loopCnt)) % this->yieldDay.refreshCycle) == 0) {
            this->yieldDay.loopCnt = 0;
            if (*this->ts > this->app->getSunset()) {
                if ((!this->dayStored) && (yldDay > 0)) {
                    addValue(&this->yieldDay, roundf(yldDay));
                    this->dayStored = true;
                    if(nullptr != onUpdateEvent)
                        onUpdateEvent(StorageType::Yield);
                }
            } else if (*this->ts > this->app->getSunrise())
                this->dayStored = false;
        }
    }
    #endif
}

void HistoryData::addValueDay(Storage *s, uint16_t value) {
    bool storeStartEndTimes = false;
    bool store_entry = false;
    uint32_t timestamp = Timer.getTimestamp();
    uint32_t pGraphStartTime = (this->periodDay24h) ? (timestamp - (timestamp % 86400)) : this->app->getSunrise();
    uint32_t pGraphEndTime = (this->periodDay24h) ? (this->pwrGraphStartTime + 86400) : this->app->getSunset();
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
        if (this->pwrGraphPeriod) {
            uint16_t pgPos = static_cast<uint16_t>((timestamp - this->pwrGraphStartTime) * (DataLength - 1) / this->pwrGraphPeriod);
            s->listIdx = std::min(pgPos, (uint16_t)(DataLength - 1));
        } else
            s->listIdx = 0;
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

    if(this->periodDay24h) {
        this->pwrGraphStartTime = timestamp - (timestamp % 86400);
        this->pwrGraphEndTime = this->pwrGraphStartTime + 86400;
    } else {
        this->pwrGraphStartTime = this->app->getSunrise();
        this->pwrGraphEndTime = this->app->getSunset();
    }
    this->pwrGraphPeriod = this->pwrGraphEndTime - this->pwrGraphStartTime;

    if(this->pwrGraphPeriod > 0)
        this->curPwrDay.refreshCycle = static_cast<uint16_t>(this->pwrGraphPeriod / DataLength);
}

uint32_t HistoryData::getPeriod(StorageType type) {
    switch (type) {
        case StorageType::PowerDay:
            return this->curPwrDay.refreshCycle;
            break;
        case StorageType::Yield:
            return (60 * 60 * 24);  // 1 day
            break;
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
            break;
        #if defined(ENABLE_PLUGIN_HISTORY_YIELD_PER_DAY)
        case StorageType::Yield:
            storage = &this->yieldDay;
            offs = storage->listIdx;
            break;
        #endif
    }

    data[0] = storage->data[(0 + offs) % DataLength]; // first value stays absolute
    for (uint16_t i = 1; i < DataLength; i++) {
        data[i] = storage->data[(i + offs) % DataLength] - storage->data[(i - 1 + offs) % DataLength];
    }
}

#endif