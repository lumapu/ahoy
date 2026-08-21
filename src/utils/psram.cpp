//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_UTIL_PSRAM)



#include "utils/psram.h"

#include <esp_heap_caps.h>



PSRAM::PSRAM() {
    this->usePSRAM = psramFound();
    this->psramMutex = xSemaphoreCreateMutex();
}



PSRAM& PSRAM::instance() {
    static PSRAM instance;
    return instance;
}



void PSRAM::init() {
    if (!this->usePSRAM || !this->psramMutex) {
        return;
    }
}



void* PSRAM::allocatePSRAM(size_t size) {
    if (!this->usePSRAM || size == 0 || !this->psramMutex) {
        return nullptr;
    }

    if (xSemaphoreTake(this->psramMutex, portMAX_DELAY) == pdTRUE) {
        void* ptr = ps_malloc(size);
        xSemaphoreGive(this->psramMutex);
        return ptr;
    }

    return nullptr;
}



void* PSRAM::reallocatePSRAM(void* ptr, size_t new_size) {
    if (!this->usePSRAM || !this->psramMutex) {
        return nullptr;
    }

    if (new_size == 0) {
        if (ptr) freePSRAM(ptr);  // realloc(ptr, 0) verhält sich wie free
        return nullptr;
    }

    if (xSemaphoreTake(this->psramMutex, portMAX_DELAY) == pdTRUE) {
        void* newPtr = ps_realloc(ptr, new_size);
        xSemaphoreGive(this->psramMutex);
        return newPtr;
    }

    return nullptr;
}



void PSRAM::freePSRAM(void* ptr) {
    if (ptr == nullptr || !this->psramMutex) {
        return;
    }

    if (xSemaphoreTake(this->psramMutex, portMAX_DELAY) == pdTRUE) {
        heap_caps_free(ptr);
        xSemaphoreGive(this->psramMutex);
    }
}



bool PSRAM::isPSRAMAvailable() const{
    return this->usePSRAM;
}



bool PSRAM::getUsePSRAM() const {
    return this->usePSRAM;
}



size_t PSRAM::getTotalPSRAM() {
    return heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
}



size_t PSRAM::getFreePSRAM() {
    return heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
}



size_t PSRAM::getUsedPSRAM() {
    return this->getTotalPSRAM() - this->getFreePSRAM();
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