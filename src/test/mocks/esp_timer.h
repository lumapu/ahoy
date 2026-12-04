//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once
#include <cstdint>

inline int64_t mock_esp_timer_us = 0;

inline int64_t esp_timer_get_time(void) {
    return mock_esp_timer_us;
}