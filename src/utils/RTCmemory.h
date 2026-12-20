//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __RTCMEMORY_HPP__
    #define __RTCMEMORY_HPP__

    #if defined(ENABLE_UTIL_RTCMEMORY)

        #include "utils/RTCstorage.h"

        #include "utils/SemaphoreLock.hpp"

        #include "RTCstorage.h"
        #include "SemaphoreLock.hpp"

extern RTC_NOINIT_ATTR RTCstorage RTCMEM;

class RTCmemory {
    public:
        static constexpr TickType_t mutexTimeout = 2000; // ms
        static constexpr uint32_t MAGIC_VALUE    = 0xA55AA55A;

        static RTCmemory& instance();

        void init();
        void reset();

        template <typename F> bool modify(F&& func) {
            SemaphoreLock lock(this->mutex, this->mutexTimeout);
            if (!lock)
                return false;

            func(RTCMEM);
            updateCRC();
            return true;
        }

        template <typename F> bool read(F&& func) {
            SemaphoreLock lock(this->mutex, this->mutexTimeout);
            if (!lock)
                return false;

            if (!this->valid)
                return false;

            func(RTCMEM);
            return true;
        }

        bool isValid();

        size_t getTotalRTCmemory();
        size_t getFreeRTCmemory();
        size_t getUsedRTCmemory();

    private:
        RTCmemory();
        ~RTCmemory();

        uint32_t calcCRC();
        void updateCRC();

        bool valid = false;

        SemaphoreHandle_t mutex;
        StaticSemaphore_t mutexBuffer;
};

    #endif /*ENABLE_UTIL_RTCMEMORY*/

#endif /*__RTCMEMORY_HPP__*/
