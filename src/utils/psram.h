//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __PSRAM_HPP__
    #define __PSRAM_HPP__

    #if defined(ENABLE_UTIL_PSRAM)

        #include <Arduino.h>
        #include <freertos/FreeRTOS.h>

        #include <freertos/semphr.h>

        #include "ArduinoJson.h"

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

struct PSRAMAllocator : ArduinoJson::Allocator {
        void* allocate(size_t size) override { return PSRAM::instance().allocatePSRAM(size); }
        void deallocate(void* ptr) override { PSRAM::instance().freePSRAM(ptr); }
        void* reallocate(void* ptr, size_t new_size) override {
            return PSRAM::instance().reallocatePSRAM(ptr, new_size);
        }
};

    #endif /*ENABLE_UTIL_PSRAM*/

#endif /*__PSRAM_HPP__*/
