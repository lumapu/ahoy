//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(UTIL_LFS)

#ifndef __LITTLEFS_HPP__
#define __LITTLEFS_HPP__

#pragma once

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

#endif /*__LITTLEFS_HPP__*/

#endif /*UTIL_LFS*/