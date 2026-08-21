//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __MAXPOWER_HPP__
#define __MAXPOWER_HPP__

#include <utility>
#include <tuple>
#include "hm/hmDefines.h"
#include "hm/HmInverter.hpp"
#include "utils/Scheduler.hpp"

class MaxPower {
    public:
        MaxPower()
            : maxDiff {0}
            , tsMaxPower {0}
            , lastValue {0}
        {
        }

        void setup(uint16_t interval) {
            this->maxDiff = interval * 4;
        }

        void reset(void) {
            this->lastValue = 0.0;
        }

        std::pair<uint32_t, float> getTotalMaxPower(const std::vector<std::unique_ptr<Inverter>>& inverters) {
            float val = 0;
            uint32_t timestamp = Timer.getTimestamp();

            /*for(auto&& e : inverters) {
                Inverter* iv = (e.get());
                record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
                if((rec->ts + this->maxDiff) >= timestamp)
                    val += iv->getChannelFieldValue(CH0, FLD_PAC, rec);
            }*/

            if(val > this->lastValue) {
                this->lastValue = val;
                this->tsMaxPower = timestamp;
            }

            return std::make_pair(this->tsMaxPower, this->lastValue);
        }

    private:
        uint32_t maxDiff;
        uint32_t tsMaxPower;
        float lastValue;
};

#endif /*__MAXPOWER_HPP__*/
