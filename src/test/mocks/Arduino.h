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

using byte = uint8_t;
using boolean = bool;

static unsigned long mock_micros = 0;

// Add minimal Arduino macros/functions if needed by other headers
#ifndef F
#define F(string_literal) (string_literal)
#endif

inline unsigned long micros() {
    return mock_micros;
}
inline void delay(uint32_t) {}
inline void yield() {}
