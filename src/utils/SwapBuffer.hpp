//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __DOUBLE_BUFFER_HPP__
#define __DOUBLE_BUFFER_HPP__

#pragma once

#include <array>
#include <vector>
#include <utility>
#include <atomic>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

// TODO: add optional max size and counter of violations for the buffer

// RAII guard
class SemaphoreLock {
  public:
    explicit SemaphoreLock(SemaphoreHandle_t m, TickType_t timeout = portMAX_DELAY)
        : mutex(m)
        , acquired(xSemaphoreTake(mutex, timeout) == pdTRUE)
    {}

    ~SemaphoreLock() {
        if(acquired)
            xSemaphoreGive(mutex);
    }

    explicit operator bool() const { return acquired; }

    private:
        SemaphoreHandle_t mutex;
        bool acquired;
};

template <typename T, TickType_t TIMEOUT = portMAX_DELAY>
class SwapBuffer {
public:
    SwapBuffer()
        : wrBuf(&buffer[0])
        , rdBuf(&buffer[1])
        , timeoutCnt(0)
    {
        mutex = xSemaphoreCreateBinaryStatic(&mutexBuffer);
        xSemaphoreGive(mutex);
    }

    // disable copy constructor and copy assignment
    SwapBuffer(const SwapBuffer&) = delete;
    SwapBuffer& operator=(const SwapBuffer&) = delete;

    virtual ~SwapBuffer() = default;

    bool add(T&& data, TickType_t timeout = TIMEOUT) {
        bool retval = false;
        SemaphoreLock lock(mutex, timeout);
        if (lock) {
            wrBuf->push_back(std::move(data));
            retval = true;
        } else
            timeoutCnt++;
        return retval;
    }

    bool add(const T& data, TickType_t timeout = TIMEOUT) {
        bool retval = false;
        SemaphoreLock lock(mutex, timeout);
        if (lock) {
            wrBuf->push_back(data);
            retval = true;
        } else
            timeoutCnt++;
        return retval;
    }

    std::pair<std::vector<T>&,uint32_t> consume(TickType_t timeout = TIMEOUT) {
        rdBuf->clear();
        SemaphoreLock lock(mutex, timeout);
        if (lock)
            std::swap(wrBuf, rdBuf);
        return { *rdBuf, this->timeoutCnt.load() };
    }

private:
    std::array<std::vector<T>, 2> buffer;
    std::vector<T>* wrBuf;
    std::vector<T>* rdBuf;

    std::atomic<uint32_t> timeoutCnt;

    SemaphoreHandle_t mutex;
    StaticSemaphore_t mutexBuffer;
};

#endif // __DOUBLE_BUFFER_HPP__