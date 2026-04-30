//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_UTIL_RTCMEMORY)



#include <Arduino.h>
#include <esp32/rtc.h>

#include "RTCmemory.h"

#include "DebugPrint.hpp"



RTC_NOINIT_ATTR RTCstorage RTCMEM;



RTCmemory::RTCmemory() {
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
    if (!this->isValid()) {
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
        Log.error(DebugPrint::Function::System, "RTCmemory: isValid(): magic failed (rtc: %d, value: %d)", RTCMEM.magic, MAGIC_VALUE);
        return false;
    }

    // check version
    if (RTCMEM.version != UTIL_RTCSTORAGE_VERSION) {
        Log.error(DebugPrint::Function::System, "RTCmemory: isValid(): version failed (rtc: %d, value: %d)", RTCMEM.version, UTIL_RTCSTORAGE_VERSION);
        return false;
    }

    // check crc
    uint32_t crc = RTCMEM.crc;
    uint32_t calcCrc = this->calcCRC();
    if (crc != calcCrc) {
        Log.info(DebugPrint::Function::System, "RTCmemory: isValid(): crc failed (rtc: %d, value: %d)", crc, calcCrc);
        return false;
    }

    Log.debug(DebugPrint::Function::System, "RTCmemory: isValid() true");
    return true;
}



void RTCmemory::reset() {
    RTCMEM = RTCstorage{};
    RTCMEM.magic = MAGIC_VALUE;
    RTCMEM.version = UTIL_RTCSTORAGE_VERSION;
    this->updateCRC();
    Log.debug(DebugPrint::Function::System, "RTCmemory: reset(): magic: %d, version: %d, crc: %d", RTCMEM.magic, RTCMEM.version, RTCMEM.crc);
}



uint32_t RTCmemory::calcCRC() {
    uint32_t crc = RTCMEM.crc;
    RTCMEM.crc = 0; // set to 0 for crc calculation
    uint32_t calcCrc = ah::crc32((uint8_t*)&RTCMEM, sizeof(RTCMEM));
    RTCMEM.crc = crc; // restore crc
    Log.debug(DebugPrint::Function::System, "RTCmemory: calcCRC(): crc: %d", calcCrc);
    return calcCrc;
}



void RTCmemory::updateCRC() {
    RTCMEM.crc = this->calcCRC();
    Log.debug(DebugPrint::Function::System, "RTCmemory: updateCRC(): %d", RTCMEM.crc);
}



size_t RTCmemory::getTotalRTCmemory() {
    size_t total = 8192;    // ESP32 RTC memory size: 8KB
    Log.verbose(DebugPrint::Function::System, "RTCmemory: getTotalRTCmemory(): %d Byte", total);
    return total;
}



size_t RTCmemory::getUsedRTCmemory() {
    SemaphoreLock lock(this->mutex, this->mutexTimeout);
    size_t used = 0;
    if (lock) used = sizeof(RTCMEM);
    Log.verbose(DebugPrint::Function::System, "RTCmemory: getUsedRTCmemory(): %d Byte", used);
    return used;
}



size_t RTCmemory::getFreeRTCmemory() {
    return (size_t)(getTotalRTCmemory() - getUsedRTCmemory());
}



#endif /*ENABLE_UTIL_RTCMEMORY*/