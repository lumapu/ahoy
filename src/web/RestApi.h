//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __RESTAPI_HPP__
    #define __RESTAPI_HPP__

    #include <LittleFS.h>
    #include <cerrno>
    #include <cmath>
    #include <cstdlib>
    #include <AsyncJson.h>
    #include <ESPAsyncWebServer.h>
    #if defined(ETHERNET)
        #include <ETH.h>
    #endif

    #include "utils/DebugPrint.hpp"
    #include "appInterface.h"
    #include "hm/HmSystem.hpp"
    #include "hm/AhoyAlarmParser.hpp"
    #include "utils/helper.h"
    #include "utils/Scheduler.hpp"
    #if defined(ENABLE_UTIL_RTC)
        #include "utils/rtc.h"
    #endif
    #if defined(ENABLE_UTIL_I2C)
        #include "utils/i2c.h"
    #endif
    #if defined(ESP32)
        #include "utils/SpiPatcher.h"
    #endif
    #include "utils/HttpClient/HttpClientQueue.hpp"
    #include "lang.h"
    #include "version.h"
    #include "web/WebDependencies.hpp"
    #include "web/Theme.h"
    #include "web/RadioQuality.hpp"
    #include "dataManager/Subscriber/RestApiHelper.hpp"
    #include "hm/common/ParserHelper.hpp"

    #if defined(ENABLE_PLUGIN_ZEROEXPORT)
        #include "plugins/zeroExport/ZeroExport.h"
    #endif /*ENABLE_PLUGIN_ZEROEXPORT*/
    #if defined(ENABLE_PLUGIN_POWERMETER)
        #include "plugins/powermeter/Powermeter.hpp"
    #endif /*ENABLE_PLUGIN_POWERMETER*/
    #if defined(ENABLE_PLUGIN_CONSUMER)
        #include "plugins/consumer/Consumer.hpp"
    #endif /*ENABLE_PLUGIN_CONSUMER*/
    #if defined(ENABLE_PLUGIN_BATTERY)
        #include "plugins/battery/Battery.h"
    #endif /*ENABLE_PLUGIN_BATTERY*/
    #if defined(ENABLE_PLUGIN_FORECAST)
        #include "plugins/forecast/Forecast.hpp"
    #endif /*ENABLE_PLUGIN_FORECAST*/
    #if defined(ENABLE_PLUGIN_CASHFLOW)
        #include "plugins/cashflow/Cashflow.h"
    #endif /*ENABLE_PLUGIN_CASHFLOW*/

    #if defined(F) && defined(ESP32)
        #undef F
        #define F(sl) (sl)
    #endif

// #define ENABLE_OTA_READBACK

class RestApi {
    public:
        RestApi(IApp* app, HmSystem* sys, AsyncWebServer* server, std::shared_ptr<HttpClientQueue> httpQueue)
            : app {app}
            , sys {sys}
            , webServer {server}
            , settings {nullptr}
            , httpQueue {httpQueue}
            , mConfig {nullptr}
            , dataClass {}
            , dependencies {} //
        {
            mTimezoneOffset = 0;
            mHeapFree       = 0;
            mHeapFreeBlk    = 0;
            mHeapFrag       = 0;
        }

        void setup(Settings* settings, WebDependencies dependencies) {
            this->settings     = settings;
            mConfig            = &settings->cfg;
            this->dependencies = dependencies;
            this->webServer->on("/api", HTTP_POST, [this](AsyncWebServerRequest* request) {})
                .onBody([this](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
                    onApiPostBody(request, data, len, index, total);
                });
            this->webServer->on("/api", HTTP_GET, [this](AsyncWebServerRequest* request) { onApi(request); });
            this->webServer->on("/get_setup", HTTP_GET,
                                [this](AsyncWebServerRequest* request) { onDwnldSetup(request); });

    #if defined(ESP32)
            this->webServer->on("/coredump", HTTP_GET,
                                [this](AsyncWebServerRequest* request) { getCoreDump(request); });
    #endif
    #if defined(ENABLE_OTA_READBACK)
            this->webServer->on("/app0", HTTP_GET,
                                [this](AsyncWebServerRequest* request) { getOtaPartion(request, 0); });
            this->webServer->on("/app1", HTTP_GET,
                                [this](AsyncWebServerRequest* request) { getOtaPartion(request, 1); });
    #endif
        }

        uint32_t getTimezoneOffset(void) { return mTimezoneOffset; }

        void ctrlRequest(JsonObject obj) {
            if (obj[F("path")] == "info")
                apiInfo(obj, "*");
            else if (obj[F("path")] == "ctrl")
                apiCtrl(obj, "*");
            else if (obj[F("path")] == "setup")
                apiSetup(obj, "*");
        }

    private:
        void onApi(AsyncWebServerRequest* request) {
            Log.verbose(DebugPrint::Function::Web, "onApi: %d", (uint16_t)request->method()); // 1 == Get, 3 == POST

            mHeapFree = ESP.getFreeHeap();
            // mHeapFreeBlk = heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT);
            mHeapFreeBlk = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
            if (mHeapFree > 0)
                mHeapFrag = 100 - ((mHeapFreeBlk * 100) / mHeapFree);
            else
                mHeapFrag = 0;

            JsonDocument responseDoc;
            JsonObject root = responseDoc.to<JsonObject>();

            String path = request->url().substring(5);
            if (path == "system")
                getSysInfo(request, root);
            else if (path == "serial")
                getSerial(request, root);
            else if (path == "update")
                getUpdate(request, root);
            else if (path == "generic")
                getGeneric(request, root);
            else if (path == "inverter/list")
                getInverterList(request, root);
    #if defined(ENABLE_PLUGIN_POWERMETER)
            else if (path == "powermeter")
                getPowermeter(request, root);
    #endif
    #if defined(ENABLE_PLUGIN_CONSUMER)
            else if (path == "consumer")
                getConsumer(request, root);
    #endif
    #if defined(ENABLE_PLUGIN_BATTERY)
            else if (path == "battery")
                getBattery(request, root);
    #endif
    #if defined(ENABLE_PLUGIN_ZEROEXPORT)
            else if (path == "zeroexport")
                getZeroExport(request, root);
    #endif
    #if defined(ENABLE_PLUGIN_FORECAST)
            else if (path == "forecast")
                getForecast(request, root);
    #endif
    #if defined(ENABLE_PLUGIN_CASHFLOW)
            else if (path == "cashflow")
                getCashflow(request, root);
    #endif
    #if defined(ENABLE_UTIL_I2C)
            else if (path == "i2c/status") {
                root["display_3c"] = false;
                root["display_3d"] = false;
                if (I2C::instance().isInitialized() && I2C::instance().lock(pdMS_TO_TICKS(200))) {
                    Wire.beginTransmission(0x3C);
                    root["display_3c"] = (Wire.endTransmission() == 0);
                    Wire.beginTransmission(0x3D);
                    root["display_3d"] = (Wire.endTransmission() == 0);
                    I2C::instance().unlock();
                }
        #if defined(ENABLE_UTIL_RTC)
                uint32_t timestamp = 0;
                float temperature  = 0;
                bool lostPower = false, eepromFound = false;
                const bool available = RTC::instance().readDiagnostics(timestamp, temperature, lostPower, eepromFound);
                root["available"]    = available;
                if (available) {
                    root["timestamp"]   = timestamp;
                    root["temperature"] = temperature;
                    root["lost_power"]  = lostPower;
                    root["eeprom"]      = eepromFound;
                }
        #endif
            }
    #endif
            else if (path == "setup/getip")
                getIp(root);
            else {
                handlePathWithId(path, "inverter/id/", root,
                                 [this, &root](uint8_t id) { return getInverter(root, id); });
                handlePathWithId(path, "inverter/alarm/", root,
                                 [this, &root](uint8_t id) { return getIvAlarms(root, id); });
                handlePathWithId(path, "inverter/info/", root,
                                 [this, &root](uint8_t id) { return getIvInfo(root, id); });
                handlePathWithId(path, "inverter/pwrack/", root,
                                 [this, &root](uint8_t id) { return getIvPowerLimitAck(root, id); });
                handlePathWithId(path, "inverter/grid/", root,
                                 [this, &root](uint8_t id) { return getGridProfile(root, id); });
                handlePathWithId(path, "inverter/rst_stat/", root,
                                 [this, &root](uint8_t id) { return resetInverterStats(root, id); });
            }

            AsyncResponseStream* response = request->beginResponseStream("application/json");
            serializeJson(responseDoc, *response);
            response->addHeader("Access-Control-Allow-Origin", "*");
            response->addHeader("Access-Control-Allow-Headers", "content-type");
            request->send(response);
        }

