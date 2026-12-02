//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once
#include <cstdint>

// controlable millis for testing
inline unsigned long mock_millis = 0;
inline unsigned long millis() { return mock_millis; }

namespace DebugPrint {
    enum class Function { ZeroExport };
}

struct DummyLog {
    template<typename... Args> void info(DebugPrint::Function, const char*, Args...) {}
    template<typename... Args> void verbose(DebugPrint::Function, const char*, Args...) {}
};

inline DummyLog Log;
