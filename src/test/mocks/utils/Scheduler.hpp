//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#include <cstdint>
#include <functional>
#include <utility>

class Scheduler {
public:
    static constexpr uint8_t InvalidTimerId = 0xff;

    void cancelTimer(uint8_t id) {
        if (id == 0)
            secondCallback = nullptr;
    }
    uint8_t everySec(std::function<void()> callback, const char*) {
        secondCallback = std::move(callback);
        return 0;
    }
    void tickSecond() {
        if (secondCallback)
            secondCallback();
    }

    uint32_t currentTimestamp = 0x12345678;

    uint32_t getTimestamp() const {
        return currentTimestamp;
    }

    void setTimestamp(uint32_t ts) {
        currentTimestamp = ts;
    }

private:
    std::function<void()> secondCallback;
};

extern Scheduler Timer;
