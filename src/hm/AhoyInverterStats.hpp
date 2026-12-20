//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __AHOYINVERTERSTATS_HPP__
    #define __AHOYINVERTERSTATS_HPP__

    #include <Arduino.h>
    #include <utility>
    #include <cstdint>

    #include "utils/Scheduler.hpp"

class AhoyInverterStats {
    public:
        explicit AhoyInverterStats()
            : maxTemperature {0, 0}
            , maxPowerAc {0, 0}
            , maxPowerDc {{{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}}}
            , activePowerLimit {0xffff, false} {}

        virtual ~AhoyInverterStats() = default;

        std::pair<float, uint32_t> testTemperature(const float value) {
            if (value > this->maxTemperature.first)
                this->maxTemperature = {value, Timer.getTimestamp()};
            return maxTemperature;
        }

        std::pair<float, uint32_t> testPowerAc(const float value) {
            if (value > this->maxPowerAc.first)
                this->maxPowerAc = {value, Timer.getTimestamp()};
            return maxPowerAc;
        }

        // channel starts at 0
        std::pair<float, uint32_t> testPowerDc(uint8_t channel, const float value) {
            if (value > this->maxPowerDc[channel % 6].first) {
                maxPowerDc[channel % 6] = {value, Timer.getTimestamp()};
            }
            return maxPowerDc[channel % 6];
        }

        void clear() {
            this->maxTemperature = {0, 0};
            this->maxPowerAc     = {0, 0};
            for (auto& e : this->maxPowerDc) {
                e = {0, 0};
            }
            this->activePowerLimit = {0xffff, false};
        }

    public:
        // timestamp, value
        std::pair<float, uint32_t> maxTemperature;
        std::pair<float, uint32_t> maxPowerAc;
        std::array<std::pair<float, uint32_t>, 6> maxPowerDc;

        // value, acknowledged
        std::pair<uint16_t, bool> activePowerLimit;
};

#endif /*__AHOYINVERTERSTATS_HPP__*/
