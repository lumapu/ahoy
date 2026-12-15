//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "utils/Scheduler.hpp"
#include "utils/DebugPrint.hpp"
#include "utils/SemaphoreLock.hpp"

Scheduler::Scheduler()
    : Component(Component::Type::Scheduler)

    , timestamp {0}
    , uptime {0}
    , tsMillis {0}

    , ticker {}
    , tickerInUse {}
    , msTicker {}
    , msTickerInUse {}
    , localMillis {0}
    , prevMillis {0}
    , diff {0}
    , diffSeconds {0}
    , fastTicker {false}
    , tickerMutexBuffer {}
    , tickerMutex {nullptr} {
    this->tickerMutex = xSemaphoreCreateMutexStatic(&this->tickerMutexBuffer);
}

void Scheduler::setup() {
    this->prevMillis = millis();
    this->tsMillis   = this->prevMillis % 1000;
    resetTicker();
}

uint32_t Scheduler::loop(void) {
    this->localMillis = millis();

    // Millisecond-granularity tickers are checked every loop() iteration, independent of the second-tick logic below
    checkMsTimer();

    this->diff = this->localMillis - this->prevMillis;
    if (this->diff < 1000) {
        bool fast;
        {
            SemaphoreLock lock(this->tickerMutex);
            fast             = this->fastTicker;
            this->fastTicker = false;
        }
        if (fast) {
            this->diffSeconds = 0;
            checkTicker();
        }
        return 0;
    }

    this->diffSeconds = 1;
    if (this->diff < 2000)
        this->prevMillis += 1000;
    else {
        if (this->localMillis < this->prevMillis) { // overflow
            this->diff = this->localMillis;
            if (this->diff < 1000)
                return 0;
        }
        this->diffSeconds = this->diff / 1000;
        this->prevMillis += (this->diffSeconds * 1000);
    }

    this->uptime += this->diffSeconds;
    this->timestamp += this->diffSeconds;
    this->tsMillis = this->prevMillis % 1000;
    checkTicker();

    return 0;
}

uint8_t Scheduler::once(Callback cb, uint32_t timeout, std::string_view name) {
    return addTicker(cb, timeout, 0, false, name);
}

uint8_t Scheduler::onceAt(Callback cb, uint32_t timestamp, std::string_view name) {
    return addTicker(cb, timestamp, 0, true, name);
}

uint8_t Scheduler::every(Callback cb, uint32_t interval, std::string_view name) {
    return addTicker(cb, interval, interval, false, name);
}

uint8_t Scheduler::every(Callback cb, TimeStep interval, std::string_view name) {
    return addTicker(cb, static_cast<uint32_t>(interval), static_cast<uint32_t>(interval), false, name);
}

uint8_t Scheduler::everySec(Callback cb, std::string_view name) { return every(cb, TimeStep::Second, name); }

uint8_t Scheduler::everyMin(Callback cb, std::string_view name) { return every(cb, TimeStep::Minute, name); }

uint8_t Scheduler::everyHour(Callback cb, std::string_view name) { return every(cb, TimeStep::Hour, name); }

uint8_t Scheduler::every12h(Callback cb, std::string_view name) { return every(cb, TimeStep::HalfDay, name); }

uint8_t Scheduler::everyDay(Callback cb, std::string_view name) { return every(cb, TimeStep::Day, name); }

// returns InvalidId on success, if accidentally the id is written from return type
uint8_t Scheduler::cancelTimer(uint8_t id) {
    SemaphoreLock lock(this->tickerMutex);
    if (id < MaxNumberOfTickers && this->tickerInUse[id]) {
        this->tickerInUse[id] = false;
        return InvalidTimerId;
    }
    return id; // in failure return the provided ID
}

uint8_t Scheduler::registerMsTimer(Callback cb, uint32_t timeoutMs) { return addMsTimer(cb, timeoutMs, false); }

uint8_t Scheduler::registerMsTimer(uint32_t timeoutMs) { return addMsTimer(nullptr, timeoutMs, true); }

bool Scheduler::unregisterMsTimer(uint8_t id) {
    if (id < MaxNumberOfMsTickers) {
        this->msTickerInUse[id] = false;
        return true;
    }
    return false;
}

bool Scheduler::startMsTimer(uint8_t id, uint32_t timeoutMs) {
    if (id < MaxNumberOfMsTickers && this->msTickerInUse[id]) {
        this->msTicker[id].active  = true;
        this->msTicker[id].elapsed = false;
        this->msTicker[id].endTime = millis() + timeoutMs;
        return true;
    }
    return false;
}

bool Scheduler::stopMsTimer(uint8_t id, bool fire) {
    if (id < MaxNumberOfMsTickers && this->msTickerInUse[id]) {
        if (fire) {
            this->msTicker[id].endTime = this->localMillis;
            this->msTicker[id].active  = true;
        } else {
            this->msTicker[id].active = false;
        }
        return true;
    }
    return false;
}

