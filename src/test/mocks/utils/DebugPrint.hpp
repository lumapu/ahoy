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
    enum class Function : uint16_t {
        None       = 0x0000,
        Unfiltered = 0xFFFF,
        System     = 0x0001,
        Inverter   = 0x0002,
        Web        = 0x0004,
        ZeroExport = 0x0008,
        Powermeter = 0x0010,
        Consumer   = 0x0020,
        Battery    = 0x0040,
        Forecast   = 0x0080,
        Cashflow   = 0x0100,
        WireGuard  = 0x0200,
        Display    = 0x0400,
        History    = 0x0800,
        Mqtt       = 0x1000,
        HttpQueue  = 0x2000
        //, Default     = 0x0001 | 0x0002
    };
}

struct DummyLog {
    template<typename... Args> void error(DebugPrint::Function, const char*, Args...) {}
    template<typename... Args> void warn(DebugPrint::Function, const char*, Args...) {}
    template<typename... Args> void info(DebugPrint::Function, const char*, Args...) {}
    template<typename... Args> void debug(DebugPrint::Function, const char*, Args...) {}
    template<typename... Args> void verbose(DebugPrint::Function, const char*, Args...) {}
};

inline DummyLog Log;
