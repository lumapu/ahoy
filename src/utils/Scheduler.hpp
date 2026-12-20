//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SCHEDULER_HPP__
    #define __SCHEDULER_HPP__

    #include <functional>
    #include <array>
    #include <string>
    #include <string_view>
    #include <ArduinoJson.h>

    #include <freertos/FreeRTOS.h>
    #include <freertos/semphr.h>

    #include "core/Component.hpp"

class Scheduler : public Component {
    public: /* types */
        static constexpr uint8_t InvalidTimerId = 0xff;

    private: /* types */
        constexpr static uint8_t MaxNumberOfTickers   = 50;
        constexpr static uint8_t MaxNumberOfMsTickers = 20;

        enum class TimeStep { Second = 1, Minute = 60, Hour = 3600, HalfDay = 43200, Day = 86400 };

        using Callback = std::function<void()>;

        struct tickerEntry {
                Callback cb;
                uint32_t timeout;
                uint32_t reload;
                bool isTimestamp;
                std::string name;

                tickerEntry()
                    : cb(NULL)
                    , timeout(0)
                    , reload(0)
                    , isTimestamp(false)
                    , name() {}
        };

        struct msTickerEntry {
                Callback cb;
                uint32_t endTime;
                bool manual; // true: not auto-fired by checkMsTicker(), only queried via isMsTickerElapsed()
                bool active;
                bool elapsed;

                msTickerEntry()
                    : cb(NULL)
                    , endTime(0)
                    , manual(false)
                    , active(false)
                    , elapsed(true) {}
        };

    public:
        Scheduler();
        ~Scheduler() = default;

        void setup();
        uint32_t loop();

        // registering the same name twice creates two independent tickers
        uint8_t once(Callback cb, uint32_t timeout, std::string_view name);
        uint8_t onceAt(Callback cb, uint32_t timestamp, std::string_view name);
        uint8_t every(Callback cb, uint32_t interval, std::string_view name);
        uint8_t every(Callback cb, TimeStep interval, std::string_view name);

        uint8_t everySec(Callback cb, std::string_view name);
        uint8_t everyMin(Callback cb, std::string_view name);
        uint8_t everyHour(Callback cb, std::string_view name);
        uint8_t every12h(Callback cb, std::string_view name);
        uint8_t everyDay(Callback cb, std::string_view name);

        uint8_t cancelTimer(uint8_t id);

        uint8_t registerMsTimer(Callback cb, uint32_t timeoutMs);
        uint8_t registerMsTimer(uint32_t timeoutMs);
        bool unregisterMsTimer(uint8_t id);
        bool startMsTimer(uint8_t id, uint32_t timeoutMs);
        bool stopMsTimer(uint8_t id, bool fire);
        bool isMsTimerElapsed(uint8_t id);
        uint32_t getRemainingTimeMsTimer(uint8_t id);

        void setTimestamp(uint32_t ts);
        uint32_t getTimestamp();
        uint32_t getUptime();
        uint64_t getTimestampMs();
        void resetTicker();

        void getTimerList(JsonObject obj);

    private:
        uint8_t addTicker(Callback c, uint32_t timeout, uint32_t reload, bool isTimestamp, std::string_view name);
        inline void checkTicker();

        uint8_t addMsTimer(Callback cb, uint32_t timeout, bool manual);
        inline void checkMsTimer();

    private:
        uint32_t timestamp;
        uint32_t uptime;
        uint16_t tsMillis;

        std::array<tickerEntry, MaxNumberOfTickers> ticker;
        std::array<bool, MaxNumberOfTickers> tickerInUse;

        std::array<msTickerEntry, MaxNumberOfMsTickers> msTicker;
        std::array<bool, MaxNumberOfMsTickers> msTickerInUse;

        uint32_t localMillis;
        uint32_t prevMillis;
        uint32_t diff;
        uint8_t diffSeconds;
        bool fastTicker;

        StaticSemaphore_t tickerMutexBuffer;
        SemaphoreHandle_t tickerMutex;
};

extern Scheduler Timer;

#endif /*__SCHEDULER_HPP__*/
