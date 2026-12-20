//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once
#include "FreeRTOS.h"

using SemaphoreHandle_t = void*;

inline SemaphoreHandle_t xSemaphoreCreateMutex() { return new StaticSemaphore_t {true}; }
inline void vSemaphoreDelete(SemaphoreHandle_t mutex) {
    auto* semaphore = static_cast<StaticSemaphore_t*>(mutex);
    if (semaphore && semaphore->allocated)
        delete semaphore;
}
inline SemaphoreHandle_t xSemaphoreCreateBinaryStatic(StaticSemaphore_t* buf) {
    if (buf)
        buf->allocated = false;
    return static_cast<SemaphoreHandle_t>(buf);
}

inline bool mock_semaphore_available = true;

inline BaseType_t xSemaphoreTake(SemaphoreHandle_t, TickType_t) { return mock_semaphore_available ? pdTRUE : pdFALSE; }

inline BaseType_t xSemaphoreGive(SemaphoreHandle_t) { return pdTRUE; }

inline SemaphoreHandle_t xSemaphoreCreateMutexStatic(StaticSemaphore_t* buf) {
    if (buf)
        buf->allocated = false;
    return static_cast<SemaphoreHandle_t>(buf);
}
