//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(UTIL_LFS)

#include "lfs.h"

#include <LittleFS.h>
#include "DebugPrint.hpp"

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

    if (!LittleFS.begin(LITTLFS_FALSE)) {
        Log.info(".. format ..");
        LittleFS.format();
        if (LittleFS.begin(LITTLFS_TRUE)) {
            Log.info(".. success");
        } else {
            Log.info(".. failed");
        }
    } else {
        Log.info(" .. done");
    }
}

void LFS::stop() {
    SemaphoreLock lock(_mutex);
    if (!lock) return;

    LittleFS.end();
}

bool LFS::format() {
    SemaphoreLock lock(_mutex);
    if (!lock) return false;

    return LittleFS.format();
}

SemaphoreLock LFS::lock(TickType_t timeout) {
    return SemaphoreLock(_mutex, timeout);
}

#endif /*UTIL_LFS*/