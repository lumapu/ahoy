//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#include <cstdint>

// Abstraction over millis() and yield() — injectable for deterministic tests.
class ITimer {
public:
    virtual ~ITimer() = default;
    virtual uint32_t now() const = 0;
    virtual void yield() = 0;
};
