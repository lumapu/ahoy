//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#include <Arduino.h>
#include "../ITimer.hpp"

class ArduinoTimer : public ITimer {
public:
    uint32_t now() const override { return millis(); }
    void yield() override { ::yield(); }
};
