//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __COMPONENT_HPP__
#define __COMPONENT_HPP__

#include <cstdint>
#include <atomic>
#include <Arduino.h>

class Component {
    public: /* types */
        enum class Type {
            Scheduler,
            DebugPrint,
            Syslog,
            DataStore,
            Dtu,
            Radio,
            NrfRadio,
            CmtRadio,
            SunEvents,
            Communication,
            Network,
            WireGuard,
            NtpUpdate,
            Webserver,
            Webserial,
            Mqtt,
            Display,
            HttpQueue,
            ZeroExport,
            Powermeter,
            Consumer,
            Battery,
            Forecast,
            Cashflow,
            History,
            Led,
            COUNT
        };

    public:
        Component(Type type)
            : preventLoopCall {false}
            , type {type}
            , setupTime {0}
            , immediateRun {false}
            #if defined(ENABLE_COMPONENT_TIMER)
            , totalLoopTimeUs {0}
            , loopCallCount {0}
            , maxLoopTimeUs {0}
            #endif
            , nextRun {0}
            , setupCallback {nullptr}
            , lastWillCallback {nullptr}
        {
        }

        virtual ~Component() = default;

        virtual uint32_t loop() = 0;

        bool getPreventLoop() const {
            return this->preventLoopCall;
        }

        Type getType() const {
            return type;
        }

        void setSetupTime(uint32_t time) {
            if(time > this->setupTime)
                this->setupTime = time;
        }

        void triggerImmediateRun() {
            this->immediateRun.store(true, std::memory_order_release);
        }

        bool consumeImmediateRun() {
            return this->immediateRun.exchange(false, std::memory_order_acq_rel);
        }

        #if defined(ENABLE_COMPONENT_TIMER)
        void updateTimeInfo(uint32_t loopTimeUs) {
            this->totalLoopTimeUs += loopTimeUs;
            ++this->loopCallCount;
            if (loopTimeUs > this->maxLoopTimeUs) {
                this->maxLoopTimeUs = loopTimeUs;
            }
        }

        uint64_t getTotalLoopTimeUs() const {
            return this->totalLoopTimeUs;
        }

        uint64_t getLoopCallCount() const {
            return this->loopCallCount;
        }

        uint32_t getMaxLoopTimeUs() const {
            return this->maxLoopTimeUs;
        }
        #endif

        uint32_t getSetupTime() const {
            return this->setupTime;
        }

    protected:
        bool preventLoopCall;
        Type type;
        uint32_t setupTime;
        std::atomic<bool> immediateRun;
        #if defined(ENABLE_COMPONENT_TIMER)
        uint64_t totalLoopTimeUs;
        uint64_t loopCallCount;
        uint32_t maxLoopTimeUs;
        #endif

    public:
        uint32_t nextRun;

    public:
        std::function<void()> setupCallback;
        std::function<void()> lastWillCallback;
};

#endif /*__COMPONENT_HPP__*/
