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

Settings::Settings(HmSystem *sys, SettingsUpdatedNotifier notifier)
    : settings {
        &this->cfg.sys,
        #if defined(UTIL_I2C)
            &this->cfg.i2c,
        #endif
        #if defined(UTIL_STORE)
            &this->cfg.nvs,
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
    , settingsUpdatedNotifier {notifier}
    , crcValid {false}
{
    this->cfg.sys.setHmSystem(sys);
}

void Settings::setup(Config *&c) {
    c = &this->cfg;

    if(!readSettings("/settings.json")) {
        // fallback
        if(readSettings("/settings.json.tmp")) {
            if(LFS::instance().lock(portMAX_DELAY)) {
                LittleFS.rename("/settings.json.tmp", "/settings.json");
                LFS::instance().unlock();
            }
        }
    }
}

bool Settings::readSettings(const char* path) {
    bool retval = false;
    if (LFS::instance().lock(portMAX_DELAY))
    {
        File fp = LittleFS.open(path, "r");
        if(fp) {
            String raw = fp.readString();
            //Serial.printf("%s\n", raw.c_str());
            fp.seek(0);
            uint32_t readCrc = ah::crc32(reinterpret_cast<const uint8_t*>(raw.c_str()), raw.length() - sizeof(uint32_t));
            raw.clear();

            DynamicJsonDocument root(ah::getMaxAllocHeap());
            DeserializationError err = deserializeJson(root, fp);
            if(!err && (root.size() > 0)) {
                root.shrinkToFit();
                fromJson(root.as<JsonObject>());
                retval = true;

                uint32_t storedCrc;
                fp.seek(fp.size() - sizeof(storedCrc));
                fp.read((uint8_t*)&storedCrc, sizeof(storedCrc));
                Log.debug(DebugPrint::Function::System, "read CRC: 0x%08X, stored CRC: 0x%08X", readCrc, storedCrc);
                this->crcValid = (readCrc == storedCrc);
            }

            fp.close();
        }
        LFS::instance().unlock();
    } else
        Log.error("LFS lock timeout.");

    return retval;
}

bool Settings::saveSettings() {
    bool retval = true;
    Log.debug(DebugPrint::Function::Unfiltered, "save settings");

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
    Log.debug(DebugPrint::Function::System, "memory usage: %d", json.memoryUsage());
    Log.debug(DebugPrint::Function::System, "capacity: %d", json.capacity());
    #endif

    if(retval) {
        String raw;
        serializeJson(obj, raw);
        uint32_t crc = ah::crc32(reinterpret_cast<const uint8_t*>(raw.c_str()), raw.length());
        //Serial.printf("%s\n", raw.c_str());
        raw.clear();

        if (LFS::instance().lock(portMAX_DELAY)) {
            File fp = LittleFS.open("/settings.json.tmp", "w");
            if(!fp) {
                Log.error("can't open settings file!");
                retval = false;
            }

            if(0 == serializeJson(obj, fp)) {
                Log.error("can't write settings file!");
                retval = false;
            } else
                fp.write((uint8_t*)&crc, sizeof(crc)); // append crc to file

            fp.close();
            fp.flush(); // write cached data to disk
            if(retval && !LittleFS.rename("/settings.json.tmp", "/settings.json")) {
                Log.error("can't finalize stettings");
                retval = false;
            }
            LFS::instance().unlock();
        } else
            Log.error("LFS lock timeout.");
    }

    if(retval)
        Log.info("settings saved");

    return retval;
}

void Settings::toJson(JsonObject obj) {
    for (const auto& elm : settings) {
        elm->toJson(obj.createNestedObject(elm->getKey()));
    }
}

bool Settings::fromJson(JsonObject obj) {
    for (const auto& elm : settings) {
        if(obj.containsKey(elm->getKey())) {
            elm->fromJson(obj[elm->getKey()]);
            elm->setup(); // call settings setup method
        }
    }

    this->settingsUpdatedNotifier(&this->cfg);

    this->sys->loopThroughRadios([this](Radio* radio) {
        radio->setDebugOptions(this->cfg.serial.debug, this->cfg.serial.privacyLog, this->cfg.serial.printWholeTrace);
    });

    return true;
}
