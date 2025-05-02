//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(UTIL_LFS)

#ifndef LFS_H
#define LFS_H

#include <Arduino.h>
#include "freertos/semphr.h"

class LFS {
    public:
        static LFS& instance();
        void init();
        void stop();
        bool format();
        bool lock(TickType_t timeout = portMAX_DELAY);
        void unlock();
    private:
        LFS();
        SemaphoreHandle_t _mutex;
};

#endif /*LFS_H*/

#endif /*UTIL_LFS*/