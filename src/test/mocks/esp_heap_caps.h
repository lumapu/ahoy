//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once
#include <cstddef>
#include <cstdint>

constexpr uint32_t MALLOC_CAP_INTERNAL = 1u << 11;
constexpr uint32_t MALLOC_CAP_8BIT     = 1u << 2;
constexpr uint32_t MALLOC_CAP_DMA      = 1u << 3;

// Counts every query so tests can observe periodic diagnostics.
inline uint32_t mock_heap_caps_calls = 0;

inline size_t heap_caps_get_free_size(uint32_t) {
    ++mock_heap_caps_calls;
    return 100000;
}
inline size_t heap_caps_get_largest_free_block(uint32_t) {
    ++mock_heap_caps_calls;
    return 50000;
}
