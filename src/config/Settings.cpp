//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "Settings.h"

Settings::Settings()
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
    }
{
    this->cfg.valid = false;
}

void Settings::setup(Config *&c) {
    c = &this->cfg;

    this->cfg.valid = false;
    #if !defined(ESP32)
        LittleFSConfig lfscfg;
        lsfcfg.setAutoFormat(false);
        LittleFS.setConfig(lsfcfg);
        #define LITTLFS_TRUE
        #define LITTLFS_FALSE
    #else
        #define LITTLFS_TRUE true
        #define LITTLFS_FALSE false
    #endif

    DPRINTLN(DBG_INFO, "init LittleFs");

    if(!LittleFS.begin(LITTLFS_FALSE)) {
        DPRINTLN(DBG_INFO, F(".. format .."));
        LittleFS.format();
        if(LittleFS.begin(LITTLFS_TRUE)) {
            DPRINTLN(DBG_INFO, F(".. success"));
        } else {
            DPRINTLN(DBG_INFO, F(".. failed"));
        }

    }
    else
        DPRINTLN(DBG_INFO, F(" .. done"));

    readSettings("/settings.json");
}

void Settings::stop() {
    LittleFS.end();
}

bool Settings::readSettings(const char* path) {
    File fp = LittleFS.open(path, "r");
    if(fp) {
        //----
        //DPRINTLN(DBG_INFO, fp.readString());
        //fp.seek(0, SeekSet);
        //----
        DynamicJsonDocument root(MAX_ALLOWED_BUF_SIZE);
        DeserializationError err = deserializeJson(root, fp);
        root.shrinkToFit();
        if(!err && (root.size() > 0)) {
            this->cfg.valid = true;

            for (const auto& elm : settings) {
                if(root.containsKey(elm->getKey()))
                    elm->fromJson(root[elm->getKey()]);
            }

            //getConfigVersion(root.as<JsonObject>());
        }

        fp.close();
    }

    return this->cfg.valid;
}

bool Settings::saveSettings() {
    bool retval = true;
    DPRINTLN(DBG_DEBUG, F("save settings"));

    DynamicJsonDocument json(MAX_ALLOWED_BUF_SIZE);
    JsonObject root = json.to<JsonObject>();

    for (const auto& elm : settings) {
        elm->toJson(root[elm->getKey()].to<JsonObject>(), true);
    }

    //json[F("version")] = CONFIG_VERSION;

    DPRINT(DBG_DEBUG, F("memory usage: "));
    DBGPRINTLN(String(json.memoryUsage()));
    DPRINT(DBG_DEBUG, F("capacity: "));
    DBGPRINTLN(String(json.capacity()));
    DPRINT(DBG_DEBUG, F("max alloc: "));
    DBGPRINTLN(String(MAX_ALLOWED_BUF_SIZE));

    if(json.overflowed()) {
        DPRINTLN(DBG_ERROR, F("buffer too small!"));
        retval = false;
    }

    File fp = LittleFS.open("/settings.json", "w");
    if(!fp) {
        DPRINTLN(DBG_ERROR, F("can't open settings file!"));
        retval = false;
    }

    if(0 == serializeJson(root, fp)) {
        DPRINTLN(DBG_ERROR, F("can't write settings file!"));
        retval = false;
    }

    fp.close();

    DPRINTLN(DBG_INFO, F("settings saved"));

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

    return this->saveSettings();
}
