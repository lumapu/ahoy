//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#include <cstdint>

inline uint32_t mock_wdt_reset_count = 0;

inline int esp_task_wdt_reset(void) {
    ++mock_wdt_reset_count;
    return 0;
}