//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "Settings.h"
#include "../hm/NrfRadio.hpp"
#if defined(ESP32)
#include "../hms/CmtRadio.hpp"
#endif

Settings::Settings(HmSystem *sys)
    : settings {
        &this->cfg.sys,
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
    }
    , sys {sys}
    , jsonSize {0}
{
    this->cfg.valid = false;
    this->cfg.sys.setHmSystem(sys);
}

void Settings::setup(Config *&c) {
    c = &this->cfg;

    this->cfg.valid = false;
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

    Log.info("init LittleFs");

    if(!LittleFS.begin(LITTLFS_FALSE)) {
        Log.info(".. format ..");
        LittleFS.format();
        if(LittleFS.begin(LITTLFS_TRUE))
            Log.info(".. success");
        else
            Log.info(".. failed");
    } else
        Log.info(" .. done");

    readSettings("/settings.json");
}

void Settings::stop() {
    LittleFS.end();
}

bool Settings::readSettings(const char* path) {
    File fp = LittleFS.open(path, "r");
    this->cfg.valid = false;
    if(fp) {
        //----
        //DPRINTLN(DBG_INFO, fp.readString());
        //fp.seek(0, SeekSet);
        //----

        DynamicJsonDocument root(MAX_ALLOWED_BUF_SIZE);
        DeserializationError err = deserializeJson(root, fp);
        if(!err && (root.size() > 0)) {
            this->cfg.valid = true;
            fromJson(root.as<JsonObject>());
        }

        this->jsonSize = root.memoryUsage();
        if(this->jsonSize < 5000)
            this->jsonSize = 5000;

        fp.close();
    }

    return this->cfg.valid;
}

uint32_t Settings::getJsonSize() {
    return this->jsonSize;
}

bool Settings::saveSettings() {
    bool retval = true;
    Log.debug("save settings");

    DynamicJsonDocument json(MAX_ALLOWED_BUF_SIZE);
    JsonObject root = json.to<JsonObject>();

    for (const auto& elm : settings) {
        elm->toJson(root[elm->getKey()].to<JsonObject>(), true);
    }

    //json[F("version")] = CONFIG_VERSION;

    #if DEBUG_LEVEL >= DBG_DEBUG
    Log.debug("memory usage: %d", json.memoryUsage());
    Log.debug("capacity: %d", json.capacity());
    Log.debug("max alloc: %d", MAX_ALLOWED_BUF_SIZE);
    #endif

    if(json.overflowed()) {
        Log.error("buffer too small!");
        retval = false;
    }

    File fp = LittleFS.open("/settings.json", "w");
    if(!fp) {
        Log.error("can't open settings file!");
        retval = false;
    }

    if(0 == serializeJson(root, fp)) {
        Log.error("can't write settings file!");
        retval = false;
    }

    this->jsonSize = json.memoryUsage();

    fp.close();

    Log.info("settings saved");

    return retval;
}


bool Settings::eraseSettings() {
    return LittleFS.format();
}

void Settings::toJson(JsonObject obj) {
    for (const auto& elm : settings) {
        elm->toJson(obj.createNestedObject(elm->getKey()));
    }
}

bool Settings::fromJson(JsonObject obj) {
    for (const auto& elm : settings) {
        if(obj.containsKey(elm->getKey()))
            elm->fromJson(obj[elm->getKey()]);
    }

    this->sys->loopThroughRadios([this](Radio* radio) {
        if(Radio::Type::NRF == radio->getType()) {
            #if defined(SPI_HAL)
            ((NrfRadio*)radio)->setup(
                this->cfg.nrf.pinMosi,
                this->cfg.nrf.pinMiso,
                this->cfg.nrf.pinSclk,
                this->cfg.nrf.pinCe,
                this->cfg.nrf.pinCs,
                this->cfg.nrf.pinIrq
            );
            #else
                #if defined(ESP32)
                    #if CONFIG_IDF_TARGET_ESP32C3 || CONFIG_IDF_TARGET_ESP32S2 || CONFIG_IDF_TARGET_ESP32S3
                        #define SPI_CLASS SPIClass(HSPI)
                    #else
                        #define SPI_CLASS SPIClass(VSPI)
                    #endif
                    ((NrfRadio*)radio)->setup(new SPI_CLASS,
                    this->cfg.nrf.pinCe,
                    this->cfg.nrf.pinCs,
                    this->cfg.nrf.pinIrq);
                #endif
            #endif
        }
        #if defined(ESP32)
        else if(Radio::Type::CMT == radio->getType()) {
            ((CmtRadio*)radio)->setup(this->cfg.serial.debug, this->cfg.serial.privacyLog, this->cfg.serial.printWholeTrace, this->cfg.sys.region);
        #endif
        }
        radio->setDebugOptions(this->cfg.serial.debug, this->cfg.serial.privacyLog, this->cfg.serial.printWholeTrace);
    });

    return this->saveSettings();
}
