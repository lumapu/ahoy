//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_HISTORY)

#include "History.hpp"
#include <LittleFS.h>

HistoryData::HistoryData(IApp *app, HmSystem *sys, uint32_t *timestamp, OnUpdateEvent onUpdateEvent)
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
    , initialCalcDone {false}

    , onUpdateEvent {onUpdateEvent}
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

    if(!this->initialCalcDone)
        calcPeriodDay();

    this->sys->loopThroughInverters([&curPwr, &yldDay, &ts] (Inverter *iv) {
        record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
        curPwr += iv->getChannelFieldValue(CH0, FLD_PAC, rec);
        yldDay += iv->getChannelFieldValue(CH0, FLD_YD, rec);
        if (rec->ts > ts)
            ts = rec->ts;
    });

    if (((++(this->curPwr.loopCnt)) % this->curPwr.refreshCycle) == 0) {
        this->curPwr.loopCnt = 0;
        if (curPwr > 0) {
            this->lastValueTs = ts;
            addValue(&this->curPwr, roundf(curPwr));
            if (curPwr > this->maximumDay)
                this->maximumDay = roundf(curPwr);
            if(nullptr != onUpdateEvent)
                onUpdateEvent(StorageType::Power);
        }
    }

    if (((++(this->curPwrDay.loopCnt)) % this->curPwrDay.refreshCycle) == 0) {
        this->curPwrDay.loopCnt = 0;
        if (curPwr > 0) {
            this->lastValueTs = ts;
            addValueDay(&this->curPwrDay, roundf(curPwr));
            if(nullptr != onUpdateEvent)
                onUpdateEvent(StorageType::PowerDay);
        }
    }

    #if defined(ENABLE_HISTORY_YIELD_PER_DAY)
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

void HistoryData::addValue(Storage *s, uint16_t value) {
    s->data[s->listIdx] = value;
    s->listIdx = (s->listIdx + 1) % (DataLength);
}

void HistoryData::addValueDay(Storage *s, uint16_t value) {
    bool storeStartEndTimes = false;
    bool store_entry = false;
    uint32_t pGraphStartTime = this->app->getSunrise();
    uint32_t pGraphEndTime = this->app->getSunset();
    switch (this->powerGraphState) {
        case GraphState::NoTimeSync:
            if ((pGraphStartTime > 0)
                && (pGraphEndTime > 0)      // wait until period data is available ...
                && (*timestamp >= pGraphStartTime)
                && (*timestamp < pGraphEndTime)) // and current time is in period
            {
                storeStartEndTimes = true;  // period was received -> store
                store_entry = true;
                this->powerGraphState = GraphState::InPeriod;
            }
            break;
        case GraphState::InPeriod:
            if (*timestamp > this->pwrGraphEndTime)                             // check if end of day is reached ...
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
            if ((*timestamp >= this->pwrGraphStartTime) && (*timestamp < this->pwrGraphEndTime)) { // wait until current time is in period again ...
                this->curPwrDay.reset();                                // then reset power graph data
                store_entry = true;
                this->powerGraphState = GraphState::InPeriod;
                this->curPwr.reset(); // also reset "last values" graph
                this->maximumDay = 0; // and the maximum of the (last) day
            }
            break;
    }

    // store start and end times of current time period and calculate period length
    if (storeStartEndTimes)
        calcPeriodDay();

    if (store_entry) {
        DPRINTLN(DBG_VERBOSE, F("addValueDay store_entry") + String(value));
        if (this->pwrGraphPeriod) {
            uint16_t pgPos = (*timestamp - this->pwrGraphStartTime) * (DataLength - 1) / this->pwrGraphPeriod;
            s->listIdx = std::min(pgPos, (uint16_t)(DataLength - 1));
        } else
            s->listIdx = 0;
        DPRINTLN(DBG_VERBOSE, F("addValueDay store_entry idx=") + String(s->listIdx));
        s->data[s->listIdx] = std::max(s->data[s->listIdx], value);  // update current datapoint to maximum of all seen values
    }
}

void HistoryData::calcPeriodDay() {
    if(this->app->getSunrise() > 0)
        this->initialCalcDone = true;
    this->pwrGraphStartTime = this->app->getSunrise();
    this->pwrGraphEndTime = this->app->getSunset();
    this->pwrGraphPeriod = this->pwrGraphEndTime - this->pwrGraphStartTime;
}

#endif