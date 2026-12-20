//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_UTIL_RTCMEMORY)

    #include <Arduino.h>
    #include <esp32/rtc.h>

    #include "utils/RTCmemory.h"

    #include "utils/Util.hpp"
    #include "utils/DebugPrint.hpp"

RTC_NOINIT_ATTR RTCstorage RTCMEM;

RTCmemory::RTCmemory() {
    this->mutex = xSemaphoreCreateBinaryStatic(&this->mutexBuffer);
    xSemaphoreGive(this->mutex);
}

RTCmemory::~RTCmemory() { vSemaphoreDelete(this->mutex); }

RTCmemory& RTCmemory::instance() {
    static RTCmemory instance;
    return instance;
}

void RTCmemory::init() {
    esp_reset_reason_t reason = esp_reset_reason();
    Log.info(DebugPrint::Function::System,
             "RTCmemory: init(): reset_reason=%u (0=UNKNOWN, 1=POWER_ON, 2=EXT, 3=SW, 4=PANIC, 5=INT_WDT, 6=TASK_WDT, "
             "7=WDT, 8=DEEPSLEEP, 9=BROWNOUT, 10=SDIO)",
             reason);

    this->valid = this->isValid();
    if (!this->valid)
        this->reset();
}

void RTCmemory::reset() {
    Log.info(DebugPrint::Function::System, "RTCmemory: reset(): before reset, magic=0x%08X, version=%u, crc=%u",
             RTCMEM.magic, RTCMEM.version, RTCMEM.crc);
    RTCMEM         = RTCstorage {};
    RTCMEM.magic   = MAGIC_VALUE;
    RTCMEM.version = UTIL_RTCSTORAGE_VERSION;
    #ifdef ENABLE_PLUGIN_HISTORY
    RTCMEM.graphPower.reset();
    RTCMEM.graphYield.reset();
    #endif /*ENABLE_PLUGIN_HISTORY*/
    this->updateCRC();
    Log.info(DebugPrint::Function::System, "RTCmemory: reset(): after reset, magic=0x%08X, version=%u, crc=%u",
             RTCMEM.magic, RTCMEM.version, RTCMEM.crc);
}

bool RTCmemory::isValid() {
    SemaphoreLock lock(this->mutex, this->mutexTimeout);
    if (!lock) {
        Log.error(DebugPrint::Function::System, "RTCmemory: SemaphoreLock failed.");
        return false;
    }

    // check magic
    if (RTCMEM.magic != MAGIC_VALUE) {
        Log.error(DebugPrint::Function::System, "RTCmemory: isValid(): magic failed (rtc: 0x%08X, value: 0x%08X)",
                  RTCMEM.magic, MAGIC_VALUE);
        return false;
    }

    // check version
    if (RTCMEM.version != UTIL_RTCSTORAGE_VERSION) {
        Log.error(DebugPrint::Function::System, "RTCmemory: isValid(): version failed (rtc: %u, value: %u)",
                  RTCMEM.version, UTIL_RTCSTORAGE_VERSION);
        return false;
    }

    // check crc
    uint32_t crc     = RTCMEM.crc;
    uint32_t calcCrc = this->calcCRC();
    if (crc != calcCrc) {
        Log.error(DebugPrint::Function::System, "RTCmemory: isValid(): crc failed (rtc: %u, value: %u)", crc, calcCrc);
        return false;
    }

    Log.info(DebugPrint::Function::System, "RTCmemory: valid");
    return true;
}

uint32_t RTCmemory::calcCRC() {
    uint32_t crc     = RTCMEM.crc;
    RTCMEM.crc       = 0; // set to 0 for crc calculation
    uint32_t calcCrc = Util::crc32((uint8_t*)&RTCMEM, sizeof(RTCMEM));
    RTCMEM.crc       = crc; // restore crc
    return calcCrc;
}

void RTCmemory::updateCRC() {
    RTCMEM.crc = this->calcCRC();
    Log.debug(DebugPrint::Function::System, "RTCmemory: updateCRC(): %u", RTCMEM.crc);
}

size_t RTCmemory::getTotalRTCmemory() {
    size_t total = 8192; // ESP32 RTC memory size: 8KB
    Log.verbose(DebugPrint::Function::System, "RTCmemory: getTotalRTCmemory(): %u Byte", total);
    return total;
}

size_t RTCmemory::getUsedRTCmemory() {
    SemaphoreLock lock(this->mutex, this->mutexTimeout);
    size_t used = 0;
    if (lock)
        used = sizeof(RTCMEM);
    Log.verbose(DebugPrint::Function::System, "RTCmemory: getUsedRTCmemory(): %u Byte", used);
    return used;
}

size_t RTCmemory::getFreeRTCmemory() { return (size_t)(getTotalRTCmemory() - getUsedRTCmemory()); }

#endif /*ENABLE_UTIL_RTCMEMORY*/