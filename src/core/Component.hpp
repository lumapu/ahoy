#ifndef __COMPONENT_HPP__
#define __COMPONENT_HPP__

#pragma once

#include <cstdint>
#include <Arduino.h>

class Component {
    public:
        Component(std::string name)
            : preventLoopCall {false}
            , name {std::move(name)}
            , setupTime {0}
            , totalLoopTime {0}
            , maxLoopTime {0}
            , setupCallback {nullptr}
        {
        }

        virtual ~Component() = default;

        virtual void loop() = 0;

        bool getPreventLoop() const {
            return this->preventLoopCall;
        }

        std::string getName() const {
            return name;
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
        std::string name;
        uint32_t setupTime;
        uint32_t totalLoopTime;
        uint32_t maxLoopTime;

    public:
        std::function<void()> setupCallback;
};

#endif