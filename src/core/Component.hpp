#ifndef __COMPONENT_HPP__
#define __COMPONENT_HPP__

#pragma once

#include <cstdint>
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
            , totalLoopTime {0}
            , maxLoopTime {0}
            , setupCallback {nullptr}
            , lastWillCallback {nullptr}
        {
        }

        virtual ~Component() = default;

        virtual void loop() = 0;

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

        void updateTimeInfo(uint32_t loopTime) {
            this->totalLoopTime += loopTime;
            if (loopTime > this->maxLoopTime) {
                this->maxLoopTime = loopTime;
            }
        }

        uint32_t getSetupTime() const {
            return this->setupTime;
        }

        uint32_t getTotalLoopTime() const {
            return this->totalLoopTime;
        }

        uint32_t getMaxLoopTime() const {
            return this->maxLoopTime;
        }

    protected:
        bool preventLoopCall;
        Type type;
        uint32_t setupTime;
        uint32_t totalLoopTime;
        uint32_t maxLoopTime;

    public:
        std::function<void()> setupCallback;
        std::function<void()> lastWillCallback;
};

#endif