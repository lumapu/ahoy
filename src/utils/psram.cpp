//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_UTIL_PSRAM)



#include "psram.h"

#include "utils/DebugPrint.hpp"

#include "esp_heap_caps.h"



PSRAM::PSRAM() {
    this->usePSRAM = psramFound();

    this->psramMutex = xSemaphoreCreateMutex();
}



PSRAM& PSRAM::instance() {
    static PSRAM instance;
    return instance;
}



void PSRAM::init() {
    if (this->psramMutex == NULL) {
        this->psramMutex = xSemaphoreCreateMutex();
    }
}



void* PSRAM::allocatePSRAM(size_t size) {
    if (this->usePSRAM) {
        if (xSemaphoreTake(this->psramMutex, portMAX_DELAY) == pdTRUE) {
            void* ptr = ps_malloc(size);
            xSemaphoreGive(this->psramMutex);
            return ptr;
        }
    }
    return nullptr;
}



void PSRAM::freePSRAM(void* ptr) {
    if (ptr != nullptr) {
        if (xSemaphoreTake(this->psramMutex, portMAX_DELAY) == pdTRUE) {
            free(ptr);
            xSemaphoreGive(this->psramMutex);
        }
    }
}



bool PSRAM::isPSRAMAvailable() {
    return this->usePSRAM;
}



bool PSRAM::getUsePSRAM() {
    return this->usePSRAM;
}



size_t PSRAM::getTotalPSRAM() {
    return heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
}



size_t PSRAM::getFreePSRAM() {
    return heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
}



size_t PSRAM::getUsedPSRAM() {
    return this->getTotalPSRAM() - this->getFreePSRAM();;
}



size_t PSRAM::getLargestFreeBlockPSRAM() {
    return heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM);
}



uint8_t PSRAM::getFragPSRAM() {
    uint8_t frag = 0;
    size_t free = this->getFreePSRAM();
    if (free > 0) {
        int calc = 100 - ((this->getLargestFreeBlockPSRAM() * 100) / free);
        if (calc < 0) calc = 0;
        if (calc > 100) calc = 100;
        frag = static_cast<uint8_t>(calc);
    }
    return frag;
}



#endif /*ENABLE_UTIL_PSRAM*/