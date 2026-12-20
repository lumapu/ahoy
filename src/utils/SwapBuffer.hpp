//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SWAPBUFFER_HPP__
    #define __SWAPBUFFER_HPP__

    #include <array>
    #include <vector>
    #include <utility>
    #include <atomic>
    #include <freertos/FreeRTOS.h>
    #include "utils/SemaphoreLock.hpp"

template <typename T, size_t CAPACITY = 50, TickType_t TIMEOUT = portMAX_DELAY> class SwapBuffer {
    public:
        explicit SwapBuffer(bool allocateNow = true)
            : wrBuf(&buffer[0])
            , rdBuf(&buffer[1])
            , timeoutCnt(0)
            , overflowCnt(0)
            , active(false) {
            mutex = xSemaphoreCreateBinaryStatic(&mutexBuffer);
            xSemaphoreGive(mutex);

            if (allocateNow)
                allocate();
        }

        // disable copy constructor and copy assignment
        SwapBuffer(const SwapBuffer&)            = delete;
        SwapBuffer& operator=(const SwapBuffer&) = delete;

        virtual ~SwapBuffer() = default;

        bool allocate(TickType_t timeout = TIMEOUT) {
            SemaphoreLock lock(mutex, timeout);
            if (!lock)
                return false;
            if (active)
                return true;
            if (CAPACITY) {
                buffer[0].reserve(CAPACITY);
                buffer[1].reserve(CAPACITY);
            }
            active = true;
            return true;
        }

        void release(TickType_t timeout = TIMEOUT) {
            SemaphoreLock lock(mutex, timeout);
            if (!lock)
                return;
            active = false;
            std::vector<T>().swap(buffer[0]);
            std::vector<T>().swap(buffer[1]);
        }

        bool isActive() const { return active; }

        bool add(T&& data, TickType_t timeout = TIMEOUT) {
            bool retval = false;
            if (!active)
                return false;
            SemaphoreLock lock(mutex, timeout);
            if (lock && !active)
                return false;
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
            if (!active)
                return false;
            SemaphoreLock lock(mutex, timeout);
            if (lock && !active)
                return false;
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

        std::tuple<std::vector<T>&, uint32_t, uint32_t> consume(TickType_t timeout = TIMEOUT) {
            SemaphoreLock lock(mutex, timeout);
            if (lock) {
                rdBuf->clear();
                std::swap(wrBuf, rdBuf);
            }
            return {*rdBuf, this->timeoutCnt.exchange(0), this->overflowCnt.exchange(0)};
        }

    private:
        std::array<std::vector<T>, 2> buffer;
        std::vector<T>* wrBuf;
        std::vector<T>* rdBuf;

        std::atomic<uint32_t> timeoutCnt;
        std::atomic<uint32_t> overflowCnt;
        std::atomic<bool> active;

        SemaphoreHandle_t mutex;
        StaticSemaphore_t mutexBuffer;
};

#endif /*__SWAPBUFFER_HPP__*/
