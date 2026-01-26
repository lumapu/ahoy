//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <LittleFS.h>
#include <cstring>
#include "Settings.h"
#include "utils/LittleFs.hpp"


Settings::Settings(HmSystem *sys, SettingsUpdatedNotifier notifier)
    : settings {
        &this->cfg.sys,
        #if defined(ENABLE_UTIL_I2C)
            &this->cfg.i2c,
        #endif
        #if defined(ENABLE_UTIL_STORE)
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
        #if defined(ENABLE_PLUGIN_POWERMETER)
            , &this->cfg.powermeter
        #endif
        #if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
            , &this->cfg.consumer
        #endif
        #if defined(ENABLE_PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)
            , &this->cfg.zeroExport
        #endif
        #if defined(ENABLE_PLUGIN_BATTERY)
            , &this->cfg.battery
        #endif
        #if defined(ENABLE_PLUGIN_FORECAST)
            , &this->cfg.forecast
        #endif
        #if defined(ENABLE_PLUGIN_CASHFLOW)
            , &this->cfg.cashflow
        #endif
    }
    , settingsUpdatedNotifier {notifier}
    , crcValid {false}
    , bootDone {false}
{
    this->cfg.sys.setHmSystem(sys);
}

void Settings::setup(Config *&c, bool enterFailsafe) {
    c = &this->cfg;

    if(!enterFailsafe) {
        if(!readSettings("/settings.json")) {
            // fallback
            if(readSettings("/settings.json.tmp")) {
                if(LittleFs::instance().lock(portMAX_DELAY)) {
                    LittleFS.rename("/settings.json.tmp", "/settings.json");
                }
            }
        }
    } else {
        this->bootDone = true;
    }
}

bool Settings::readSettings(const char* path, bool skipCrcCheck) {
    bool retval = false;
    auto lock = LittleFs::instance().lock(portMAX_DELAY);
    if (!lock) {
        Log.error("LFS lock timeout.");
        return false;
    }

    File fp = LittleFS.open(path, "r");
    if(!fp)
        return false;

    String raw = fp.readString();
    fp.close();
    //Serial.printf("%s\n", raw.c_str());
    uint32_t readCrc = 0;
    if(!skipCrcCheck) {
        if(raw.length() > sizeof(uint32_t))
            readCrc = ah::crc32(reinterpret_cast<const uint8_t*>(raw.c_str()), raw.length() - sizeof(uint32_t));
    }

    size_t capacity = raw.length() * 2 + 1024;

    DynamicJsonDocument root(capacity);
    DeserializationError err = deserializeJson(root, raw);
    if (err)
        Log.error("deserializeJson failed: %s", err.c_str());
    else if (root.isNull() || root.as<JsonObject>().size() == 0)
        Log.error("empty json");
    else {
        root.shrinkToFit();
        if(!skipCrcCheck) {
            uint32_t storedCrc = 0;
            memcpy(&storedCrc, raw.c_str() + (raw.length() - sizeof(uint32_t)), sizeof(uint32_t));
            Log.info("read CRC: 0x%08X, stored CRC: 0x%08X", readCrc, storedCrc);
            this->crcValid = (readCrc == storedCrc);
            retval = this->crcValid;

            if(!retval)
                Log.warn("settings CRC invalid!");
        } else
            retval = true;

        fromJson(root.as<JsonObject>(), true);
    }

    this->bootDone = true;

    return retval;
}

bool Settings::saveSettings() {
    bool retval = true;
    Log.debug(DebugPrint::Function::Unfiltered, "save settings");

    std::unique_ptr<DynamicJsonDocument> root = std::make_unique<DynamicJsonDocument>(ah::getMaxAllocHeap());
    JsonObject obj = root->to<JsonObject>();

    for (const auto& elm : settings) {
        elm->toJson(obj[elm->getKey()].to<JsonObject>(), true);
        if(root->overflowed()) {
            Log.error("buffer too small!");
            retval = false;
            break;
        }
    }

    Log.debug(DebugPrint::Function::System, "memory usage: %d", root->memoryUsage());
    Log.debug(DebugPrint::Function::System, "capacity: %d", root->capacity());

    if(retval) {
        String raw;
        serializeJson(obj, raw);
        uint32_t crc = ah::crc32(reinterpret_cast<const uint8_t*>(raw.c_str()), raw.length());
        //Serial.printf("%s\n", raw.c_str());
        raw.clear();
        auto lock = LittleFs::instance().lock(portMAX_DELAY);
        if (lock) {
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

bool Settings::fromJson(JsonObject obj, bool fromFile) {
    SettingChanges changes;
    for (const auto& elm : settings) {
        if(obj.containsKey(elm->getKey())) {
            String before = getJsonString(elm);
            elm->fromJson(obj[elm->getKey()], fromFile);
            if(this->bootDone) {
                String updated = getJsonString(elm);
                if(!updated.equals(before)) {
                    changes.set(elm->getChangeFlag());
                    Log.debug(DebugPrint::Function::System, "changed: %s setting", elm->getKey());
                }
            } else if((strcmp(elm->getKey(), "nrf") == 0) || (strcmp(elm->getKey(), "cmt") == 0)) {
                // immediately notify about nrf / cmt changes during read settings (boot)
                SettingChanges change;
                change.set(elm->getChangeFlag());
                this->settingsUpdatedNotifier(change);
            }
        }
    }

    this->settingsUpdatedNotifier(changes);

    return true;
}

String Settings::getJsonString(SettingBase* setting) {
#warning("getMaxAllocHeap used here, ensure sufficient memory is available!")
    std::unique_ptr<DynamicJsonDocument> json = std::make_unique<DynamicJsonDocument>(2048);
    JsonObject obj = json->to<JsonObject>();
    setting->toJson(obj, true);
    String jsonString;
    serializeJson(*json, jsonString);
    return jsonString;
}
