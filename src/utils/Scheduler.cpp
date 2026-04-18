//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "Scheduler.hpp"
#include "DebugPrint.hpp"


Scheduler::Scheduler()
    : Component(Component::Type::Scheduler)

    , timestamp {0}
    , uptime {0}
    , tsMillis {0}

    , ticker {}
    , tickerInUse {}
    , localMillis {0}
    , prevMillis {0}
    , diff {0}
    , diffSeconds {0}
    , fastTicker {false}
{}

void Scheduler::setup() {
    this->prevMillis = millis();
    this->tsMillis   = this->prevMillis % 1000;
    resetTicker();
}

void Scheduler::loop(void) {
    this->localMillis = millis();
    this->diff = this->localMillis - this->prevMillis;
    if (this->diff < 1000) {
        if (this->fastTicker) {
            this->diffSeconds = 0;
            checkTicker();
            this->fastTicker = false;
        }
        return;
    }

    this->diffSeconds = 1;
    if (this->diff < 2000)
        this->prevMillis += 1000;
    else {
        if (this->localMillis < this->prevMillis) { // overflow
            this->diff = this->localMillis;
            if (this->diff < 1000)
                return;
        }
        this->diffSeconds = this->diff / 1000;
        this->prevMillis += (this->diffSeconds * 1000);
    }

    this->uptime += this->diffSeconds;
    this->timestamp += this->diffSeconds;
    this->tsMillis  = this->prevMillis % 1000;
    checkTicker();

}

uint8_t Scheduler::once(Callback cb, uint32_t timeout, Type type) {
    return addTicker(cb, timeout, 0, false, type);
}

uint8_t Scheduler::onceAt(Callback cb, uint32_t timestamp, Type type) {
    return addTicker(cb, timestamp, 0, true, type);
}

uint8_t Scheduler::every(Callback cb, uint32_t interval, Type type) {
    return addTicker(cb, interval, interval, false, type);
}

uint8_t Scheduler::every(Callback cb, TimeStep interval, Type type) {
    return addTicker(cb, static_cast<uint32_t>(interval), static_cast<uint32_t>(interval), false, type);
}

uint8_t Scheduler::everySec(Callback cb, Type type) {
    return every(cb, TimeStep::Second, type);
}

uint8_t Scheduler::everyMin(Callback cb, Type type)  {
    return every(cb, TimeStep::Minute, type);
}

uint8_t Scheduler::everyHour(Callback cb, Type type) {
    return every(cb, TimeStep::Hour, type);
}

uint8_t Scheduler::every12h(Callback cb, Type type) {
    return every(cb, TimeStep::HalfDay, type);
}

uint8_t Scheduler::everyDay(Callback cb, Type type) {
    return every(cb, TimeStep::Day, type);
}

void Scheduler::setTimestamp(uint32_t ts) {
    this->timestamp = ts;
}

uint32_t Scheduler::getTimestamp() {
    return this->timestamp;
}

bool Scheduler::resetTickerByType(Type type) {
    for (uint8_t id = 0; id < MaxNumberOfTickers; id++) {
        if (this->tickerInUse[id]) {
            if(this->ticker[id].type == type) {
                this->ticker[id].timeout = this->ticker[id].reload;
                this->tickerInUse[id] = false;
                return true;
            }
        }
    }

    return false;
}

uint32_t Scheduler::getUptime() {
    return this->uptime;
}

uint64_t Scheduler::getTimestampMs() {
    return ((uint64_t)this->timestamp * 1000) + ((uint64_t)millis() - (uint64_t)this->tsMillis) % 1000;
}

void Scheduler::resetTicker() {
    this->tickerInUse.fill(false);
}

void Scheduler::getTimerList(JsonObject obj) {
    JsonArray arr = obj.createNestedArray("timer");
    #if defined(ENABLE_COMPONENT_TIMER)
    for (uint8_t i = 0; i < MaxNumberOfTickers; i++) {
        if (this->tickerInUse[i]) {
            JsonObject sub = arr.createNestedObject();
            sub["name"] = type2String(this->ticker[i].type).data();
            sub["timeout"] = this->ticker[i].timeout;
            sub["reload"] = this->ticker[i].reload;
            sub["isTime"] = this->ticker[i].isTimestamp;
        }
    }
    #endif
}

uint8_t Scheduler::addTicker(Callback cb, uint32_t timeout, uint32_t reload, bool isTimestamp, Type type) {
    resetTickerByType(type); // reset ticker of same type
    for (uint8_t i = 0; i < MaxNumberOfTickers; i++) {
        if (!this->tickerInUse[i]) {
            this->tickerInUse[i] = true;
            this->ticker[i].cb = cb;
            this->ticker[i].timeout = timeout;
            this->ticker[i].reload = reload;
            this->ticker[i].isTimestamp = isTimestamp;
            this->ticker[i].type = type;
            if (timeout == 0 && reload == false)
                this->fastTicker = true;
            return i;
        }
    }
    return 0xff;
}

inline void Scheduler::checkTicker() {
    bool inUse[MaxNumberOfTickers];
    for (uint8_t i = 0; i < MaxNumberOfTickers; i++)
        inUse[i] = this->tickerInUse[i];
    for (uint8_t i = 0; i < MaxNumberOfTickers; i++) {
        if (inUse[i]) {
            if (this->ticker[i].timeout <= ((this->ticker[i].isTimestamp) ? this->timestamp : this->diffSeconds)) { // expired
                if(0 == this->ticker[i].reload)
                    this->tickerInUse[i] = false;
                else
                    this->ticker[i].timeout = this->ticker[i].reload;
                (this->ticker[i].cb)();
                yield();
            }
            else // not expired
                if (!this->ticker[i].isTimestamp)
                    this->ticker[i].timeout -= this->diffSeconds;
        }
    }
}

// generate global instance
Scheduler Timer;
