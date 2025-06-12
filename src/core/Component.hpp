#ifndef __COMPONENT_HPP__
#define __COMPONENT_HPP__

#pragma once

#include <cstdint>
#include <Arduino.h>

class Component {
    public:
        Component(String name)
            : preventLoopCall {false}
            , name {std::move(name)}
            , totalLoopTime {0}
            , maxLoopTime {0}
        {
        }

        virtual ~Component() = default;

        //virtual void setup() = 0;
        virtual void loop() = 0;

        bool getPreventLoop() const {
            return this->preventLoopCall;
        }

        String getName() const {
            return name;
        }

        void updateTimeInfo(uint32_t loopTime) {
            this->totalLoopTime += loopTime;
            if (loopTime > this->maxLoopTime) {
                this->maxLoopTime = loopTime;
            }
        }

        uint32_t getTotalLoopTime() const {
            return this->totalLoopTime;
        }

        uint32_t getMaxLoopTime() const {
            return this->maxLoopTime;
        }

    protected:
        bool preventLoopCall;
        uint32_t totalLoopTime;
        uint32_t maxLoopTime;
        String name;
};

#endif