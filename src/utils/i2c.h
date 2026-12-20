//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __I2C_HPP__
    #define __I2C_HPP__

    #if defined(ENABLE_UTIL_I2C)

        #include <Arduino.h>
        #include <freertos/semphr.h>
        #include <Wire.h>

class I2C {
    public:
        static I2C& instance();
        void init(uint8_t pinSDA, uint8_t pinSCL, uint32_t freq = 0U);
        bool lock(TickType_t timeout = portMAX_DELAY);
        void unlock();
        bool isInitialized() const;

    private:
        I2C();
        SemaphoreHandle_t _mutex;
        bool wasInitialized;
};

    #endif /*ENABLE_UTIL_I2C*/

#endif /*__I2C_HPP__*/
