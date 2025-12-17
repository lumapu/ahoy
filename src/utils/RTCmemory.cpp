//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_UTIL_RTCMEMORY)



#include <Arduino.h>
#include <esp32/rtc.h>

#include "RTCmemory.h"

#include "crc.h"



RTC_DATA_ATTR RTCstorage RTCMEM;



RTCmemory::RTCmemory() {
//    this->usePSRAM = psramFound();

    // Create the mutex
    this->mutex = xSemaphoreCreateBinaryStatic(&this->mutexBuffer);
    xSemaphoreGive(this->mutex);
}



RTCmemory::~RTCmemory() {
    vSemaphoreDelete(this->mutex);
}



RTCmemory& RTCmemory::instance() {
    static RTCmemory instance;
    return instance;
}



void RTCmemory::init() {
    if (this->isValid()) {
        this->reset();
    }
}



RTCstorage* RTCmemory::getData() {
    SemaphoreLock lock(this->mutex, this->mutexTimeout);
    if (lock) {
        return &RTCMEM;
    }
    return nullptr;
}



bool RTCmemory::isValid() {
    SemaphoreLock lock(this->mutex, this->mutexTimeout);

    // check magic
    if (RTCMEM.magic != MAGIC_VALUE) {
        return false;
    }

    // check version
    if (RTCMEM.version != UTIL_RTCSTORAGE_VERSION) {
        return false;
    }

    // check crc
    uint32_t crc = RTCMEM.crc;
    uint32_t calcCrc = this->calcCRC();
    if (crc != calcCrc) {
        return false;
    }

    return true;
}



void RTCmemory::reset() {
    SemaphoreLock lock(this->mutex, this->mutexTimeout);
    if (lock) {
        RTCMEM = RTCstorage{};
        RTCMEM.magic = MAGIC_VALUE;
        RTCMEM.version = UTIL_RTCSTORAGE_VERSION;
        this->updateCRC();
    }
}



uint32_t RTCmemory::calcCRC() {
    SemaphoreLock lock(this->mutex, this->mutexTimeout);
    if (lock) {
        uint32_t crc = RTCMEM.crc;
        RTCMEM.crc = 0; // set to 0 for crc calculation
        uint32_t calcCrc = ah::crc32((uint8_t*)&RTCMEM, sizeof(RTCMEM));
        RTCMEM.crc = crc; // restore crc
        return calcCrc;
    }

    return 0;
}



void RTCmemory::updateCRC() {
    SemaphoreLock lock(this->mutex, this->mutexTimeout);
    if (lock) {
        RTCMEM.crc = this->calcCRC();
    }
}



size_t RTCmemory::getTotalRTCmemory() {
    size_t total = 8192;  // ESP32 RTC memory size: 8KB
    return total;
}



size_t RTCmemory::getUsedRTCmemory() {
    SemaphoreLock lock(this->mutex, this->mutexTimeout);
    if (!lock) {
        size_t total = sizeof(RTCMEM);
        return total;
    }

    return 0;
}



size_t RTCmemory::getFreeRTCmemory() {
    size_t used = getUsedRTCmemory();
    size_t total = getTotalRTCmemory();
    size_t free = total - used;
    return free;
}



#endif /*ENABLE_UTIL_RTCMEMORY*/