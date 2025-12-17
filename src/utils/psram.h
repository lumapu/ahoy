//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_UTIL_PSRAM)

#ifndef __UTIL_PSRAM_H__
#define __UTIL_PSRAM_H__

#pragma once



#include <Arduino.h>
#include <freertos/FreeRTOS.h>

#include "freertos/semphr.h"



class PSRAM {
   public:
    static PSRAM& instance();

    void init();

    void* allocatePSRAM(size_t size);
    void freePSRAM(void* ptr);

    bool isPSRAMAvailable();
    bool getUsePSRAM();

    size_t getTotalPSRAM();
    size_t getFreePSRAM();
    size_t getUsedPSRAM();
    size_t getLargestFreeBlockPSRAM();
    uint8_t getFragPSRAM();

   private:
    PSRAM();

    SemaphoreHandle_t psramMutex;

    bool usePSRAM;
};



#endif /*__UTIL_PSRAM_H__*/

#endif /*ENABLE_UTIL_PSRAM*/