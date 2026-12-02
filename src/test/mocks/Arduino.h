//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma #pragma once

#include <cstdint>
#include <cstddef>
#include <cstring>
#include <cmath>
#include <algorithm>

using byte = uint8_t;
using boolean = bool;

// Add minimal Arduino macros/functions if needed by other headers
#ifndef F
#define F(string_literal) (string_literal)
#endif

inline uint32_t micros() { return 0; }
inline void delay(uint32_t) {}
inline void yield() {}