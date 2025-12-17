//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_UTIL_RTCMEMORY)

#ifndef __UTIL_RTCMEMORY_H__
#define __UTIL_RTCMEMORY_H__

#pragma once



#include "RTCstorage.h"

#include "SemaphoreLock.hpp"



extern RTC_DATA_ATTR RTCstorage RTCMEM;



class RTCmemory {
    public:
        static constexpr TickType_t mutexTimeout = 2000; // ms
        static constexpr uint32_t MAGIC_VALUE = 0xA55AA55A;

        static RTCmemory& instance();

        void init();
        RTCstorage* getData();

        bool isValid();
        void reset();

        uint32_t calcCRC();
        void updateCRC();

        size_t getTotalRTCmemory();
        size_t getFreeRTCmemory();
        size_t getUsedRTCmemory();

    private:
        RTCmemory();
        ~RTCmemory();

        SemaphoreHandle_t mutex;
        StaticSemaphore_t mutexBuffer;

//        bool usePSRAM;
};



#endif /*__UTIL_RTCMEMORY_H__*/

#endif /*ENABLE_UTIL_RTCMEMORY*/