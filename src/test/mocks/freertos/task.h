//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#include "FreeRTOS.h"
#include <cstdint>

typedef void* TaskHandle_t;
typedef void (*TaskFunction_t)(void*);

struct MockTaskState {
        uint32_t createCalls                   = 0;
        uint32_t deleteCalls                   = 0;
        uint32_t notifyFromIsrCalls            = 0;
        uint32_t notifyTakeCalls               = 0;
        BaseType_t nextHigherPriorityTaskWoken = pdFALSE;
        TaskHandle_t lastCreatedHandle         = nullptr;
        TaskHandle_t lastDeletedHandle         = nullptr;

        void reset() {
            createCalls                 = 0;
            deleteCalls                 = 0;
            notifyFromIsrCalls          = 0;
            notifyTakeCalls             = 0;
            nextHigherPriorityTaskWoken = pdFALSE;
            lastCreatedHandle           = nullptr;
            lastDeletedHandle           = nullptr;
        }
};

inline MockTaskState& getMockTask() {
    static MockTaskState state;
    return state;
}

inline BaseType_t xTaskCreatePinnedToCore(TaskFunction_t pvTaskCode, const char* const pcName,
                                          const uint32_t usStackDepth, void* const pvParameters, BaseType_t uxPriority,
                                          TaskHandle_t* const pvCreatedTask, const BaseType_t xCoreID) {
    (void)pvTaskCode;
    (void)pcName;
    (void)usStackDepth;
    (void)pvParameters;
    (void)uxPriority;
    (void)xCoreID;

    auto& state = getMockTask();
    ++state.createCalls;
    TaskHandle_t handle     = reinterpret_cast<TaskHandle_t>(static_cast<uintptr_t>(0x1000u + state.createCalls));
    state.lastCreatedHandle = handle;
    if (pvCreatedTask != nullptr) {
        *pvCreatedTask = handle;
    }
    return pdPASS;
}

inline void vTaskDelete(TaskHandle_t xTaskToDelete) {
    auto& state = getMockTask();
    ++state.deleteCalls;
    state.lastDeletedHandle = xTaskToDelete;
}

inline void vTaskNotifyGiveFromISR(TaskHandle_t xTaskToNotify, BaseType_t* pxHigherPriorityTaskWoken) {
    (void)xTaskToNotify;
    auto& state = getMockTask();
    ++state.notifyFromIsrCalls;
    if (pxHigherPriorityTaskWoken != nullptr) {
        *pxHigherPriorityTaskWoken = state.nextHigherPriorityTaskWoken;
    }
}

inline uint32_t ulTaskNotifyTake(BaseType_t xClearCountOnExit, TickType_t xTicksToWait) {
    (void)xClearCountOnExit;
    (void)xTicksToWait;
    ++getMockTask().notifyTakeCalls;
    return 1u;
}
