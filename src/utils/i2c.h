//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_UTIL_I2C)

#ifndef I2C_H
#define I2C_H

#include <Arduino.h>
#include "freertos/semphr.h"

class I2C {
    public:
        static I2C& instance();
        void init(uint8_t pinSDA, uint8_t pinSCL, uint32_t freq = 0U);
        bool lock(TickType_t timeout = portMAX_DELAY);
        void unlock();
    private:
        I2C();
        SemaphoreHandle_t _mutex;
};

#endif /*I2C_H*/

#endif /*ENABLE_UTIL_I2C*/