//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(UTIL_LFS)

#include "lfs.h"

#include <LittleFS.h>
#include "utils/DebugPrint.hpp"

LFS& LFS::instance() {
    static LFS instance;
    return instance;
}

LFS::LFS() {
    _mutex = xSemaphoreCreateMutex();
}

void LFS::init() {
    #if !defined(ESP32)
        LittleFSConfig lfscfg;
        lfscfg.setAutoFormat(false);
        LittleFS.setConfig(lfscfg);
        #define LITTLFS_TRUE
        #define LITTLFS_FALSE
    #else
        #define LITTLFS_TRUE true
        #define LITTLFS_FALSE false
    #endif

    Log.info("init LittleFS");

    if (!LittleFS.begin(LITTLFS_FALSE))
    {
        Log.info(".. format ..");
        LittleFS.format();
        if(LittleFS.begin(LITTLFS_TRUE))
        {
            Log.info(".. success");
        }
        else
        {
            Log.info(".. failed");
        }
    }
    else
    {
        Log.info(" .. done");
    }
}

void LFS::stop() {
    if (this->lock()) {
        LittleFS.end();
        this->unlock();
    }
}

bool LFS::format() {
    bool result = false;
    if (this->lock()) {
        result = LittleFS.format();
        this->unlock();
    }
    return result;
}

bool LFS::lock(TickType_t timeout) {
    return xSemaphoreTake(_mutex, timeout) == pdTRUE;
}

void LFS::unlock() {
    xSemaphoreGive(_mutex);
}

#endif /*UTIL_LFS*/