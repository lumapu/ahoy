//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_HISTORY)

#include "History.hpp"
#include <LittleFS.h>

HistoryData::HistoryData(IApp *app, HmSystem *sys, uint32_t *timestamp)
    : app {app}
    , sys {sys}
    , timestamp {timestamp}

    , curPwr {}
    , curPwrDay {}
    #if defined(ENABLE_HISTORY_YIELD_PER_DAY)
    , yieldDay {}
    #endif

    , dayStored {false}
    , maximumDay {0}
    , lastValueTs {0}

    , powerGraphState {GraphState::NoTimeSync}
    , pwrGraphStartTime {0}
    , pwrGraphEndTime {0}
    , pwrGraphPeriod {0}
{
}

void HistoryData::setup(SettingDtu *config) {
    this->curPwr.refreshCycle = config->sendInterval;
    this->curPwrDay.refreshCycle = config->sendInterval;
    #if defined(ENABLE_HISTORY_YIELD_PER_DAY)
    this->yieldDay.refreshCycle = 60;
    #endif

    File fp = LittleFS.open(StoragePath, "rb");
    if(fp) {
        uint8_t* ptr = reinterpret_cast<uint8_t*>(this->curPwrDay.data.data());
        fp.read(ptr, DataLength * sizeof(uint16_t));
        fp.close();
        LittleFS.remove(StoragePath);
    }
}

void HistoryData::tickerSecond() {
    float curPwr = 0;
    float yldDay = -0.1;
    uint32_t ts = 0;

    this->sys->loopThroughInverters([&curPwr, &yldDay, &ts] (Inverter *iv) {
        record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
        curPwr += iv->getChannelFieldValue(CH0, FLD_PAC, rec);
        yldDay += iv->getChannelFieldValue(CH0, FLD_YD, rec);
        if (rec->ts > ts)
            ts = rec->ts;
    });

    if ((++this->curPwr.loopCnt % this->curPwr.refreshCycle) == 0) {
        this->curPwr.loopCnt = 0;
        if (curPwr > 0) {
            this->lastValueTs = ts;
            addValue(&this->curPwr, roundf(curPwr));
            if (curPwr > this->maximumDay)
                this->maximumDay = roundf(curPwr);
        }
    }

    if ((++this->curPwrDay.loopCnt % this->curPwrDay.refreshCycle) == 0) {
        this->curPwrDay.loopCnt = 0;
        if (curPwr > 0) {
            this->lastValueTs = ts;
            addValueDay(&this->curPwrDay, roundf(curPwr));
        }
    }

    #if defined(ENABLE_HISTORY_YIELD_PER_DAY)
    if((++this->yieldDay.loopCnt % this->yieldDay.refreshCycle) == 0) {
        this->yieldDay.loopCnt = 0;
        if (*this->ts > this->app->getSunset()) {
            if ((!this->dayStored) && (yldDay > 0)) {
                addValue(&this->yieldDay, roundf(yldDay));
                this->dayStored = true;
            }
        } else if (*this->ts > this->app->getSunrise())
            this->dayStored = false;
    }
    #endif
}

uint16_t HistoryData::valueAt(StorageType type, uint16_t i) {
    Storage *s = nullptr;
    uint16_t idx=i;
    DPRINTLN(DBG_VERBOSE, F("valueAt ") + String((uint8_t)type) + " i=" + String(i));

    switch (type) {
        default:
            [[fallthrough]];
        case StorageType::Power:
            s = &this->curPwr;
            idx = (s->listIdx + i) % DataLength;
            break;
        case StorageType::PowerDay:
            s = &this->curPwrDay;
            break;
        #if defined(ENABLE_HISTORY_YIELD_PER_DAY)
        case StorageType::Yield:
            s = &this->yieldDay;
            idx = (s->listIdx + i) % DataLength;
            break;
        #endif
    }

    return (nullptr == s) ? 0 : s->data[idx];
}

bool HistoryData::isDataValid(void) {
    return ((0 != this->pwrGraphStartTime) && (0 != this->pwrGraphEndTime));
}

uint16_t HistoryData::getMaximumDay() {
    return this->maximumDay;
}

uint32_t HistoryData::getLastValueTs(StorageType type) {
    DPRINTLN(DBG_VERBOSE, F("getLastValueTs ") + String((uint8_t)type));
    if (type == StorageType::PowerDay)
        return this->pwrGraphEndTime;
    return this->lastValueTs;
}

