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
        String() = default;
        explicit String(const char* value)
            : value(value != nullptr ? value : "") {}
        explicit String(std::string value)
            : value(std::move(value)) {}

        long toInt() const { return std::atol(value.c_str()); }
        float toFloat() const { return static_cast<float>(std::atof(value.c_str())); }

        std::size_t length() const { return value.length(); }
        bool isEmpty() const { return value.empty(); }
        const char* c_str() const { return value.c_str(); }

        bool startsWith(const char* prefix) const {
            if (prefix == nullptr)
                return false;
            const std::size_t len = std::strlen(prefix);
            return value.size() >= len && value.compare(0, len, prefix) == 0;
        }

        bool endsWith(const char* suffix) const {
            if (suffix == nullptr)
                return false;
            const std::size_t len = std::strlen(suffix);
            return value.size() >= len && value.compare(value.size() - len, len, suffix) == 0;
        }

        bool operator==(const String& other) const { return value == other.value; }
        bool operator!=(const String& other) const { return value != other.value; }
        bool operator==(const char* other) const { return other != nullptr && value == other; }
        bool operator!=(const char* other) const { return !(*this == other); }

    private:
        std::string value;
};

inline bool mock_psram_present = false;
inline bool psramFound() { return mock_psram_present; }
inline struct {
        size_t freePsram    = 0;
        size_t maxAllocHeap = std::numeric_limits<size_t>::max();
        uint32_t chipId     = 0;
        uint64_t efuseMac   = 0;
        size_t getFreePsram() const { return freePsram; }
        size_t getMaxAllocHeap() const { return maxAllocHeap; }
        uint32_t getChipId() const { return chipId; }
        uint64_t getEfuseMac() const { return efuseMac; }
} ESP;

using byte    = uint8_t;
using boolean = bool;

inline uint32_t mock_micros                             = 0;
inline uint32_t mock_millis                             = 0;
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

#ifndef INPUT_PULLUP
    #define INPUT_PULLUP 0x05
#endif

inline void pinMode(uint8_t pin, uint8_t mode) {
    (void)pin;
    (void)mode;
}

#ifndef radians
    #define radians(deg) ((deg) * 0.017453292519943295769236907684886)
#endif
#ifndef degrees
    #define degrees(rad) ((rad) * 57.295779513082320876798154814105)
#endif