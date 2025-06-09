//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SCHEDULER_HPP__
#define __SCHEDULER_HPP__

#include <functional>
#include <array>

#include "../core/Component.hpp"

class Scheduler : public Component {
    private: /* types */
        constexpr static uint8_t MaxNumberOfTickers = 50;

        enum class TimeStep {
            Second = 1,
            Minute = 60,
            Hour = 3600,
            HalfDay = 43200,
            Day = 86400
        };

        typedef std::function<void()> scdCb;
        struct sP {
            scdCb c;
            uint32_t timeout;
            uint32_t reload;
            bool isTimestamp;
            char name[6];
            sP() : c(NULL), timeout(0), reload(0), isTimestamp(false), name("\n") {}
            sP(scdCb a, uint32_t tmt, uint32_t rl, bool its) : c(a), timeout(tmt), reload(rl), isTimestamp(its), name("\n") {}
        };

    public:
        Scheduler();
        ~Scheduler() = default;

        void setup();
        void loop();
        uint8_t once(scdCb c, uint32_t timeout, const char *name);
        uint8_t onceAt(scdCb c, uint32_t timestamp, const char *name);
        uint8_t every(scdCb c, uint32_t interval, const char *name);
        uint8_t every(scdCb c, TimeStep interval, const char *name);

        uint8_t everySec(scdCb c, const char *name);
        uint8_t everyMin(scdCb c, const char *name);
        uint8_t everyHour(scdCb c, const char *name);
        uint8_t every12h(scdCb c, const char *name);
        uint8_t everyDay(scdCb c, const char *name);

        void setTimestamp(uint32_t ts);
        uint32_t getTimestamp();
        bool resetTickerByName(const char* name);
        uint32_t getUptime();
        uint64_t getTimestampMs();
        void resetTicker();

        void printSchedulers();

    private:
        uint8_t addTicker(scdCb c, uint32_t timeout, uint32_t reload, bool isTimestamp, const char *name);

        inline void checkTicker();

    private:
        uint32_t timestamp;
        uint32_t uptime;
        uint16_t tsMillis;

        std::array<sP, MaxNumberOfTickers> ticker;
        std::array<bool, MaxNumberOfTickers> tickerInUse;
        uint32_t localMillis;
        uint32_t prevMillis;
        uint32_t diff;
        uint8_t diffSeconds;
        bool fastTicker;
};

extern Scheduler Timer;

#endif /*__SCHEDULER_HPP__*/
