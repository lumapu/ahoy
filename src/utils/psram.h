//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_UTIL_PSRAM)

#ifndef __UTIL_PSRAM_H__
#define __UTIL_PSRAM_H__



#include <Arduino.h>
#include <freertos/FreeRTOS.h>

#include "freertos/semphr.h"



class PSRAM {
   public:
    static PSRAM& instance();

    void init();

    void* allocatePSRAM(size_t size);
    void* reallocatePSRAM(void* ptr, size_t new_size);
    void freePSRAM(void* ptr);

    bool isPSRAMAvailable() const;
    bool getUsePSRAM() const;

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



struct PSRAMAllocator {
    void* allocate(size_t size) {
        return PSRAM::instance().allocatePSRAM(size);
    }
    void deallocate(void* ptr) {
        PSRAM::instance().freePSRAM(ptr);
    }
    void* reallocate(void* ptr, size_t new_size) {
        return PSRAM::instance().reallocatePSRAM(ptr, new_size);
    }
};



#endif /*__UTIL_PSRAM_H__*/

#endif /*ENABLE_UTIL_PSRAM*/