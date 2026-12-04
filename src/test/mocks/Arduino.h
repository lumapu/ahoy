//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#include <cstdint>
#include <cstddef>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <cstdlib>
#include <limits>
#include <string>
#include <functional>

class String {
public:
    explicit String(const char* value) : value(value) {}

    long toInt() const { return std::atol(value.c_str()); }
    float toFloat() const { return static_cast<float>(std::atof(value.c_str())); }

private:
    std::string value;
};

inline bool mock_psram_present = false;
inline bool psramFound() { return mock_psram_present; }
inline struct {
    size_t freePsram = 0;
    size_t maxAllocHeap = std::numeric_limits<size_t>::max();
    size_t getFreePsram() const { return freePsram; }
    size_t getMaxAllocHeap() const { return maxAllocHeap; }
} ESP;

using byte = uint8_t;
using boolean = bool;

inline uint32_t mock_micros = 0;
inline uint32_t mock_millis = 0;
inline std::function<void(uint32_t)> mock_on_task_delay = nullptr;

#ifndef PROGMEM
#define PROGMEM
#endif

#ifndef F
#define F(string_literal) (string_literal)
#endif

inline uint32_t micros() { return mock_micros; }
inline uint32_t millis() { return mock_millis; }
inline void delay(uint32_t ms) { mock_millis += ms; }
inline void delayMicroseconds(uint32_t us) { mock_micros += us; }
inline void yield() {}

inline void vTaskDelay(uint32_t ticks) {
    mock_millis += ticks;
    if (mock_on_task_delay) {
        mock_on_task_delay(ticks);
    }
}