        void onApiPostBody(AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
            Log.verbose(DebugPrint::Function::Web, "onApiPostBody");
            String path = request->url().substring(5);

            if (0 == index) {
                delete[] mTmpBuf;
                mTmpBuf  = new uint8_t[total + 1];
                mTmpSize = total;
            }
            if (mTmpSize >= (len + index))
                memcpy(&mTmpBuf[index], data, len);

            if ((len + index) != total)
                return; // not last frame - wait for remaining data before processing
            else
                mTmpBuf[total] = '\0';

            JsonDocument json;
            DeserializationError err = deserializeJson(json, reinterpret_cast<const char*>(mTmpBuf), total);
            delete[] mTmpBuf;
            mTmpBuf = nullptr;
            Log.verbose(DebugPrint::Function::Web, "total size: %d", total);
            Log.verbose(DebugPrint::Function::Web, "json serialized size: %u",
                        static_cast<unsigned>(measureJson(json)));

            JsonDocument* doc = nullptr;
            if (json.is<JsonObject>()) {
                if (!err) {
                    JsonObject obj = json.as<JsonObject>();
                    if (path == "info")
                        doc = apiInfo(obj, request->client()->remoteIP().toString().c_str());
                    else if (path == "ctrl")
                        doc = apiCtrl(obj, request->client()->remoteIP().toString().c_str());
                    else if (path == "setup")
                        doc = apiSetup(obj, request->client()->remoteIP().toString().c_str()
    #if defined(AHOY_MULTILINGUAL)
                                                ,
                                       request
    #endif
                        );
                    else {
                        doc                   = new JsonDocument();
                        JsonObject jsonOut    = doc->to<JsonObject>();
                        jsonOut[F("success")] = false;
                        jsonOut[F("error")]   = F(PATH_NOT_FOUND) + path;
                    }
                    // Ensure root JsonObject is initialized and retained (avoid compiler optimization side-effects)
                    //                    JsonObject jsonOut = doc->as<JsonObject>();
                } else {
                    doc                = new JsonDocument();
                    JsonObject jsonOut = doc->as<JsonObject>();
                    switch (err.code()) {
                        case DeserializationError::Ok:
                            break;
                        case DeserializationError::IncompleteInput:
                            jsonOut[F("error")] = F(INCOMPLETE_INPUT);
                            break;
                        case DeserializationError::InvalidInput:
                            jsonOut[F("error")] = F(INVALID_INPUT);
                            break;
                        case DeserializationError::NoMemory:
                            jsonOut[F("error")] = F(NOT_ENOUGH_MEM);
                            break;
                        default:
                            jsonOut[F("error")] = F(DESER_FAILED);
                            break;
                    }
                    jsonOut[F("success")] = false;
                }
            } else {
                doc                 = new JsonDocument();
                JsonObject jsonOut  = doc->to<JsonObject>();
                jsonOut[F("error")] = F(DESER_FAILED);
            }

            AsyncResponseStream* response = request->beginResponseStream("application/json");
            serializeJson(*doc, *response);
            delete doc;
            request->send(response);
        }

        void getNotFound(JsonObject obj, String url) {
            JsonObject ep               = obj["avail_endpoints"].to<JsonObject>();
            ep[F("inverter/list")]      = url + F("inverter/list");
            ep[F("inverter/alarm/0")]   = url + F("inverter/alarm/0");
            ep[F("inverter/version/0")] = url + F("inverter/version/0");
            ep[F("generic")]            = url + F("generic");
            ep[F("index")]              = url + F("index");
            ep[F("setup")]              = url + F("setup");
            ep[F("setup/networks")]     = url + F("setup/networks");
            ep[F("setup/getip")]        = url + F("setup/getip");
            ep[F("system")]             = url + F("system");
        }

        void onDwnldSetup(AsyncWebServerRequest* request) {
            AsyncWebServerResponse* response;

            bool includePasswords = false;
            if (request->hasParam("passwords", false)) {
                if (String("true") == request->getParam("passwords")->value())
                    includePasswords = true;
            }

            // save settings to have latest firmware changes in export
            this->app->saveSettings(false);

            File fp = LittleFS.open("/settings.json", "r");
            if (!fp) {
                Log.error(DebugPrint::Function::System, "failed to load settings");
                response = request->beginResponse(200, F("application/json; charset=utf-8"), "{}");
            } else {
                String tmp = fp.readString();
                int i      = 0;

                if (!includePasswords) { // remove all passwords
                    while (i != -1) {
                        i = tmp.indexOf("\"pwd\":", i);
                        if (-1 != i) {
                            i += 7;
                            tmp.remove(i, tmp.indexOf("\"", i) - i);
                        }
                    }
                    i = 0;
                }

                // convert all serial numbers to hexadecimal
                while (i != -1) {
                    i = tmp.indexOf("\"sn\":", i);
                    if (-1 != i) {
                        i += 5;
                        String sn = tmp.substring(i, tmp.indexOf("\"", i) - 1);
                        tmp.replace(sn, String(sn) + ",\"note\":\"" + String(atoll(sn.c_str()), HEX) + "\"");
                    }
                }
                response = request->beginResponse(200, F("application/json; charset=utf-8"), tmp);
            }

            String filename = ah::getDateTimeStrFile(Timer.getTimestamp() + ah::getTimeOffset(Timer.getTimestamp()));
            filename += "_v" + String(VERSION_STRING);

            response->addHeader("Content-Type", "application/octet-stream");
            response->addHeader("Content-Description", "File Transfer");
            response->addHeader("Content-Disposition", "attachment; filename=" + filename + "_ahoy_setup.json");
            request->send(response);
            fp.close();
        }

