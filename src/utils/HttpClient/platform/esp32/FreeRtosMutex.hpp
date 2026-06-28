//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#include <freertos/timers.h>
#include <freertos/semphr.h>
#include "../IMutex.hpp"

class FreeRtosMutex : public IMutex {
public:
    FreeRtosMutex() {
        mHandle = xSemaphoreCreateBinaryStatic(&mBuffer);
        xSemaphoreGive(mHandle);
    }

    ~FreeRtosMutex() {
        vSemaphoreDelete(mHandle);
    }

    // Non-copyable, non-movable (semaphore handle is not relocatable)
    FreeRtosMutex(const FreeRtosMutex&) = delete;
    FreeRtosMutex& operator=(const FreeRtosMutex&) = delete;

    bool lock(uint32_t timeoutMs) override {
        return xSemaphoreTake(mHandle, pdMS_TO_TICKS(timeoutMs)) == pdTRUE;
    }

    void unlock() override {
        xSemaphoreGive(mHandle);
    }

private:
    SemaphoreHandle_t mHandle;
    StaticSemaphore_t mBuffer;
};
