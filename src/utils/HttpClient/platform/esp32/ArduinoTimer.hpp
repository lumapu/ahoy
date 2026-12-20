//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __ARDUINOTIMER_HPP__
    #define __ARDUINOTIMER_HPP__

    #include <Arduino.h>
    #include "utils/HttpClient/platform/ITimer.hpp"

class ArduinoTimer : public ITimer {
    public:
        uint32_t now() const override { return millis(); }
        void yield() override { ::yield(); }
};

#endif /*__ARDUINOTIMER_HPP__*/
