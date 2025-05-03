//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <LittleFS.h>
#include "Settings.h"
#include "utils/lfs.h"

#include "../hm/NrfRadio.hpp"
#if defined(ESP32)
    #include "../hms/CmtRadio.hpp"
#endif

Settings::Settings(HmSystem *sys)
    : settings {
        &this->cfg.sys,
        #if defined(UTIL_I2C)
            &this->cfg.i2c,
        #endif
        #if defined(UTIL_STORE)
            &this->cfg.store,
        #endif
        &this->cfg.wifi,
        #if defined(ETHERNET)
            &this->cfg.eth,
        #endif
        &this->cfg.ip,
        &this->cfg.ntp,
        &this->cfg.mqtt,
        &this->cfg.nrf,
        #if defined(ESP32)
            &this->cfg.cmt,
        #endif
        &this->cfg.sun,
        &this->cfg.serial,
        &this->cfg.led,
        &this->cfg.dtu,
        &this->cfg.display,
        &this->cfg.web
        #if defined(PLUGIN_POWERMETER)
            , &this->cfg.powermeter
        #endif
        #if defined(PLUGIN_CONSUMER)
            , &this->cfg.consumer
        #endif
        #if defined(PLUGIN_ZEROEXPORT)
            , &this->cfg.zeroExport
        #endif
        #if defined(PLUGIN_BATTERY)
            , &this->cfg.battery
        #endif
    }
    , sys {sys}
    , jsonSize {0}
{
    this->cfg.sys.setHmSystem(sys);
}

void Settings::setup(Config *&c) {
    c = &this->cfg;

    // #if !defined(ESP32)
    //     LittleFSConfig lfscfg;
    //     lfscfg.setAutoFormat(false);
    //     LittleFS.setConfig(lfscfg);
    //     #define LITTLFS_TRUE
    //     #define LITTLFS_FALSE
    // #else
    //     #define LITTLFS_TRUE true
    //     #define LITTLFS_FALSE false
    // #endif

    // Log.info("init LittleFs");

    // if(!LittleFS.begin(LITTLFS_FALSE)) {
    //     Log.info(".. format ..");
    //     LittleFS.format();
    //     if(LittleFS.begin(LITTLFS_TRUE))
    //         Log.info(".. success");
    //     else
    //         Log.info(".. failed");
    // } else
    //     Log.info(" .. done");

    readSettings("/settings.json");
}

//void Settings::stop() {
    // LittleFS.end();
//}

bool Settings::readSettings(const char* path) {
    bool retval = false;
    if (LFS::instance().lock(portMAX_DELAY))
    {
        File fp = LittleFS.open(path, "r");
        if(fp) {
            //----
            // Log.info("%s", fp.readString());
            // fp.seek(0, SeekSet);
            //----

            DynamicJsonDocument root(ah::getMaxAllocHeap());
            DeserializationError err = deserializeJson(root, fp);
            if(!err && (root.size() > 0)) {
                root.shrinkToFit();
                fromJson(root.as<JsonObject>());
                retval = true;
            }

            this->jsonSize = root.memoryUsage();
            if(this->jsonSize < 5000)
                this->jsonSize = 5000;

            fp.close();
        }
        LFS::instance().unlock();
    }
    else
    {
        Log.error("LFS lock timeout.");
    }
    return retval;
}

uint32_t Settings::getJsonSize() {
    return this->jsonSize;
}

bool Settings::saveSettings() {
    bool retval = true;
    Log.debug("save settings");

    DynamicJsonDocument json(ah::getMaxAllocHeap());
    JsonObject obj = json.to<JsonObject>();

    for (const auto& elm : settings) {
        elm->toJson(obj[elm->getKey()].to<JsonObject>(), true);
        if(json.overflowed()) {
            Log.error("buffer too small!");
            retval = false;
            break;
        }
    }

    #if DEBUG_LEVEL >= DBG_DEBUG
    Log.debug("memory usage: %d", json.memoryUsage());
    Log.debug("capacity: %d", json.capacity());
    #endif

    if(retval) {
        if (LFS::instance().lock(portMAX_DELAY))
        {
            File fp = LittleFS.open("/settings.json", "w");
            if(!fp) {
                Log.error("can't open settings file!");
                retval = false;
            }

            if(0 == serializeJson(obj, fp)) {
                Log.error("can't write settings file!");
                retval = false;
            }

            this->jsonSize = json.memoryUsage();
            fp.close();
            LFS::instance().unlock();
        }
        else
        {
            Log.error("LFS lock timeout.");
        }
    }

    if(retval)
        Log.info("settings saved");

    return retval;
}


//bool Settings::eraseSettings() {
    // return LittleFS.format();
//}

void Settings::toJson(JsonObject obj) {
    for (const auto& elm : settings) {
        elm->toJson(obj.createNestedObject(elm->getKey()));
    }
}

bool Settings::fromJson(JsonObject obj) {
    for (const auto& elm : settings) {
        if(obj.containsKey(elm->getKey())) {
            elm->fromJson(obj[elm->getKey()]);
            elm->setup();
        }
    }

    this->sys->loopThroughRadios([this](Radio* radio) {
        radio->setDebugOptions(this->cfg.serial.debug, this->cfg.serial.privacyLog, this->cfg.serial.printWholeTrace);
    });

    return true;
}
