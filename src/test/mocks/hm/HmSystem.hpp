//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#include <functional>
#include "hm/HmInverter.hpp"
#include "hm/hmDefines.h"
#include "hm/common/AhoyTypes.hpp"

// Slim stand-in for HmSystem: it only owns two real Inverter objects (index 0 and 1) and does
// not pull in radios, MaxPower or the aggregation subscriber of the real HmSystem.
class HmSystem {
    public:
        HmSystem()
            : inverter(makeSerial(0x114182001234ULL))
            , secondInverter(makeSerial(0x114182001235ULL)) {
            inverter.setIndex(0);
            secondInverter.setIndex(1);
            inverter.enable       = true;
            secondInverter.enable = true;
        }

        // Inverter holds a reference-carrying HeuristicInverter and must stay where it was constructed.
        HmSystem(const HmSystem&)            = delete;
        HmSystem& operator=(const HmSystem&) = delete;

        Inverter* findInverterById(uint8_t id) {
            if (inverter.getIndex() == id)
                return &inverter;
            return secondInverter.getIndex() == id ? &secondInverter : nullptr;
        }

        void loopThroughInverters(std::function<void(Inverter* iv)> cb) {
            cb(&inverter);
            cb(&secondInverter);
        }

    private:
        static AhoyLib::HmSerial makeSerial(uint64_t serial) {
            AhoyLib::HmSerial s {};
            s.u64 = serial;
            return s;
        }

        Inverter inverter;
        Inverter secondInverter;
};