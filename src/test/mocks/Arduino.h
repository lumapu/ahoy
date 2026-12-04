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

static unsigned long mock_micros = 0;
inline unsigned long mock_millis = 0;

// Add minimal Arduino macros/functions if needed by other headers
#ifndef F
#define F(string_literal) (string_literal)
#endif

inline unsigned long micros() { return mock_micros; }
inline unsigned long millis() { return mock_millis; }
inline void delay(uint32_t) {}
inline void yield() {}
