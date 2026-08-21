//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_UTIL_I2C)

#include "utils/i2c.h"

#include <Wire.h>
#include "utils/DebugPrint.hpp"

I2C& I2C::instance() {
    static I2C instance;
    return instance;
}

I2C::I2C() {
    _mutex = xSemaphoreCreateMutex();
}

void I2C::init(uint8_t pinSDA, uint8_t pinSCL, uint32_t freq) {
    Log.info(DebugPrint::Function::System, "I2C begin");
    Wire.begin(pinSDA, pinSCL, freq);
    Log.info(DebugPrint::Function::System, "... done.");
    delay(10);
}

bool I2C::lock(TickType_t timeout) {
    return xSemaphoreTake(_mutex, timeout) == pdTRUE;
}

void I2C::unlock() {
    xSemaphoreGive(_mutex);
}

#endif /*ENABLE_UTIL_I2C*/
