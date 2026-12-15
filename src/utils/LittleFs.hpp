//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __LITTLEFS_HPP__
    #define __LITTLEFS_HPP__

    #if defined(UTIL_LFS)

        #include <Arduino.h>
        #include "freertos/semphr.h"
        #include "SemaphoreLock.hpp"

class LittleFs {
    public:
        static LittleFs& instance();

        void init();
        void stop();
        bool format();

        SemaphoreLock lock(TickType_t timeout = portMAX_DELAY);

    private:
        LittleFs();
        SemaphoreHandle_t _mutex;
};

    #endif /*UTIL_LFS*/

#endif /*__LITTLEFS_HPP__*/
