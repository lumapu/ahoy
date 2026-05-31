//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __UTIL_RTCMEMORY_H__
#define __UTIL_RTCMEMORY_H__

#if defined(ENABLE_UTIL_RTCMEMORY)

#pragma once



#include "RTCstorage.h"

#include "crc.h"
#include "SemaphoreLock.hpp"



extern RTC_NOINIT_ATTR RTCstorage RTCMEM;



class RTCmemory {
    public:
        static constexpr TickType_t mutexTimeout = 2000; // ms
        static constexpr uint32_t MAGIC_VALUE = 0xA55AA55A;

        static RTCmemory& instance();

        void init();

        template<typename F>
        bool modify(F&& func) {
            SemaphoreLock lock(this->mutex, this->mutexTimeout);
            if (!lock) return false;

            func(RTCMEM);
            updateCRC();
            return true;
        }

        template<typename F>
        bool read(F&& func) {
            SemaphoreLock lock(this->mutex, this->mutexTimeout);
            if (!lock) return false;

            if (!this->valid) return false;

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

        void reset();

        uint32_t calcCRC();
        void updateCRC();

        bool valid = false;

        SemaphoreHandle_t mutex;
        StaticSemaphore_t mutexBuffer;
};



#endif /*ENABLE_UTIL_RTCMEMORY*/

#endif /*__UTIL_RTCMEMORY_H__*/
