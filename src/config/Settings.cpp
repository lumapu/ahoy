//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <LittleFS.h>
#include <cstring>
#include "Settings.h"
#include "utils/lfs.h"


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
        #if defined(ENABLE_PLUGIN_POWERMETER) && defined(ENABLE_MQTT)
            , &this->cfg.powermeter
        #endif
        #if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
            , &this->cfg.consumer
        #endif
        #if defined(ENABLE_PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)
            , &this->cfg.zeroExport
        #endif
        #if defined(ENABLE_PLUGIN_BATTERY) && defined(ENABLE_MQTT)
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
                if(LFS::instance().lock(portMAX_DELAY)) {
                    LittleFS.rename("/settings.json.tmp", "/settings.json");
                    LFS::instance().unlock();
                }
            }
        }
    } else {
        this->bootDone = true;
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

            std::unique_ptr<DynamicJsonDocument> root = std::make_unique<DynamicJsonDocument>(ah::getMaxAllocHeap());
            DeserializationError err = deserializeJson(*root, fp);
            if(!err && (root->size() > 0)) {
                root->shrinkToFit();
                fromJson(root->as<JsonObject>());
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
    SettingChanges changes;
    for (const auto& elm : settings) {
        if(obj.containsKey(elm->getKey())) {
            String before = getJsonString(elm);
            elm->fromJson(obj[elm->getKey()]);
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