bool Scheduler::isMsTimerElapsed(uint8_t id) {
    if (id >= MaxNumberOfMsTickers || !this->msTickerInUse[id])
        return false;

    return this->msTicker[id].elapsed;
}

uint32_t Scheduler::getRemainingTimeMsTimer(uint8_t id) {
    if (id < MaxNumberOfMsTickers && this->msTickerInUse[id] && this->msTicker[id].active) {
        int32_t remaining = (int32_t)(this->msTicker[id].endTime - this->localMillis);
        if (remaining > 0)
            return (uint32_t)remaining;
    }
    return 0;
}

void Scheduler::setTimestamp(uint32_t ts) { this->timestamp = ts; }

uint32_t Scheduler::getTimestamp() { return this->timestamp; }

uint32_t Scheduler::getUptime() { return this->uptime; }

uint64_t Scheduler::getTimestampMs() {
    return ((uint64_t)this->timestamp * 1000) + ((uint64_t)millis() - (uint64_t)this->tsMillis) % 1000;
}

void Scheduler::resetTicker() {
    SemaphoreLock lock(this->tickerMutex);
    this->tickerInUse.fill(false);
    this->msTickerInUse.fill(false);
}

void Scheduler::getTimerList(JsonObject obj) {
    SemaphoreLock lock(this->tickerMutex);
    JsonArray arr = obj["timer"].to<JsonArray>();
    for (uint8_t i = 0; i < MaxNumberOfTickers; i++) {
        if (this->tickerInUse[i]) {
            JsonObject sub = arr.add<JsonObject>();
            sub["name"]    = this->ticker[i].name.c_str();
            sub["timeout"] = this->ticker[i].timeout;
            sub["reload"]  = this->ticker[i].reload;
            sub["isTime"]  = this->ticker[i].isTimestamp;
        }
    }
}

uint8_t Scheduler::addTicker(Callback cb, uint32_t timeout, uint32_t reload, bool isTimestamp, std::string_view name) {
    SemaphoreLock lock(this->tickerMutex);
    for (uint8_t i = 0; i < MaxNumberOfTickers; i++) {
        if (!this->tickerInUse[i]) {
            this->tickerInUse[i]        = true;
            this->ticker[i].cb          = cb;
            this->ticker[i].timeout     = timeout;
            this->ticker[i].reload      = reload;
            this->ticker[i].isTimestamp = isTimestamp;
            this->ticker[i].name        = name;
            if (timeout == 0 && reload == 0)
                this->fastTicker = true;
            return i;
        }
    }
    return InvalidTimerId;
}

uint8_t Scheduler::addMsTimer(Callback cb, uint32_t timeout, bool manual) {
    for (uint8_t i = 0; i < MaxNumberOfMsTickers; i++) {
        if (!this->msTickerInUse[i]) {
            this->msTickerInUse[i]    = true;
            this->msTicker[i].active  = (timeout != 0);
            this->msTicker[i].cb      = cb;
            this->msTicker[i].endTime = timeout + millis();
            this->msTicker[i].manual  = manual;
            this->msTicker[i].elapsed = (timeout == 0);
            return i;
        }
    }
    return InvalidTimerId;
}

inline void Scheduler::checkTicker() {
    bool inUse[MaxNumberOfTickers];
    {
        SemaphoreLock lock(this->tickerMutex);
        for (uint8_t i = 0; i < MaxNumberOfTickers; i++)
            inUse[i] = this->tickerInUse[i];
    }

    for (uint8_t i = 0; i < MaxNumberOfTickers; i++) {
        if (!inUse[i])
            continue;

        Callback cb;
        {
            SemaphoreLock lock(this->tickerMutex);
            if (!this->tickerInUse[i])
                continue;

            if (this->ticker[i].timeout <=
                ((this->ticker[i].isTimestamp) ? this->timestamp : this->diffSeconds)) { // expired
                if (0 == this->ticker[i].reload) {
                    cb                   = std::move(this->ticker[i].cb);
                    this->ticker[i].cb   = nullptr;
                    this->tickerInUse[i] = false;
                } else {
                    this->ticker[i].timeout = this->ticker[i].reload;
                    cb                      = this->ticker[i].cb;
                }
            } else {
                if (!this->ticker[i].isTimestamp)
                    this->ticker[i].timeout -= this->diffSeconds;
            }
        }

        if (cb) {
            cb();
            yield();
        }
    }
}

inline void Scheduler::checkMsTimer() {
    for (uint8_t i = 0; i < MaxNumberOfMsTickers; i++) {
        if (this->msTickerInUse[i] && this->msTicker[i].active) {
            if ((int32_t)(this->localMillis - this->msTicker[i].endTime) >= 0) {
                this->msTicker[i].elapsed = true;
                this->msTicker[i].active  = false;
                if (!this->msTicker[i].manual)
                    (this->msTicker[i].cb)();
                yield();
            }
        }
    }
}

// generate global instance
Scheduler Timer;
