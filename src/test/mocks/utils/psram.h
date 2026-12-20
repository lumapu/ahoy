//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#include <ArduinoJson.h>
#include <cstdlib>

class PSRAM {
    public:
        static PSRAM& instance() {
            static PSRAM allocator;
            return allocator;
        }

        void* allocatePSRAM(size_t size) { return std::malloc(size); }
        void freePSRAM(void* ptr) { std::free(ptr); }
};

struct PSRAMAllocator : ArduinoJson::Allocator {
        void* allocate(size_t size) override { return std::malloc(size); }
        void deallocate(void* ptr) override { std::free(ptr); }
        void* reallocate(void* ptr, size_t size) override { return std::realloc(ptr, size); }
};