    #if defined(ESP32)
        void getCoreDump(AsyncWebServerRequest* request) {
            const esp_partition_t* partition =
                esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_COREDUMP, "coredump");
            if (partition != NULL) {
                size_t size = partition->size;

                AsyncWebServerResponse* response =
                    request->beginResponse("application/octet-stream", size,
                                           [size, partition](uint8_t* buffer, size_t maxLen, size_t index) -> size_t {
                                               if ((index + maxLen) > size)
                                                   maxLen = size - index;

                                               if (ESP_OK != esp_partition_read(partition, index, buffer, maxLen))
                                                   Log.error(DebugPrint::Function::System, "can't read partition");

                                               return maxLen;
                                           });

                String filename =
                    ah::getDateTimeStrFile(Timer.getTimestamp() + ah::getTimeOffset(Timer.getTimestamp()));
                filename += "_v" + String(VERSION_STRING);
                filename += "_" + String(ENV_NAME);

                response->addHeader("Content-Description", "File Transfer");
                response->addHeader("Content-Disposition", "attachment; filename=" + filename + "_coredump.bin");
                request->send(response);
            } else {
                AsyncWebServerResponse* response =
                    request->beginResponse(200, F("application/json; charset=utf-8"), "{}");
                request->send(response);
            }
        }
    #endif

    #if defined(ENABLE_OTA_READBACK)
        void getOtaPartion(AsyncWebServerRequest* request, uint8_t parNum) {
            esp_partition_subtype_t type =
                (parNum == 0) ? ESP_PARTITION_SUBTYPE_APP_OTA_0 : ESP_PARTITION_SUBTYPE_APP_OTA_1;
            String label                     = (parNum == 0) ? "app0" : "app1";
            const esp_partition_t* partition = esp_partition_find_first(ESP_PARTITION_TYPE_APP, type, label.c_str());
            if (partition != NULL) {
                size_t size = partition->size;

                AsyncWebServerResponse* response =
                    request->beginResponse("application/octet-stream", size,
                                           [size, partition](uint8_t* buffer, size_t maxLen, size_t index) -> size_t {
                                               if ((index + maxLen) > size)
                                                   maxLen = size - index;

                                               if (ESP_OK != esp_partition_read(partition, index, buffer, maxLen))
                                                   Log.error(DebugPrint::Function::System, "can't read partition");

                                               return maxLen;
                                           });

                response->addHeader("Content-Description", "File Transfer");
                response->addHeader("Content-Disposition", "attachment; filename=" + label + ".bin");
                request->send(response);
            } else {
                AsyncWebServerResponse* response =
                    request->beginResponse(200, F("application/json; charset=utf-8"), "{}");
                request->send(response);
            }
        }
    #endif

        void getGeneric(AsyncWebServerRequest* request, JsonObject obj, const char* ip = nullptr) {
    #if defined(ETHERNET)
            obj[F("wired")] = this->app->isWiredConnection();
    #else
            obj[F("wired")] = false;
    #endif

            const uint32_t utc = Timer.getTimestamp();
            obj["wifi_rssi"]   = (WiFi.status() != WL_CONNECTED) ? 0 : WiFi.RSSI();
            obj["ts_uptime"]   = Timer.getUptime();
            obj["ts_now"]      = utc;
            obj["ts_offs"]     = ah::getTimeOffset(utc);
            obj["version"]     = String(VERSION_STRING);
            obj["lang"]        = mConfig->sys.language;
            obj["build"]       = String(AUTO_GIT_HASH);
            obj["env"]         = String(ENV_NAME);
            obj["host"]        = mConfig->sys.deviceName;
            if (nullptr != request)
                obj["menu_prot"] = this->app->isProtected(request->client()->remoteIP().toString().c_str(), "", true);
            else if (nullptr != ip)
                obj["menu_prot"] = this->app->isProtected(ip, "", true);
            obj["menu_mask"]     = (uint16_t)(mConfig->sys.protectionMask);
            obj["menu_protEn"]   = mConfig->sys.adminPwd.length() > 0;
            obj["cst_lnk"]       = mConfig->web.customLink;
            obj["cst_lnk_txt"]   = mConfig->web.customLinkText;
            obj["dark"]          = themeIsDark(request, mConfig->sys.darkMode);
            obj["region"]        = mConfig->sys.region;
            obj["online_update"] = mConfig->sys.onlineUpdate;
            addRadioQuality(obj, this->sys);
            obj["radio_nrf_enabled"] = (bool)mConfig->nrf.enabled;
    #if defined(ESP32)
            obj["radio_cmt_enabled"] = (bool)mConfig->cmt.enabled;
    #else
            obj["radio_cmt_enabled"] = false;
    #endif

    #if defined(ENABLE_PLUGIN_POWERMETER)
            obj["pm"] = (bool)mConfig->powermeter.enabled;
    #endif
    #if defined(ENABLE_PLUGIN_BATTERY)
            obj["bat"] = (bool)mConfig->battery.enabled;
    #endif
    #if defined(ENABLE_PLUGIN_ZEROEXPORT)
            obj["ze"] = (bool)mConfig->zeroExport.enabled;
    #endif
    #if defined(ENABLE_PLUGIN_CONSUMER)
            obj["con"] = (bool)mConfig->consumer.enabled;
    #endif
    #if defined(ENABLE_PLUGIN_FORECAST)
            obj["fo"] = (bool)mConfig->forecast.enabled;
    #endif
    #if defined(ENABLE_PLUGIN_CASHFLOW)
            obj["cf"] = (bool)mConfig->cashflow.enabled;
    #endif
    #if defined(ENABLE_PLUGIN_HISTORY)
            obj["hist"] = true;
    #endif
        }

        void getLoadAverages(JsonObject obj) { this->app->getLoadAverages(obj); }

        void getSysInfo(AsyncWebServerRequest* request, JsonObject obj) {
            const auto [sunrise, sunset] = this->app->getSunriseSunSet();
            obj[F("device_name")]        = mConfig->sys.deviceName;
            obj[F("ts_sunrise")]         = sunrise;
            obj[F("ts_sunset")]          = sunset;
            obj[F("ts_offsSr")]          = mConfig->sun.offsetSecMorning;
            obj[F("ts_offsSs")]          = mConfig->sun.offsetSecEvening;

            bool disableNightCommunication = true;
            this->sys->loopThroughInverters([this, &disableNightCommunication](Inverter* iv) {
                if (!iv->disableNightCommunication)
                    disableNightCommunication = false;
            });

            obj[F("disNightComm")] = disableNightCommunication;

            getGeneric(request, obj[F("generic")].to<JsonObject>());
            getLoadAverages(obj[F("loadavg")].to<JsonObject>());
            getChipInfo(obj[F("chip")].to<JsonObject>());
    #if defined(ESP32)
            const uint8_t spi2Devices = SpiPatcher::registeredDevices(SPI2_HOST);
            if (spi2Devices)
                obj[F("spi2")] = spi2Devices;
        #if (SOC_SPI_PERIPH_NUM > 2)
            const uint8_t spi3Devices = SpiPatcher::registeredDevices(SPI3_HOST);
            if (spi3Devices)
                obj[F("spi3")] = spi3Devices;
        #endif
    #endif
            getRadioNrf(obj[F("radioNrf")].to<JsonObject>());
            getMqttInfo(obj[F("mqtt")].to<JsonObject>());
            getNetworkInfo(obj[F("network")].to<JsonObject>());
    #if defined(ENABLE_PLUGIN_SYSLOG)
            getSyslogInfo(obj[F("syslog")].to<JsonObject>());
    #endif
            getMemoryInfo(obj[F("memory")].to<JsonObject>());
    #if defined(ESP32)
            getRadioCmtInfo(obj[F("radioCmt")].to<JsonObject>());
    #endif

    #if defined(ENABLE_COMPONENT_TIMER)
            this->app->getComponentTimings(obj);
    #endif
            this->app->getTimerList(obj);
        }

        void getSerial(AsyncWebServerRequest* request, JsonObject obj) {
            getGeneric(request, obj["generic"].to<JsonObject>());
            Log.moduleList(obj);
            obj["mask"]  = Log.getFunctionFilterMask();
            obj["level"] = static_cast<uint8_t>(Log.getLogLevel());
        }

        void getUpdate(AsyncWebServerRequest* request, JsonObject obj) {
            getGeneric(request, obj["generic"].to<JsonObject>());

            JsonArray invArr = obj["inverter"].to<JsonArray>();
            this->sys->loopThroughInverters([this, invArr](Inverter* iv) {
                JsonObject ivObj = invArr.add<JsonObject>();
                ivObj["id"]      = iv->getIndex();
                ivObj["enabled"] = (bool)iv->enable;
                ivObj["name"]    = iv->name;
    #if defined(ENABLE_IV_FIRMWARE_UPDATE)
                const auto generation  = iv->getGeneration();
                const auto radio       = iv->getRadioType();
                const bool nrf         = generation == AhoyLib::Generation::HM;
                const bool cmt         = radio == Radio::Type::CMT;
                ivObj["serial"]        = String(iv->info.serial.u64, HEX);
                ivObj["generation"]    = generation == AhoyLib::Generation::HM    ? "HM"
                                         : generation == AhoyLib::Generation::HMS ? "HMS"
                                         : generation == AhoyLib::Generation::HMT ? "HMT"
                                         : generation == AhoyLib::Generation::MI  ? "MI"
                                         : generation == AhoyLib::Generation::MIT ? "MIT"
                                                                                  : "UNKNOWN";
                ivObj["radio"]         = radio == Radio::Type::NRF   ? "NRF24"
                                         : radio == Radio::Type::CMT ? "CMT2300A"
                                                                     : "UNKNOWN";
                ivObj["fw_selectable"] = nrf || cmt;
                ivObj["fw_support"]    = nrf ? "hm_nrf" : (cmt ? "hms_hmt_cmt" : "unsupported");
    #endif
            });
        }

        bool getIvPowerLimitAck(JsonObject obj, uint8_t id) {
            Inverter* iv = this->sys->findInverterById(id);
            if (NULL == iv)
                return false;

            obj["ack"] = iv->stats.activePowerLimit.second;
            return true;
        }

        void getInverterList(AsyncWebServerRequest* request, JsonObject obj) {
            getGeneric(request, obj[F("generic")].to<JsonObject>());

            obj[F("ts_ref")] = Timer.getTimestamp();
            JsonArray invArr = obj[F("inverter")].to<JsonArray>();

            bool prot = this->app->isProtected(request->client()->remoteIP().toString().c_str(), "", true);

            this->sys->loopThroughInverters([this, invArr, prot](Inverter* iv) {
                JsonObject obj2        = invArr.add<JsonObject>();
                obj2[F("id")]          = iv->getIndex();
                obj2[F("enabled")]     = (bool)iv->enable;
                obj2[F("name")]        = iv->name;
                obj2[F("serial")]      = (prot) ? "-" : String(iv->info.serial.u64, HEX);
                obj2[F("version")]     = String(iv->info.firmwareVersion);
                obj2[F("channels")]    = iv->info.numCh;
                obj2[F("freq")]        = iv->getCmtFrequencyIndex();
                obj2[F("disnightcom")] = (bool)iv->disableNightCommunication;
                obj2[F("encryption")]  = (bool)iv->encryptionEnabled;
                obj2[F("generation")]  = (uint8_t)iv->info.generation;
                obj2[F("max_pwr")]     = iv->info.powerCapacity;
                // FIXME: max power not avail!
                if (0xff == iv->getPowerLevel()) {
                    if ((AhoyLib::Generation::HMT == iv->info.generation) ||
                        (AhoyLib::Generation::HMS == iv->info.generation) ||
                        (AhoyLib::Generation::MIT == iv->info.generation))
                        obj2[F("pa")] = 10; // 0dBm
                    else
                        obj2[F("pa")] = 1; // low
                } else
                    obj2[F("pa")] = iv->getPowerLevel();

                for (uint8_t j = 0; j < iv->info.numCh; j++) {
                    obj2[F("ch_yield_cor")][j] = (double)iv->yieldTotalCorrection[j];
                    obj2[F("ch_name")][j]      = iv->channelName[j];
                    obj2[F("ch_max_pwr")][j]   = iv->channelMaxPower[j];
                }
            });

            JsonObject fields = obj["fields"].to<JsonObject>();
            for (auto& e : AhoyLib::inverterFields) {
                fields[String(static_cast<uint8_t>(e.id))] = e.name;
            }
            JsonObject categories = obj["categories"].to<JsonObject>();
            for (auto& e : AhoyLib::inverterCategories) {
                categories[String(static_cast<uint8_t>(e.id))] = e.name;
            }
        }

        bool getGridProfile(JsonObject obj, uint8_t id) {
            Inverter* iv = this->sys->findInverterById(id);
            if (NULL == iv)
                return false;

            obj[F("name")] = iv->name;
            obj[F("grid")] = iv->getGridProfile();
            return true;
        }

        bool resetInverterStats(JsonObject obj, uint8_t id) {
            Inverter* iv = this->sys->findInverterById(id);
            if (NULL == iv)
                return false;

            iv->resetRadioStatistics();
            return true;
        }

        bool getInverter(JsonObject obj, uint8_t id) {
            Inverter* iv = this->sys->findInverterById(id);
            if (NULL == iv)
                return false;

            obj["id"] = id;

            dataClass.getInverter(
                id, [this, obj](std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data) {
                    for (auto& [topic, point] : data) {
                        const char* cat = AhoyLib::ParserHelper::categoryToChar(
                            static_cast<AhoyLib::InverterCategory>(topic.subCategory));
                        const char* field =
                            AhoyLib::ParserHelper::fieldToChar(static_cast<AhoyLib::InverterField>(topic.field));

                        String idCat(cat);
                        JsonObject objFld;
                        if (obj[idCat].is<JsonObject>())
                            objFld = obj[idCat].as<JsonObject>();
                        else
                            objFld = obj[idCat].to<JsonObject>();

                        objFld[String(field)] = round(point.value * 1000) / 1000.0;
                    }
                });
            return true;
        }

        bool getIvAlarms(JsonObject obj, uint8_t id) {
            Inverter* iv = this->sys->findInverterById(id);
            if (NULL == iv) {
                return false;
            }

            obj[F("iv_id")]   = id;
            obj[F("iv_name")] = iv->name;
            // FIXME: the index is not the alarm count!
            obj[F("cnt")] = iv->alarmLastProcessedIndex;

            JsonArray alarm = obj[F("alarm")].to<JsonArray>();

            // find oldest alarm
            uint8_t offset       = 0;
            uint32_t oldestStart = 0xffffffff;
            for (uint8_t i = 0; i < Inverter::MaxAlarmNum; i++) {
                if ((iv->lastAlarm[i].start != 0) && (iv->lastAlarm[i].start < oldestStart)) {
                    offset      = i;
                    oldestStart = iv->lastAlarm[i].start;
                }
            }

            uint8_t arrIdx = 0;
            for (uint8_t i = 0; i < Inverter::MaxAlarmNum; i++) {
                uint8_t pos = (i + offset) % Inverter::MaxAlarmNum;
                if ((iv->lastAlarm[pos].start == 0) && (iv->lastAlarm[pos].end == 0))
                    continue;

                alarm[arrIdx][F("id")]     = iv->lastAlarm[pos].id;
                alarm[arrIdx][F("code")]   = iv->lastAlarm[pos].code;
                alarm[arrIdx][F("seqIdx")] = iv->lastAlarm[pos].seqIdx;
                alarm[arrIdx][F("str")]    = AhoyAlarmParser::getAlarmStr(iv->lastAlarm[pos].code, iv->getGeneration());
                alarm[arrIdx][F("start")]  = iv->lastAlarm[pos].start;
                alarm[arrIdx][F("end")]    = iv->lastAlarm[pos].end;
                arrIdx++;
            }

            return true;
        }

        bool getIvInfo(JsonObject obj, uint8_t id) {
            Inverter* iv = this->sys->findInverterById(id);
            if (NULL == iv)
                return false;

            obj[F("id")]        = id;
            obj[F("part_num")]  = iv->info.partNumber;
            obj[F("hw_ver")]    = iv->info.hardwareVersion;
            obj[F("prod_cw")]   = iv->info.prodKw;
            obj[F("prod_year")] = iv->info.prodYear;

            char buf[20];
            uint32_t val;

            val = iv->info.firmwareBuild[1];
            snprintf(buf, sizeof(buf), "-%02d-%02d", (val / 100), (val % 100));
            obj[F("fw_date")] = String(iv->info.firmwareBuild[0]) + String(buf);
            val               = iv->info.firmwareBuild[2];
            snprintf(buf, sizeof(buf), "%02d:%02d", (val / 100), (val % 100));
            obj[F("fw_time")] = String(buf);
            val               = iv->info.firmwareVersion;
            snprintf(buf, sizeof(buf), "%d.%02d.%02d", (val / 10000), ((val % 10000) / 100), (val % 100));
            obj[F("fw_ver")]   = String(buf);
            obj[F("boot_ver")] = iv->info.bootloaderVersion;

            val = iv->info.radioHardwareVersion;
            snprintf(buf, sizeof(buf), "%u.%u.%u.%u", static_cast<unsigned>((val >> 24) & 0xff),
                     static_cast<unsigned>((val >> 16) & 0xff), static_cast<unsigned>((val >> 8) & 0xff),
                     static_cast<unsigned>(val & 0xff));
            obj["rfhwver"] = String(buf);
            val            = iv->info.radioFirmwareVersion;
            snprintf(buf, sizeof(buf), "%u.%u.%u.%u", static_cast<unsigned>((val >> 24) & 0xff),
                     static_cast<unsigned>((val >> 16) & 0xff), static_cast<unsigned>((val >> 8) & 0xff),
                     static_cast<unsigned>(val & 0xff));
            obj["rffwver"] = String(buf);

            obj[F("rx_success")]     = iv->radioStatistics.rxSuccess;
            obj[F("rx_fail")]        = iv->radioStatistics.rxFail;
            obj[F("rx_fail_answer")] = iv->radioStatistics.rxFailNoAnswer;
            obj[F("frame_cnt")]      = iv->radioStatistics.frmCnt;
            obj[F("tx_cnt")]         = iv->radioStatistics.txCnt;
            obj[F("retransmits")]    = iv->radioStatistics.retransmits;
            obj[F("ivLoss")]         = iv->radioStatistics.ivLoss;
            obj[F("ivSent")]         = iv->radioStatistics.ivSent;
            obj[F("dtuLoss")]        = iv->radioStatistics.dtuLoss;
            obj[F("dtuSent")]        = iv->radioStatistics.dtuSent;
            obj[F("iv_rssi")]        = iv->info.rssi;

            return true;
        }

    #if defined(ENABLE_PLUGIN_POWERMETER)
        void getPowermeter(AsyncWebServerRequest* request, JsonObject obj) {
            getGeneric(request, obj[F("generic")].to<JsonObject>());

            obj[F("ts")] = Timer.getTimestamp();

            obj[F("enabled")] = this->mConfig->powermeter.enabled;

            JsonArray cfgArr = obj[F("cfgs")].to<JsonArray>();

            this->dependencies.powermeter->forEachCfg([cfgArr](PowermeterCfg& cfg) {
                JsonObject cfgObj    = cfgArr.add<JsonObject>();
                cfgObj[F("enabled")] = cfg.enabled;
                cfgObj[F("name")]    = cfg.name;
                return true;
            });
        }
    #endif

    #if defined(ENABLE_PLUGIN_CONSUMER)
        void getConsumer(AsyncWebServerRequest* request, JsonObject obj) {
            getGeneric(request, obj[F("generic")].to<JsonObject>());

            obj[F("ts")] = Timer.getTimestamp();

            obj[F("enabled")] = this->mConfig->consumer.enabled;

            JsonArray cfgArr = obj[F("cfgs")].to<JsonArray>();

            this->con->forEachCfg([cfgArr](ConsumerCfg& cfg) {
                JsonObject cfgObj    = cfgArr.add<JsonObject>();
                cfgObj[F("enabled")] = cfg.enabled;
                cfgObj[F("name")]    = cfg.name;
                return true;
            });
        }
    #endif

    #if defined(ENABLE_PLUGIN_ZEROEXPORT)
        void getZeroExport(AsyncWebServerRequest* request, JsonObject obj) {
            getGeneric(request, obj[F("generic")].to<JsonObject>());

            obj[F("ts")] = Timer.getTimestamp();

            obj[F("enabled")] = this->mConfig->zeroExport.enabled;

            JsonArray grpArr = obj[F("groups")].to<JsonArray>();

            this->dependencies.zeroExport->forEachCfg([grpArr](ZeroExport_Cfg& grp) {
                JsonObject grpObj    = grpArr.add<JsonObject>();
                grpObj[F("enabled")] = grp.enabled;
                grpObj[F("name")]    = grp.name;

                JsonArray ivArr = grpObj[F("inverters")].to<JsonArray>();
                grp.loopThroughInverters([ivArr](ZeroExport_Cfg_Inverter* iv) {
                    JsonObject ivObj    = ivArr.add<JsonObject>();
                    ivObj[F("enabled")] = iv->enabled;

                    return true;
                });

                return true;
            });
        }
    #endif

    #if defined(ENABLE_PLUGIN_BATTERY)
        void getBattery(AsyncWebServerRequest* request, JsonObject obj) {
            getGeneric(request, obj[F("generic")].to<JsonObject>());

            obj[F("ts")] = Timer.getTimestamp();

            obj[F("enabled")] = this->mConfig->battery.enabled;

            JsonArray cfgArr = obj[F("cfgs")].to<JsonArray>();

            this->dependencies.battery->forEachCfg([cfgArr](BatteryCfg& cfg) {
                JsonObject cfgObj    = cfgArr.add<JsonObject>();
                cfgObj[F("enabled")] = cfg.enabled;
                cfgObj[F("name")]    = cfg.name;
                return true;
            });
        }
    #endif

    #if defined(ENABLE_PLUGIN_FORECAST)
        void getForecast(AsyncWebServerRequest* request, JsonObject obj) {
            getGeneric(request, obj[F("generic")].to<JsonObject>());

            obj[F("ts")] = Timer.getTimestamp();

            obj[F("enabled")] = this->mConfig->forecast.enabled;

            JsonArray cfgArr = obj[F("cfgs")].to<JsonArray>();

            this->dependencies.forecast->forEachCfg([cfgArr](Forecast_Cfg& cfg) {
                JsonObject cfgObj    = cfgArr.add<JsonObject>();
                cfgObj[F("enabled")] = cfg.enabled;
                cfgObj[F("name")]    = cfg.name;
                return true;
            });
        }
    #endif

    #if defined(ENABLE_PLUGIN_CASHFLOW)
        void getCashflow(AsyncWebServerRequest* request, JsonObject obj) {
            getGeneric(request, obj[F("generic")].to<JsonObject>());

            obj[F("ts")] = Timer.getTimestamp();

            obj[F("enabled")] = this->mConfig->cashflow.enabled;

            JsonArray cfgArr = obj[F("cfgs")].to<JsonArray>();

            this->cf->forEachCfg([cfgArr](CashflowCfg& cfg) {
                JsonObject cfgObj    = cfgArr.add<JsonObject>();
                cfgObj[F("enabled")] = cfg.enabled;
                cfgObj[F("name")]    = cfg.name;
                return true;
            });
        }
    #endif

    #if defined(ESP32)
        void getRadioCmtInfo(JsonObject obj) {
            obj[F("en")] = (bool)mConfig->cmt.enabled;
            auto cmt     = this->sys->getRadio(Radio::Type::CMT);
            if (nullptr != cmt) {
                obj[F("isconnected")] = cmt->isChipConnected();
                obj[F("sn")]          = String(cmt->getDTUSn(), HEX);
                obj[F("irqOk")]       = (uint8_t)cmt->getIrqStatus();
            } else
                obj[F("isconnected")] = false;
        }
    #endif

    #if defined(ENABLE_PLUGIN_SYSLOG)
        void getSyslogInfo(JsonObject obj) {
            char ip[16];
            snprintf(ip, sizeof(ip), "%u.%u.%u.%u", mConfig->syslog.ip[0], mConfig->syslog.ip[1], mConfig->syslog.ip[2],
                     mConfig->syslog.ip[3]);

            obj[F("en")]       = mConfig->syslog.enabled;
            obj[F("ip")]       = ip;
            obj[F("port")]     = mConfig->syslog.port;
            obj[F("hostname")] = mConfig->syslog.hostname.empty() ? mConfig->sys.deviceName : mConfig->syslog.hostname;
            this->app->getSyslogInfos(obj[F("runtime")].to<JsonObject>());
        }
    #endif

        void getNetworkInfo(JsonObject obj) {
    #if defined(ETHERNET)
            bool isWired = this->app->isWiredConnection();
            if (!isWired) {
                obj[F("wifi_channel")] = WiFi.channel();

                char bssidStr[18];
                if (WiFi.isConnected()) {
                    uint8_t* bssid = WiFi.BSSID();
                    snprintf(bssidStr, 18, "%02X:%02X:%02X:%02X:%02X:%02X", bssid[0], bssid[1], bssid[2], bssid[3],
                             bssid[4], bssid[5]);
                } else
                    snprintf(bssidStr, 18, "n/a");

                obj[F("bssid")] = String(bssidStr);
            }

            obj[F("wired")] = isWired;
    #else
            obj[F("wired")]        = false;
            obj[F("wifi_channel")] = WiFi.channel();
    #endif

            obj["ap_pwd"] = mConfig->wifi.apPwd;
            obj["ssid"]   = mConfig->wifi.stationSsid;
            obj["hidd"]   = mConfig->wifi.isHidden;
            obj["mac"]    = this->app->getMac();
            obj["ip"]     = this->app->getIp();

    #if defined(ETHERNET)
            if (isWired) {
                obj["netmask"] = ETH.subnetMask().toString();
                obj["gateway"] = ETH.gatewayIP().toString();
                obj["dns"]     = ETH.dnsIP().toString();
            } else
    #endif
            {
                obj["netmask"] = WiFi.subnetMask().toString();
                obj["gateway"] = WiFi.gatewayIP().toString();
                obj["dns"]     = WiFi.dnsIP().toString();
            }

            obj["con_cnt"] = this->app->getWifiConnectCount();

    #if defined(ENABLE_PLUGIN_WIREGUARD)
            this->app->getWireGuardInfos(obj["wg"].to<JsonObject>());
    #endif
        }

        void getChipInfo(JsonObject obj) {
            obj[F("cpu_freq")] = ESP.getCpuFreqMHz();
            obj[F("sdk")]      = ESP.getSdkVersion();

    #if defined(ESP32)
            obj[F("temp_sensor_c")] = ah::readTemperature();
            obj[F("revision")]      = ESP.getChipRevision();
            obj[F("model")]         = ESP.getChipModel();
            obj[F("cores")]         = ESP.getChipCores();

            switch (esp_reset_reason()) {
                default:
                    [[fallthrough]];
                case ESP_RST_UNKNOWN:
                    obj[F("reboot_reason")] = F("Unknown");
                    break;
                case ESP_RST_POWERON:
                    obj[F("reboot_reason")] = F("Power on");
                    break;
                case ESP_RST_EXT:
                    obj[F("reboot_reason")] = F("External");
                    break;
                case ESP_RST_SW:
                    obj[F("reboot_reason")] = F("Software");
                    break;
                case ESP_RST_PANIC:
                    obj[F("reboot_reason")] = F("Panic");
                    break;
                case ESP_RST_INT_WDT:
                    obj[F("reboot_reason")] = F("Interrupt Watchdog");
                    break;
                case ESP_RST_TASK_WDT:
                    obj[F("reboot_reason")] = F("Task Watchdog");
                    break;
                case ESP_RST_WDT:
                    obj[F("reboot_reason")] = F("Watchdog");
                    break;
                case ESP_RST_DEEPSLEEP:
                    obj[F("reboot_reason")] = F("Deepsleep");
                    break;
                case ESP_RST_BROWNOUT:
                    obj[F("reboot_reason")] = F("Brownout");
                    break;
                case ESP_RST_SDIO:
                    obj[F("reboot_reason")] = F("SDIO");
                    break;
            }
    #else
            obj[F("core_version")]  = ESP.getCoreVersion();
            obj[F("reboot_reason")] = ESP.getResetReason();
    #endif
        }

        void getMemoryInfo(JsonObject obj) {
    #if defined(ENABLE_UTIL_PSRAM)
            obj[F("psram_total")]        = PSRAM::instance().getTotalPSRAM();
            obj[F("psram_used")]         = PSRAM::instance().getUsedPSRAM();
            obj[F("psram_frag")]         = PSRAM::instance().getFragPSRAM();
            obj[F("psram_max_free_blk")] = PSRAM::instance().getLargestFreeBlockPSRAM();
    #endif /*ENABLE_UTIL_PSRAM*/

            obj[F("heap_frag")]         = mHeapFrag;
            obj[F("heap_max_free_blk")] = mHeapFreeBlk;
            obj[F("heap_free")]         = mHeapFree;

            obj[F("par_size_app0")] = ESP.getFreeSketchSpace();
            obj[F("par_used_app0")] = ESP.getSketchSize();

    #if defined(ESP32)
            obj[F("heap_total")] = ESP.getHeapSize();

            const esp_partition_t* partition =
                esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_COREDUMP, "coredump");
            if (partition != NULL)
                obj[F("flash_size")] = partition->address + partition->size;

            obj[F("par_size_spiffs")] = LittleFS.totalBytes();
            obj[F("par_used_spiffs")] = LittleFS.usedBytes();
    #else
            obj[F("flash_size")] = ESP.getFlashChipRealSize();

            FSInfo info;
            LittleFS.info(info);
            obj[F("par_used_spiffs")] = info.usedBytes;
            obj[F("par_size_spiffs")] = info.totalBytes;
            obj[F("heap_total")]      = 24 * 1014; // FIXME: don't know correct value
    #endif
        }

        void getRadioNrf(JsonObject obj) {
            obj[F("en")] = (bool)mConfig->nrf.enabled;
            auto nrf     = this->sys->getRadio(Radio::Type::NRF);
            if (nullptr != nrf) {
                obj[F("isconnected")] = nrf->isChipConnected();
                obj[F("dataRate")]    = nrf->getDataRate();
                obj[F("sn")]          = String(nrf->getDTUSn(), HEX);
                obj[F("irqOk")]       = (uint8_t)nrf->getIrqStatus();
            } else {
                obj[F("isconnected")] = false;
            }
        }

        void getMqttInfo(JsonObject obj) {
    #if defined(ENABLE_MQTT)
            this->app->getMqttInfos([obj](const bool connected, const uint8_t reason, const uint32_t rxCnt,
                                          const uint32_t txCnt, const uint32_t failCnt, const uint32_t publishDelay[]) {
                obj["connected"] = connected;
                obj["info"]      = reason;
                obj["tx_cnt"]    = txCnt;
                obj["rx_cnt"]    = rxCnt;
                obj["fail_cnt"]  = failCnt;
                JsonArray arr    = obj["delay"].to<JsonArray>();
                for (uint8_t i = 0; i < 3; i++)
                    arr.add(publishDelay[i]);
            });
            this->app->getSubscriptionList(obj);
    #endif
            obj["en"] = mConfig->mqtt.enabled;
        }

        void getIp(JsonObject obj) { obj[F("ip")] = this->app->getIp(); }

        void getDashboard(JsonObject obj, const char* clientIP) {
            getGeneric(nullptr, obj[F("generic")].to<JsonObject>(), clientIP);
            const auto [sunrise, sunset] = this->app->getSunriseSunSet();
            obj["ts_sunrise"]            = sunrise;
            obj["ts_sunset"]             = sunset;
            obj["ts_offsSr"]             = mConfig->sun.offsetSecMorning;
            obj["ts_offsSs"]             = mConfig->sun.offsetSecEvening;

            JsonArray note  = obj[F("notification")].to<JsonArray>();
            JsonArray ivArr = obj[F("inverter")].to<JsonArray>();
            this->sys->loopThroughInverters([this, ivArr, note](Inverter* iv) {
                JsonObject ivObj     = ivArr.add<JsonObject>();
                ivObj["id"]          = iv->getIndex();
                ivObj["enabled"]     = (bool)iv->enable;
                ivObj["name"]        = iv->name;
                ivObj["serial"]      = String(iv->info.serial.u64, HEX);
                ivObj["disnightcom"] = (bool)iv->disableNightCommunication;
                ivObj["encryption"]  = (bool)iv->encryptionEnabled;

                // find newest alarm
                uint8_t offset       = 0;
                uint32_t newestAlarm = 0;
                for (uint8_t i = 0; i < Inverter::MaxAlarmNum; i++) {
                    if ((iv->lastAlarm[i].start != 0) && (iv->lastAlarm[i].start > newestAlarm)) {
                        offset      = i;
                        newestAlarm = iv->lastAlarm[i].start;
                    }
                }

                for (uint8_t i = 0; i < Inverter::MaxAlarmNum; i++) {
                    uint8_t pos = (i + offset) % Inverter::MaxAlarmNum;
                    if ((iv->lastAlarm[pos].start == 0) && (iv->lastAlarm[pos].end == 0))
                        continue;
                    if (iv->lastAlarm[pos].code == 1) // inverter start
                        continue;

                    char info[50];
                    snprintf(info, 50, "%s (%d)",
                             AhoyAlarmParser::getAlarmStr(iv->lastAlarm[pos].code, iv->getGeneration()).c_str(),
                             iv->lastAlarm[pos].code);
                    JsonObject noteObj = note.add<JsonObject>();
                    noteObj["type"]    = String("alarm");
                    noteObj["iv_name"] = iv->name;
                    noteObj["info"]    = String(info);
                    noteObj["cnt"]     = iv->alarmLastProcessedIndex;
                    break;
                }
            });
        }

        bool addGridWriteRequest(Inverter* iv, const std::string profile) {
            const std::string profileUrl = "http://bin.ahoydtu.de/gridprofile/" + profile;
            iv->setGridProfileWriteResult(Inverter::GridProfileWriteResult::Pending);

            const bool queued = this->httpQueue->add(
                profileUrl.c_str(), "", HttpClientQueue::AcceptType::All,
                [this, iv, profile](uint32_t queueId, int returnCode, const std::string& payload) {
                    if (returnCode != 200) {
                        iv->setGridProfileWriteResult(Inverter::GridProfileWriteResult::Error);
                        return;
                    }

                    const size_t len = payload.size();
                    if (len < 1 || len > Inverter::MaxGridArrayLength) {
                        iv->setGridProfileWriteResult(Inverter::GridProfileWriteResult::Error);
                        return;
                    }

                    iv->addGridProfile(reinterpret_cast<const uint8_t*>(payload.data()), static_cast<uint8_t>(len));
                    const bool writeQueued = iv->setGridProfileWriteRequest();
                    if (!writeQueued)
                        iv->setGridProfileWriteResult(Inverter::GridProfileWriteResult::Error);
                });

            if (!queued) {
                iv->setGridProfileWriteResult(Inverter::GridProfileWriteResult::Error);
                return false;
            }

            return true;
        }

        JsonDocument* apiInfo(JsonObject jsonIn, const char* clientIP) {
            JsonDocument* doc  = new JsonDocument();
            JsonObject jsonOut = doc->to<JsonObject>();

            bool retval = true;

            if (!jsonIn[F("auth")].isNull()) {
                if (mConfig->sys.adminPwd.compare(jsonIn[F("auth")].as<std::string>()) == 0) {
                    jsonOut[F("token")] = this->app->unlock(clientIP, false);
                    jsonIn[F("token")]  = jsonOut[F("token")];
                } else {
                    jsonOut[F("error")] = F("ERR_AUTH");
                    retval              = false;
                }
            }

            if (!jsonIn[F("cmd")].isNull()) {
                bool prot = false;
                if (isProtected(jsonIn, jsonOut, clientIP))
                    prot = true;

                retval = !prot;

                const String cmd = jsonIn["cmd"];
                if (cmd == "get_networks")
                    jsonOut[F("scan_ready")] = this->app->getAvailNetworks(jsonOut);
                else if (cmd == "get_wifi_state") {
                    jsonOut[F("connected")] =
                        this->app->isNetworkConnected([jsonOut](String ip) { jsonOut[F("ip")] = ip; });
                } else if (cmd == "get_dashboard") {
                    if (prot) {
                        if ((mConfig->sys.protectionMask & SettingSystem::ProtectionMaskIndex) ==
                            SettingSystem::ProtectionMaskIndex)
                            retval = false;
                    }
                    getDashboard(jsonOut, clientIP);
                } else if (cmd == "grid_status") {
                    Inverter* iv = this->sys->findInverterById(jsonIn["iv"]);
                    if (nullptr != iv) {
                        switch (iv->getGridProfileWriteResult()) {
                            case Inverter::GridProfileWriteResult::Pending:
                                jsonOut["status"] = "pending";
                                break;
                            case Inverter::GridProfileWriteResult::Ok:
                                jsonOut["status"] = "ok";
                                break;
                            default:
                                [[fallthrough]];
                            case Inverter::GridProfileWriteResult::Error:
                                jsonOut["status"] = "error";
                                break;
                        }
                    }
                }
            }

            jsonOut["success"] = retval;

            return doc;
        }

        JsonDocument* apiCtrl(JsonObject jsonIn, const char* clientIP) {
            JsonDocument* doc  = new JsonDocument();
            JsonObject jsonOut = doc->to<JsonObject>();

            bool retval = true;

            if (!jsonIn[F("auth")].isNull()) {
                if (mConfig->sys.adminPwd.compare(jsonIn[F("auth")].as<std::string>()) == 0) {
                    jsonOut[F("token")] = this->app->unlock(clientIP, false);
                    jsonIn[F("token")]  = jsonOut[F("token")];
                } else {
                    jsonOut[F("error")] = F("ERR_AUTH");
                    retval              = false;
                }
            }

            if (retval && !jsonIn[F("cmd")].isNull() && !isProtected(jsonIn, jsonOut, clientIP)) {
                const String cmd = jsonIn["cmd"];
                if (cmd == "scan_networks")
                    this->app->scanNetworks();
                else if (cmd == "disable_ap")
                    this->app->disableAP(jsonIn[F("delay")]);
                else if (cmd == "restart_ahoy")
                    this->app->setRebootFlag();
                else if (cmd == "reset_rtc")
                    this->app->resetRtcMemory();
                else if (cmd == "cmt_search") {
                    Inverter* iv = this->sys->findInverterById(jsonIn["id"]);
                    if (iv && !iv->cmtSearch.active) {
                        iv->cmtSearch.start(iv->getRadio()->getChannelRange());
                    } else {
                        retval              = false;
                        jsonOut[F("error")] = F("ERROR_SEARCH");
                    }
                }
    #if defined(ENABLE_PLUGIN_BATTERY)
                else if (cmd == "bat_state_toggle") {
                    jsonOut[F("id")] = jsonIn[F("id")];
                    BatteryCfg* cfg  = this->dependencies.battery->findCfgById((uint8_t)jsonIn[F("id")]);
                    if (nullptr != cfg) {
                        cfg->state        = toTristate(jsonIn[F("val")]);
                        jsonOut[F("val")] = toBool(cfg->state);
                    }
                }
    #endif /*ENABLE_PLUGIN_BATTERY*/
                else {
                    Inverter* iv = nullptr;
                    if (!jsonIn[F("id")].isNull()) {
                        iv               = this->sys->findInverterById(jsonIn[F("id")]);
                        jsonOut[F("id")] = jsonIn[F("id")];
                    }

                    if (nullptr == iv) {
                        jsonOut[F("error")] = F("ERR_INDEX");
                        retval              = false;
                    } else {
                        HmSubControlCmd devCtrl = HmSubControlCmd::Init;
                        if (cmd == "power") {
                            devCtrl = (jsonIn[F("val")] == 1) ? HmSubControlCmd::TurnOn : HmSubControlCmd::TurnOff;
                        } else if (cmd == "restart") {
                            devCtrl = HmSubControlCmd::Restart;
                        } else if (cmd.startsWith("limit_")) {
                            PowerLimitControlType type;
                            bool relative = false;
                            bool validCmd = true;

                            if (cmd == "limit_persistent_relative") {
                                type     = RelativPersistent;
                                relative = true;
                            } else if (cmd == "limit_nonpersistent_relative") {
                                type     = RelativNonPersistent;
                                relative = true;
                            } else if (cmd == "limit_persistent_absolute") {
                                type = AbsolutPersistent;
                            } else if (cmd == "limit_nonpersistent_absolute") {
                                type = AbsolutNonPersistent;
                            } else {
                                validCmd = false;
                            }

                            if (!validCmd) {
                                jsonOut[F("error")] = F("ERR_UNKNOWN_CMD");
                                retval              = false;
                            } else {
                                const JsonVariantConst value = jsonIn["val"];
                                const float limit            = value.as<float>();
                                const float maxLimit         = relative ? 100.0f : 6553.5f;

                                if (!value.is<float>() || !std::isfinite(limit) || limit < 1.0f || limit > maxLimit) {
                                    jsonOut[F("error")] = F("ERR_LIMIT_INVALID");
                                    retval              = false;
                                } else {
                                    iv->powerLimitSetPoint = {static_cast<uint16_t>(std::round(limit * 10.0f)), type};
                                    devCtrl                = HmSubControlCmd::ActivePowerContr;
                                }
                            }
                        } else if (cmd == "dev") {
                            Log.info(DebugPrint::Function::System, "dev cmd");
                            iv->setDevCommand(jsonIn[F("val")].as<int>());
                        } else {
                            jsonOut[F("error")] = F("ERR_UNKNOWN_CMD");
                            retval              = false;
                        }

                        if (HmSubControlCmd::Init != devCtrl) {
                            if (!app->setControlRequest(iv, static_cast<uint8_t>(devCtrl))) {
                                jsonOut[F("error")] = F("ERR_LIMIT_NOT_ACCEPT");
                                retval              = false;
                            }
                        }
                    }
                }
            } else
                retval = false;

            jsonOut["success"] = retval;

            return doc;
        }

        JsonDocument* apiSetup(JsonObject jsonIn, const char* clientIP
    #if defined(AHOY_MULTILINGUAL)
                               ,
                               AsyncWebServerRequest* request = nullptr
    #endif
        ) {
            const String cmd  = jsonIn["cmd"];
            JsonDocument* doc = nullptr;

            if (cmd == F("get_config"))
                doc = new JsonDocument();
            else
                doc = new JsonDocument();

            JsonObject jsonOut = doc->to<JsonObject>();
            bool retval        = true;

            if (isProtected(jsonIn, jsonOut, clientIP))
                retval = false;
            else {
                if (cmd == F("get_config")) {
                    jsonIn.clear();
                    this->app->getConfiguration(jsonOut);
                    Log.moduleList(jsonOut, "serial_modules");
                } else if (cmd == F("set_config"))
                    retval = this->app->setConfiguration(jsonIn);
                else if (cmd == F("clear_config"))
                    this->app->eraseSettings();
                else if (cmd == F("set_time"))
                    this->app->setTimestamp(jsonIn[F("val")]);
                else if (cmd == F("sync_ntp"))
                    this->app->setTimestamp(0); // 0: update ntp flag
                else if (cmd == F("serial_utc_offset"))
                    mTimezoneOffset = jsonIn[F("val")];
    #if defined(ENABLE_MQTT)
                else if (cmd == F("discovery_cfg"))
                    this->app->setMqttDiscoveryFlag(); // for homeassistant
    #endif
                else if (cmd == F("save_wifi")) {
                    this->app->setWifiCredentials(jsonIn);
                } else if (cmd == "set_dtu_pwd") {
    #if defined(AHOY_MULTILINGUAL)
                    mConfig->sys.language = jsonIn["lang"].as<std::string>();
    #endif
                    retval = this->app->setDtuPassword(jsonIn["pwd"]);
                } else if (cmd == "set_privacy") {
                    mConfig->sys.onlineUpdate        = jsonIn["online"];
                    mConfig->sys.anonymousStatistics = jsonIn["stats"];
                } else if (cmd == "set_grid") {
                    std::string profile = jsonIn["profile"];
                    Inverter* iv        = this->sys->findInverterById(jsonIn["iv"]);
                    if (nullptr != iv)
                        retval = addGridWriteRequest(iv, profile);
                } else {
                    jsonOut[F("error")] = F("ERR_UNKNOWN_CMD");
                    retval              = false;
                }
            }

            jsonOut["success"] = retval;

            return doc;
        }

        bool isProtected(JsonObject jsonIn, JsonObject jsonOut, const char* clientIP) {
            if (mConfig->sys.adminPwd.length() > 0) { // check if admin password is set
                if (strncmp("*", clientIP, 1) != 0) { // no call from MqTT
                    const char* token = nullptr;
                    if (!jsonIn[F("token")].isNull())
                        token = jsonIn["token"];

                    if (!this->app->isProtected(clientIP, token, false))
                        return false;

                    jsonOut[F("error")] = F("ERR_PROTECTED");
                    return true;
                }
            }

            return false;
        }

        void handlePathWithId(const String& path, const String& prefix, JsonObject jsonOut,
                              std::function<bool(uint8_t)> handler) {
            bool retval = false;
            if (path.startsWith(prefix)) {
                uint8_t id = static_cast<uint8_t>(path.substring(prefix.length()).toInt());
                retval     = handler(id);
            }

            jsonOut["success"] = retval;
        }

    private:
        IApp* app;
        HmSystem* sys;
        AsyncWebServer* webServer;
        Settings* settings;
        std::shared_ptr<HttpClientQueue> httpQueue;
        Settings::Config* mConfig;
        DataManagement::RestApiHelper dataClass;

        uint32_t mTimezoneOffset = 0;
        uint32_t mHeapFree = 0, mHeapFreeBlk = 0;
        uint8_t mHeapFrag = 0;
        uint8_t* mTmpBuf  = nullptr;
        uint32_t mTmpSize = 0;

        WebDependencies dependencies;
};

#endif /*__RESTAPI_HPP__*/
