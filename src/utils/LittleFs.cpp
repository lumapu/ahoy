//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(UTIL_LFS)

    #include "utils/LittleFs.hpp"

    #include <LittleFS.h>
    #include "utils/DebugPrint.hpp"

LittleFs& LittleFs::instance() {
    static LittleFs instance;
    return instance;
}

LittleFs::LittleFs() { _mutex = xSemaphoreCreateMutex(); }

void LittleFs::init() {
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

    Log.info(DebugPrint::Function::System, "init LittleFS");

    if (!LittleFS.begin(LITTLFS_FALSE)) {
        Log.info(DebugPrint::Function::System, ".. format ..");
        LittleFS.format();
        if (LittleFS.begin(LITTLFS_TRUE)) {
            Log.info(DebugPrint::Function::System, ".. success");
        } else {
            Log.info(DebugPrint::Function::System, ".. failed");
        }
    } else {
        Log.info(DebugPrint::Function::System, " .. done");
    }
}

void LittleFs::stop() {
    SemaphoreLock lock(_mutex);
    if (!lock)
        return;

    LittleFS.end();
}

bool LittleFs::format() {
    SemaphoreLock lock(_mutex);
    if (!lock)
        return false;

    return LittleFS.format();
}

SemaphoreLock LittleFs::lock(TickType_t timeout) { return SemaphoreLock(_mutex, timeout); }

#endif /*UTIL_LFS*/
