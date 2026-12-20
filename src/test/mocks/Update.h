//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

// Minimal stand-in for the Arduino-ESP32 `Update` singleton.
struct MockUpdate {
        bool beginResult          = true;
        bool endResult            = true;
        bool failWrites           = false;
        int beginCalls            = 0;
        int endCalls              = 0;
        size_t lastBeginSize      = 0;
        size_t bytesWritten       = 0;
        bool lastEndEvenIfPartial = false;

        bool begin(size_t size) {
            ++beginCalls;
            lastBeginSize = size;
            return beginResult;
        }
        size_t write(uint8_t*, size_t len) {
            if (failWrites)
                return 0;
            bytesWritten += len;
            return len;
        }
        bool end(bool evenIfPartial = false) {
            ++endCalls;
            lastEndEvenIfPartial = evenIfPartial;
            return endResult;
        }
        const char* errorString() { return "mock update error"; }

        void reset() { *this = MockUpdate {}; }
};

inline MockUpdate Update;
