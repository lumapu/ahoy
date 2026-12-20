//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SEMAPHORELOCK_HPP__
    #define __SEMAPHORELOCK_HPP__

    #include <freertos/semphr.h>

// RAII guard
class SemaphoreLock {
    public:
        explicit SemaphoreLock(SemaphoreHandle_t m, TickType_t timeout = portMAX_DELAY)
            : mutex(m)
            , acquired(xSemaphoreTake(mutex, timeout) == pdTRUE) {}

        ~SemaphoreLock() { release(); }

        explicit operator bool() const { return acquired; }

        void release() {
            if (acquired) {
                xSemaphoreGive(mutex);
                acquired = false;
            }
        }

    private:
        SemaphoreHandle_t mutex;
        bool acquired;
};

#endif /*__SEMAPHORELOCK_HPP__*/
