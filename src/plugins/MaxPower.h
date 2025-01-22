//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __MAX_VALUE__
#define __MAX_VALUE__
#pragma once

#include <utility>
#include <tuple>
#include "../hm/hmDefines.h"
#include "../hm/HmSystem.hpp"

class MaxPower {
    public:
        MaxPower()
            : sys {nullptr}
            , ts {nullptr}
            , maxDiff {0}
            , tsMaxPower {0}
            , lastValue {0}
        {
        }

        void setup(HmSystem *sys, uint32_t *ts, uint16_t interval) {
            this->sys = sys;
            this->ts = ts;
            this->maxDiff = interval * 4;
        }

        void reset(void) {
            this->lastValue = 0.0;
        }

        std::pair<uint32_t, float> getTotalMaxPower(void) {
            float val = 0;

            this->sys->loopThroughInverters([this, &val](Inverter* iv) {
                record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
                if((rec->ts + this->maxDiff) >= *this->ts)
                    val += iv->getChannelFieldValue(CH0, FLD_PAC, rec);
            });

            if(val > this->lastValue) {
                this->lastValue = val;
                this->tsMaxPower = *ts;
            }

            return std::make_pair(this->tsMaxPower, this->lastValue);
        }

    private:
        HmSystem *sys;
        uint32_t *ts;
        uint32_t maxDiff;
        uint32_t tsMaxPower;
        float lastValue;
};

#endif
