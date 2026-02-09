//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __AHOY_INVERTER_STATS_HPP__
#define __AHOY_INVERTER_STATS_HPP__

#pragma once

#include <Arduino.h>
#include <utility>
#include <cstdint>

#include "../utils/Scheduler.hpp"

class AhoyInverterStats {
    public:
        explicit AhoyInverterStats()
            : maxTemperature {0, 0}
            , maxPowerAc {0, 0}
            , maxPowerDc {{{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}}}
            , activePowerLimit {0xffff, false}
        { }

        virtual ~AhoyInverterStats() = default;

        std::pair<uint32_t,float> testTemperature(const float value) {
            if(value > this->maxTemperature.second)
                this->maxTemperature = {Timer.getTimestamp(), value};
            return maxTemperature;
        }

        std::pair<uint32_t,float> testPowerAc(const float value) {
            if(value > this->maxPowerAc.second)
                this->maxPowerAc = {Timer.getTimestamp(), value};
            return maxPowerAc;
        }

        // channel starts at 0
        std::pair<uint32_t,float> testPowerDc(uint8_t channel, const float value) {
            if(value > this->maxPowerDc[channel % 6].second) {
                maxPowerDc[channel % 6] = {Timer.getTimestamp(), value};
            }
            return maxPowerDc[channel % 6];
        }

        void clear() {
            this->maxTemperature = {0, 0};
            this->maxPowerAc = {0, 0};
            for(auto e : maxPowerDc) {
                e = {0, 0};
            }
            this->activePowerLimit = {0xffff, false};
        }

    public:
        // timestamp, value
        std::pair<uint32_t, float> maxTemperature;
        std::pair<uint32_t, float> maxPowerAc;
        std::array<std::pair<uint32_t, float>, 6> maxPowerDc;

         // value, acknowledged
        std::pair<uint16_t, bool> activePowerLimit;
};

#endif /* __AHOY_INVERTER_STATS_HPP__ */