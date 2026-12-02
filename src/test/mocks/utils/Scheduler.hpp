//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#include <cstdint>

class Scheduler {
public:
    uint32_t currentTimestamp = 0x12345678;

    uint32_t getTimestamp() const {
        return currentTimestamp;
    }

    void setTimestamp(uint32_t ts) {
        currentTimestamp = ts;
    }
};

extern Scheduler Timer;