uint32_t HistoryData::getPeriod(StorageType type) {
    DPRINTLN(DBG_VERBOSE, F("getPeriod ") + String((uint8_t)type));
    switch (type) {
        case StorageType::Power:
            return this->curPwr.refreshCycle;
            break;
        case StorageType::PowerDay:
            return this->pwrGraphPeriod / DataLength;
            break;
        case StorageType::Yield:
            return (60 * 60 * 24);  // 1 day
            break;
    }
    return 0;
}

void HistoryData::backupToFile() {
    File fp = LittleFS.open(StoragePath, "wb");
    if(fp) {
        uint8_t* ptr = reinterpret_cast<uint8_t*>(this->curPwrDay.data.data());
        fp.write(ptr, DataLength * sizeof(uint16_t));
        fp.close();
    }
}

#if defined(ENABLE_HISTORY_LOAD_DATA)
void HistoryData::addValue(StorageType historyType, uint8_t valueType, uint32_t value) {
    if (valueType < 2) {
        Storage *s = NULL;
        switch (historyType) {
            default:
                [[fallthrough]];
            case StorageType::Power:
                s = &this->curPwr;
                break;
            case StorageType::PowerDay:
                s = &this->curPwrDay;
                break;
            #if defined(ENABLE_HISTORY_YIELD_PER_DAY)
            case StorageType::Yield:
                s = &this->yieldDay;
                break;
            #endif
        }
        if (s) {
            if (0 == valueType)
                addValue(s, value);
            else {
                if (historyType == StorageType::Power)
                    s->refreshCycle = value;
                if (historyType == StorageType::PowerDay)
                    this->pwrGraphPeriod = value * DataLength;
            }
        }
        return;
    }
    if (2 == valueType) {
        if (historyType == StorageType::Power)
            this->lastValueTs = value;
        if (historyType == StorageType::PowerDay)
            this->pwrGraphEndTime = value;
    }
}
#endif

void HistoryData::addValue(Storage *s, uint16_t value) {
    s->data[s->listIdx] = value;
    s->listIdx = (s->listIdx + 1) % (DataLength);
}

void HistoryData::addValueDay(Storage *s, uint16_t value) {
    DPRINTLN(DBG_VERBOSE, F("addValueDay ") + String(value));
    bool storeStartEndTimes = false;
    bool store_entry = false;
    uint32_t pGraphStartTime = this->app->getSunrise();
    uint32_t pGraphEndTime = this->app->getSunset();
    uint32_t utcTs = this->app->getTimestamp();
    switch (this->powerGraphState) {
        case GraphState::NoTimeSync:
            if ((pGraphStartTime > 0)
                && (pGraphEndTime > 0)      // wait until period data is available ...
                && (utcTs >= pGraphStartTime)
                && (utcTs < pGraphEndTime)) // and current time is in period
            {
                storeStartEndTimes = true;  // period was received -> store
                store_entry = true;
                this->powerGraphState = GraphState::InPeriod;
            }
            break;
        case GraphState::InPeriod:
            if (utcTs > this->pwrGraphEndTime)                             // check if end of day is reached ...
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
            if ((utcTs >= this->pwrGraphStartTime) && (utcTs < this->pwrGraphEndTime)) { // wait until current time is in period again ...
                this->curPwrDay.reset();                                // then reset power graph data
                store_entry = true;
                this->powerGraphState = GraphState::InPeriod;
                this->curPwr.reset(); // also reset "last values" graph
                this->maximumDay = 0; // and the maximum of the (last) day
            }
            break;
    }

    // store start and end times of current time period and calculate period length
    if (storeStartEndTimes) {
        this->pwrGraphStartTime = pGraphStartTime;
        this->pwrGraphEndTime = pGraphEndTime;
        this->pwrGraphPeriod = pGraphEndTime - pGraphStartTime;  // time period of power graph in sec for scaling of x-axis
    }

    if (store_entry) {
        DPRINTLN(DBG_VERBOSE, F("addValueDay store_entry") + String(value));
        if (this->pwrGraphPeriod) {
            uint16_t pgPos = (utcTs - this->pwrGraphStartTime) * (DataLength - 1) / this->pwrGraphPeriod;
            s->listIdx = std::min(pgPos, (uint16_t)(DataLength - 1));
        } else
            s->listIdx = 0;
        DPRINTLN(DBG_VERBOSE, F("addValueDay store_entry idx=") + String(s->listIdx));
        s->data[s->listIdx] = std::max(s->data[s->listIdx], value);  // update current datapoint to maximum of all seen values
    }
}

#endif