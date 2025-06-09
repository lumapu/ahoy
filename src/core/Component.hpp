#ifndef __COMPONENT_HPP__
#define __COMPONENT_HPP__

#pragma once

#include <cstdint>
#include <Arduino.h>

class Component {
    public:
        Component(String name)
            : name(std::move(name))
            , lastLoopTime(0)
            , maxLoopTime(0)
        {
        }

        virtual ~Component() = default;

        //virtual void setup() = 0;
        virtual void loop() = 0;

        String getName() const {
            return name;
        }

        void updateTimeInfo(uint32_t loopTime) {
            this->lastLoopTime = loopTime;
            if (loopTime > this->maxLoopTime) {
                this->maxLoopTime = loopTime;
            }
        }

        uint32_t getLastLoopTime() const {
            return lastLoopTime;
        }

        uint32_t getMaxLoopTime() const {
            return maxLoopTime;
        }

    private:
        uint32_t lastLoopTime = 0;
        uint32_t maxLoopTime = 0;
        String name;
};

#endif