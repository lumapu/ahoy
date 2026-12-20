//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once
#include <cstdint>

using TickType_t = uint32_t;
using BaseType_t = int32_t;

constexpr BaseType_t pdTRUE        = 1;
constexpr BaseType_t pdFALSE       = 0;
constexpr BaseType_t pdPASS        = pdTRUE;
constexpr BaseType_t pdFAIL        = pdFALSE;
constexpr TickType_t portMAX_DELAY = 0xFFFFFFFFUL;

struct StaticSemaphore_t {
        bool allocated = false;
};

#ifndef portYIELD_FROM_ISR
    #define portYIELD_FROM_ISR()                                                                                       \
        do {                                                                                                           \
        } while (0)
#endif