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
#include "SemaphoreLock.hpp"

template <typename T, size_t CAPACITY = 50, TickType_t TIMEOUT = portMAX_DELAY>
class SwapBuffer {
public:
    SwapBuffer()
        : wrBuf(&buffer[0])
        , rdBuf(&buffer[1])
        , timeoutCnt(0)
        , overflowCnt(0)
    {
        if(CAPACITY) {
            buffer[0].reserve(CAPACITY);
            buffer[1].reserve(CAPACITY);
        }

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
            if ((CAPACITY == 0) || (wrBuf->size() < CAPACITY)) {
                wrBuf->push_back(std::move(data));
                retval = true;
            } else
                overflowCnt++;
        } else
            timeoutCnt++;
        return retval;
    }

    bool add(const T& data, TickType_t timeout = TIMEOUT) {
        bool retval = false;
        SemaphoreLock lock(mutex, timeout);
        if (lock) {
            if ((CAPACITY == 0) || (wrBuf->size() < CAPACITY)) {
                wrBuf->push_back(data);
                retval = true;
            } else
                overflowCnt++;
        } else
            timeoutCnt++;
        return retval;
    }

    std::tuple<std::vector<T>&,uint32_t,uint32_t> consume(TickType_t timeout = TIMEOUT) {
        SemaphoreLock lock(mutex, timeout);
        if (lock) {
            rdBuf->clear();
            std::swap(wrBuf, rdBuf);
        }
        return { *rdBuf, this->timeoutCnt.exchange(0), this->overflowCnt.exchange(0) };
    }

private:
    std::array<std::vector<T>, 2> buffer;
    std::vector<T>* wrBuf;
    std::vector<T>* rdBuf;

    std::atomic<uint32_t> timeoutCnt;
    std::atomic<uint32_t> overflowCnt;

    SemaphoreHandle_t mutex;
    StaticSemaphore_t mutexBuffer;
};

#endif // __DOUBLE_BUFFER_HPP__