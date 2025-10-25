//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "Scheduler.hpp"
#include "DebugPrint.hpp"


Scheduler::Scheduler()
    : Component(Type::Scheduler)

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

uint8_t Scheduler::once(scdCb c, uint32_t timeout, const char *name) {
    return addTicker(c, timeout, 0, false, name);
}

uint8_t Scheduler::onceAt(scdCb c, uint32_t timestamp, const char *name) {
    return addTicker(c, timestamp, 0, true, name);
}

uint8_t Scheduler::every(scdCb c, uint32_t interval, const char *name) {
    return addTicker(c, interval, interval, false, name);
}

uint8_t Scheduler::every(scdCb c, TimeStep interval, const char *name) {
    return addTicker(c, static_cast<uint32_t>(interval), static_cast<uint32_t>(interval), false, name);
}

uint8_t Scheduler::everySec(scdCb c, const char *name) {
    return every(c, TimeStep::Second, name);
}

uint8_t Scheduler::everyMin(scdCb c, const char *name)  {
    return every(c, TimeStep::Minute, name);
}

uint8_t Scheduler::everyHour(scdCb c, const char *name) {
    return every(c, TimeStep::Hour, name);
}

uint8_t Scheduler::every12h(scdCb c, const char *name) {
    return every(c, TimeStep::HalfDay, name);
}

uint8_t Scheduler::everyDay(scdCb c, const char *name) {
    return every(c, TimeStep::Day, name);
}

void Scheduler::setTimestamp(uint32_t ts) {
    this->timestamp = ts;
}

uint32_t Scheduler::getTimestamp() {
    return this->timestamp;
}

bool Scheduler::resetTickerByName(const char* name) {
    for (uint8_t id = 0; id < MaxNumberOfTickers; id++) {
        if (this->tickerInUse[id]) {
            if(strncmp(name, this->ticker[id].name, strlen(name)) == 0) {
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

void Scheduler::printSchedulers() {
    for (uint8_t i = 0; i < MaxNumberOfTickers; i++) {
        if (this->tickerInUse[i])
            Log.info("%s, tmt: %d, rel: %d", this->ticker[i].name, this->ticker[i].timeout, this->ticker[i].reload);
    }
}

uint8_t Scheduler::addTicker(scdCb c, uint32_t timeout, uint32_t reload, bool isTimestamp, const char *name) {
    resetTickerByName(name); // reset ticker with same name
    for (uint8_t i = 0; i < MaxNumberOfTickers; i++) {
        if (!this->tickerInUse[i]) {
            this->tickerInUse[i] = true;
            this->ticker[i].c = c;
            this->ticker[i].timeout = timeout;
            this->ticker[i].reload = reload;
            this->ticker[i].isTimestamp = isTimestamp;
            strncpy(this->ticker[i].name, name, 5);
            this->ticker[i].name[5]=0;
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
                (this->ticker[i].c)();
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
