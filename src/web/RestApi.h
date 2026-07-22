//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __WEB_API_H__
#define __WEB_API_H__

#include <LittleFS.h>
#include "../utils/DebugPrint.hpp"
#include "../appInterface.h"
#include "../hm/HmSystem.hpp"
#include "../hm/AhoyAlarmParser.hpp"
#include "../utils/helper.h"
#include "../utils/Scheduler.hpp"
#include "lang.h"
#include "AsyncJson.h"
#include "ESPAsyncWebServer.h"
#include "../version.h"
#include "../dataManager/Subscriber/RestApiHelper.hpp"
#include "../hm/common/ParserHelper.hpp"


#if defined(ENABLE_PLUGIN_ZEROEXPORT)
#include "../plugins/zeroExport/ZeroExport.h"
#endif
#if defined(ENABLE_PLUGIN_POWERMETER)
#include "../plugins/powermeter/Powermeter.hpp"
#endif
#if defined(ENABLE_PLUGIN_CONSUMER)
#include "../plugins/consumer/Consumer.hpp"
#endif
#if defined(ENABLE_PLUGIN_BATTERY)
#include "../plugins/battery/Battery.h"
#endif
#if defined(ENABLE_PLUGIN_FORECAST)
#include "../plugins/forecast/Forecast.hpp"
#endif
#if defined(ENABLE_PLUGIN_CASHFLOW)
#include "../plugins/cashflow/Cashflow.h"
#endif

#if defined(F) && defined(ESP32)
#undef F
#define F(sl) (sl)
#endif

//#define ENABLE_OTA_READBACK

class RestApi {
    public:
        RestApi(IApp *app, HmSystem *sys, AsyncWebServer *server)
            : app {app}
            , sys {sys}
            , webServer {server}
            , settings {nullptr}
            , mConfig {nullptr}
            , dataClass {}

            #if defined(ENABLE_PLUGIN_ZEROEXPORT)
            , ze {nullptr}
            #endif
            #if defined(ENABLE_PLUGIN_POWERMETER)
            , pm {nullptr}
            #endif
            #if defined(ENABLE_PLUGIN_CONSUMER)
            , con {nullptr}
            #endif
            #if defined(ENABLE_PLUGIN_BATTERY)
            , bat {nullptr}
            #endif
            #if defined(ENABLE_PLUGIN_FORECAST)
            , fo {nullptr}
            #endif
            #if defined(ENABLE_PLUGIN_CASHFLOW)
            , cf {nullptr}
            #endif
        {
            mTimezoneOffset = 0;
            mHeapFree       = 0;
            mHeapFreeBlk    = 0;
            mHeapFrag       = 0;
        }

        void setup(Settings *settings
            #if defined(ENABLE_PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)
            , ZeroExport* ze
            #endif
            #if defined(ENABLE_PLUGIN_POWERMETER)
            , Powermeter* pm
            #endif
            #if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
            , Consumer* con
            #endif
            #if defined(ENABLE_PLUGIN_BATTERY)
            , Battery* bat
            #endif
            #if defined(ENABLE_PLUGIN_FORECAST)
            , Forecast* fo
            #endif
            #if defined(ENABLE_PLUGIN_CASHFLOW)
            , Cashflow* cf
            #endif
        ) {
            this->settings = settings;
            mConfig   = &settings->cfg;
            #if defined(ENABLE_PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)
            this->ze = ze;
            #endif
            #if defined(ENABLE_PLUGIN_POWERMETER)
            this->pm = pm;
            #endif
            #if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
            this->con = con;
            #endif
            #if defined(ENABLE_PLUGIN_BATTERY)
            this->bat = bat;
            #endif
            #if defined(ENABLE_PLUGIN_FORECAST)
            this->fo = fo;
            #endif
            #if defined(ENABLE_PLUGIN_CASHFLOW)
            this->cf = cf;
            #endif
            this->webServer->on("/api", HTTP_POST, [this](AsyncWebServerRequest *request) { })
                .onBody([this](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
                    onApiPostBody(request, data, len, index, total);
                }
            );
            this->webServer->on("/api", HTTP_GET, [this](AsyncWebServerRequest *request) { onApi(request); });
            this->webServer->on("/get_setup", HTTP_GET, [this](AsyncWebServerRequest *request) { onDwnldSetup(request);});

            #if defined(ESP32)
            this->webServer->on("/coredump", HTTP_GET, [this](AsyncWebServerRequest *request) { getCoreDump(request); });
            #endif
            #if defined(ENABLE_OTA_READBACK)
            this->webServer->on("/app0", HTTP_GET, [this](AsyncWebServerRequest *request) { getOtaPartion(request, 0); });
            this->webServer->on("/app1", HTTP_GET, [this](AsyncWebServerRequest *request) { getOtaPartion(request, 1); });
            #endif
        }

        uint32_t getTimezoneOffset(void) {
            return mTimezoneOffset;
        }

        void ctrlRequest(JsonObject obj) {
            if(obj[F("path")] == "info")
                apiInfo(obj, "*");
            else if(obj[F("path")] == "ctrl")
                apiCtrl(obj, "*");
            else if(obj[F("path")] == "setup")
                apiSetup(obj, "*");
        }

    private:
        void onApi(AsyncWebServerRequest *request) {
            Log.verbose(DebugPrint::Function::Web, "onApi: %d", (uint16_t)request->method()); // 1 == Get, 3 == POST

            mHeapFree = ESP.getFreeHeap();
            //mHeapFreeBlk = heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT);
            mHeapFreeBlk = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
            if(mHeapFree > 0)
                mHeapFrag = 100 - ((mHeapFreeBlk * 100) / mHeapFree);
            else
                mHeapFrag = 0;

            #if defined(CONFIG_IDF_TARGET_ESP32S3)
            AsyncJsonResponse* response = new AsyncJsonResponse(false, 20000);
            #else
            AsyncJsonResponse* response = new AsyncJsonResponse(false, 12000);
            #endif
            JsonObject root = response->getRoot();

            String path = request->url().substring(5);
            if(path == "system") getSysInfo(request, root);
            else if(path == "serial") getSerial(request, root);
            else if(path == "generic") getGeneric(request, root);
            else if(path == "inverter/list") getInverterList(request, root);
            #if defined(ENABLE_PLUGIN_POWERMETER)
            else if(path == "powermeter") getPowermeter(request, root);
            #endif
            #if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
            else if(path == "consumer") getConsumer(request, root);
            #endif
            #if defined(ENABLE_PLUGIN_BATTERY)
            else if(path == "battery") getBattery(request, root);
            #endif
            #if defined(ENABLE_PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)
            else if(path == "zeroexport") getZeroExport(request, root);
            #endif
            #if defined(ENABLE_PLUGIN_FORECAST)
            else if(path == "forecast") getForecast(request, root);
            #endif
            #if defined(ENABLE_PLUGIN_CASHFLOW)
            else if(path == "cashflow") getCashflow(request, root);
            #endif
            else if(path == "setup/getip") getIp(root);
            else {
                handlePathWithId(path, "inverter/id/",     [this, &root](uint8_t id) { getInverter(root, id); });
                handlePathWithId(path, "inverter/alarm/",  [this, &root](uint8_t id) { getIvAlarms(root, id); });
                handlePathWithId(path, "inverter/info/",   [this, &root](uint8_t id) { getIvInfo(root, id); });
                handlePathWithId(path, "inverter/pwrack/", [this, &root](uint8_t id) { getIvPowerLimitAck(root, id); });
                handlePathWithId(path, "inverter/grid/",   [this, &root](uint8_t id) { getGridProfile(root, id); });
            }

            //DPRINTLN(DBG_INFO, "API mem usage: " + String(root.memoryUsage()));
            response->addHeader("Access-Control-Allow-Origin", "*");
            response->addHeader("Access-Control-Allow-Headers", "content-type");
            response->setLength();
            request->send(response);
        }

        void onApiPostBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
            Log.verbose(DebugPrint::Function::Web, "onApiPostBody");
            String path = request->url().substring(5);

            if(0 == index) {
                delete[] mTmpBuf;
                mTmpBuf = new uint8_t[total+1];
                mTmpSize = total;
            }
            if(mTmpSize >= (len + index))
                memcpy(&mTmpBuf[index], data, len);

            if((len + index) != total)
                return; // not last frame - wait for remaining data before processing
            else
                mTmpBuf[total] = '\0';

            DynamicJsonDocument json(ah::getMaxAllocHeap());
            DeserializationError err = deserializeJson(json, reinterpret_cast<const char*>(mTmpBuf), total);
            delete[] mTmpBuf;
            mTmpBuf = nullptr;
            json.shrinkToFit();
            Log.verbose(DebugPrint::Function::Web, "total size: %d", total);
            Log.verbose(DebugPrint::Function::Web, "json size: %d", json.memoryUsage());

#warning("getMaxAllocHeap used here, ensure sufficient memory is available!")
            DynamicJsonDocument* doc;
            if(json.is<JsonObject>()) {
                if(!err) {
                    JsonObject obj = json.as<JsonObject>();
                    if(path == "info")
                        doc = apiInfo(obj, request->client()->remoteIP().toString().c_str());
                    else if(path == "ctrl")
                        doc = apiCtrl(obj, request->client()->remoteIP().toString().c_str());
                    else if(path == "setup")
                        doc = apiSetup(obj, request->client()->remoteIP().toString().c_str());
                    else {
#warning("getMaxAllocHeap used here, ensure sufficient memory is available!")
                        doc = new DynamicJsonDocument(1000);
                        JsonObject jsonOut = doc->to<JsonObject>();
                        jsonOut[F("success")] = false;
                        jsonOut[F("error")]   = F(PATH_NOT_FOUND) + path;
                    }
                    // Ensure root JsonObject is initialized and retained (avoid compiler optimization side-effects)
//                    JsonObject jsonOut = doc->as<JsonObject>();
                } else {
#warning("getMaxAllocHeap used here, ensure sufficient memory is available!")
                    doc = new DynamicJsonDocument(1000);
                    JsonObject jsonOut = doc->as<JsonObject>();
                    switch (err.code()) {
                        case DeserializationError::Ok: break;
                        case DeserializationError::IncompleteInput: jsonOut[F("error")] = F(INCOMPLETE_INPUT); break;
                        case DeserializationError::InvalidInput:    jsonOut[F("error")] = F(INVALID_INPUT);    break;
                        case DeserializationError::NoMemory:        jsonOut[F("error")] = F(NOT_ENOUGH_MEM);   break;
                        default:                                    jsonOut[F("error")] = F(DESER_FAILED);     break;
                    }
                    jsonOut[F("success")] = false;
                }
            } else {
#warning("getMaxAllocHeap used here, ensure sufficient memory is available!")
                doc = new DynamicJsonDocument(1000);
                JsonObject jsonOut = doc->to<JsonObject>();
                jsonOut[F("error")] = F(DESER_FAILED);
            }

            doc->shrinkToFit();

            String jsonStr;
            serializeJson(*doc, jsonStr);
            delete doc;
            request->send(200, "application/json", jsonStr);
        }

        void getNotFound(JsonObject obj, String url) {
            JsonObject ep = obj.createNestedObject("avail_endpoints");
            ep[F("inverter/list")]    = url + F("inverter/list");
            ep[F("inverter/alarm/0")] = url + F("inverter/alarm/0");
            ep[F("inverter/version/0")] = url + F("inverter/version/0");
            ep[F("generic")]          = url + F("generic");
            ep[F("index")]            = url + F("index");
            ep[F("setup")]            = url + F("setup");
            ep[F("setup/networks")]   = url + F("setup/networks");
            ep[F("setup/getip")]      = url + F("setup/getip");
            ep[F("system")]           = url + F("system");
        }

        void onDwnldSetup(AsyncWebServerRequest *request) {
            AsyncWebServerResponse *response;

            bool includePasswords = false;
            if(request->hasParam("passwords", false)) {
                if(String("true") == request->getParam("passwords")->value())
                includePasswords = true;
            }

            // save settings to have latest firmware changes in export
            this->app->saveSettings(false);

            File fp = LittleFS.open("/settings.json", "r");
            if(!fp) {
                Log.error(DebugPrint::Function::System, "failed to load settings");
                response = request->beginResponse(200, F("application/json; charset=utf-8"), "{}");
            }
            else {
                String tmp = fp.readString();
                int i = 0;

                if(!includePasswords) { // remove all passwords
                    while (i != -1) {
                        i = tmp.indexOf("\"pwd\":", i);
                        if(-1 != i) {
                            i+=7;
                            tmp.remove(i, tmp.indexOf("\"", i)-i);
                        }
                    }
                    i = 0;
                }

                // convert all serial numbers to hexadecimal
                while (i != -1) {
                    i = tmp.indexOf("\"sn\":", i);
                    if(-1 != i) {
                        i+=5;
                        String sn = tmp.substring(i, tmp.indexOf("\"", i)-1);
                        tmp.replace(sn, String(sn) + ",\"note\":\"" + String(atoll(sn.c_str()),  HEX) + "\"");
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
        void getCoreDump(AsyncWebServerRequest *request) {
            const esp_partition_t *partition = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_COREDUMP, "coredump");
            if (partition != NULL) {
                size_t size = partition->size;

                AsyncWebServerResponse *response = request->beginResponse("application/octet-stream", size, [size, partition](uint8_t *buffer, size_t maxLen, size_t index) -> size_t {
                    if((index + maxLen) > size)
                        maxLen = size - index;

                    if (ESP_OK != esp_partition_read(partition, index, buffer, maxLen))
                        Log.error(DebugPrint::Function::System, "can't read partition");

                    return maxLen;
                });

                String filename = ah::getDateTimeStrFile(Timer.getTimestamp() + ah::getTimeOffset(Timer.getTimestamp()));
                filename += "_v" + String(VERSION_STRING);
                filename += "_" + String(ENV_NAME);

                response->addHeader("Content-Description", "File Transfer");
                response->addHeader("Content-Disposition", "attachment; filename=" + filename + "_coredump.bin");
                request->send(response);
            } else {
                AsyncWebServerResponse *response = request->beginResponse(200, F("application/json; charset=utf-8"), "{}");
                request->send(response);
            }
        }
        #endif

        #if defined(ENABLE_OTA_READBACK)
        void getOtaPartion(AsyncWebServerRequest *request, uint8_t parNum) {
            esp_partition_subtype_t type = (parNum == 0) ? ESP_PARTITION_SUBTYPE_APP_OTA_0 : ESP_PARTITION_SUBTYPE_APP_OTA_1;
            String label = (parNum == 0) ? "app0" : "app1";
            const esp_partition_t *partition = esp_partition_find_first(ESP_PARTITION_TYPE_APP, type, label.c_str());
            if (partition != NULL) {
                size_t size = partition->size;

                AsyncWebServerResponse *response = request->beginResponse("application/octet-stream", size, [size, partition](uint8_t *buffer, size_t maxLen, size_t index) -> size_t {
                    if((index + maxLen) > size)
                        maxLen = size - index;

                    if (ESP_OK != esp_partition_read(partition, index, buffer, maxLen))
                        Log.error(DebugPrint::Function::System, "can't read partition");

                    return maxLen;
                });

                response->addHeader("Content-Description", "File Transfer");
                response->addHeader("Content-Disposition", "attachment; filename=" + label + ".bin");
                request->send(response);
            } else {
                AsyncWebServerResponse *response = request->beginResponse(200, F("application/json; charset=utf-8"), "{}");
                request->send(response);
            }
        }
        #endif

        void getGeneric(AsyncWebServerRequest *request, JsonObject obj, const char* ip = nullptr) {
            this->app->resetLockTimeout();
            #if defined(ETHERNET)
                obj[F("wired")] = this->app->isWiredConnection();
            #else
                obj[F("wired")]        = false;
            #endif

            obj[F("wifi_rssi")]   = (WiFi.status() != WL_CONNECTED) ? 0 : WiFi.RSSI();
            obj[F("ts_uptime")]   = Timer.getUptime();
            obj[F("ts_now")]      = Timer.getTimestamp();
            obj[F("version")]     = String(VERSION_STRING);
            obj[F("build")]       = String(AUTO_GIT_HASH);
            obj[F("env")]         = String(ENV_NAME);
            obj[F("host")]        = mConfig->sys.deviceName;
            if(nullptr != request)
                obj["menu_prot"]   = this->app->isProtected(request->client()->remoteIP().toString().c_str(), "", true);
            else if(nullptr != ip)
                obj["menu_prot"] = this->app->isProtected(ip, "", true);
            obj["menu_mask"]   = (uint16_t)(mConfig->sys.protectionMask );
            obj["menu_protEn"] = mConfig->sys.adminPwd.length() > 0;
            obj["cst_lnk"]     = mConfig->web.customLink;
            obj["cst_lnk_txt"] = mConfig->web.customLinkText;
            obj["region"]      = mConfig->sys.region;
            obj["timezone"]    = mConfig->sys.timezone;
            obj["online_update"]  = mConfig->sys.onlineUpdate;

            #if defined(ENABLE_PLUGIN_POWERMETER)
            obj["pm"] = (bool)mConfig->powermeter.enabled;
            #endif
            #if defined(ENABLE_PLUGIN_BATTERY)
            obj["bat"] = (bool)mConfig->battery.enabled;
            #endif
            #if defined(ENABLE_PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)
            obj["ze"]  = (bool)mConfig->zeroExport.enabled;
            #endif
            #if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
            obj["con"]  = (bool)mConfig->consumer.enabled;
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

        void getLoadAverages(JsonObject obj) {
            this->app->getLoadAverages(obj);
        }

        void getSysInfo(AsyncWebServerRequest *request, JsonObject obj) {
            obj[F("device_name")]  = mConfig->sys.deviceName;
            obj[F("ts_sunrise")] = this->app->getSunrise();
            obj[F("ts_sunset")]  = this->app->getSunset();
            obj[F("ts_offsSr")]  = mConfig->sun.offsetSecMorning;
            obj[F("ts_offsSs")]  = mConfig->sun.offsetSecEvening;

            bool disableNightCommunication = true;
            this->sys->loopThroughInverters([this, &disableNightCommunication](Inverter* iv) {
                if(!iv->disableNightCommunication)
                    disableNightCommunication = false;
            });

            obj[F("disNightComm")] = disableNightCommunication;

            getGeneric(request, obj.createNestedObject(F("generic")));
            getLoadAverages(obj.createNestedObject(F("loadavg")));
            getChipInfo(obj.createNestedObject(F("chip")));
            getRadioNrf(obj.createNestedObject(F("radioNrf")));
            getMqttInfo(obj.createNestedObject(F("mqtt")));
            getNetworkInfo(obj.createNestedObject(F("network")));
            #if defined(ENABLE_PLUGIN_SYSLOG)
            getSyslogInfo(obj.createNestedObject(F("syslog")));
            #endif
            getMemoryInfo(obj.createNestedObject(F("memory")));
            #if defined(ESP32)
            getRadioCmtInfo(obj.createNestedObject(F("radioCmt")));
            #endif

            #if defined (ENABLE_COMPONENT_TIMER)
            this->app->getComponentTimings(obj);
            #endif
            this->app->getTimerList(obj);
        }

        void getSerial(AsyncWebServerRequest *request, JsonObject obj) {
            getGeneric(request, obj.createNestedObject(F("generic")));
            Log.moduleList(obj);
            obj["mask"] = Log.getFunctionFilterMask();
        }

        void getIvPowerLimitAck(JsonObject obj, uint8_t id) {
            Inverter *iv = this->sys->findInverterById(id);
            if(NULL == iv) {
                obj[F("error")] = F(INV_NOT_FOUND);
                return;
            }
            obj["ack"] = iv->stats.activePowerLimit.second;
        }

        void getInverterList(AsyncWebServerRequest *request, JsonObject obj) {
            getGeneric(request, obj.createNestedObject(F("generic")));

            obj[F("ts_ref")] = Timer.getTimestamp();
            JsonArray invArr = obj.createNestedArray(F("inverter"));

            bool prot = this->app->isProtected(request->client()->remoteIP().toString().c_str(), "", true);

            this->sys->loopThroughInverters([this, invArr, prot](Inverter* iv) {
                JsonObject obj2 = invArr.createNestedObject();
                obj2[F("id")]       = iv->getIndex();
                obj2[F("enabled")]  = (bool)iv->enable;
                obj2[F("name")]     = iv->name;
                obj2[F("serial")]   = (prot) ? "-" : String(iv->info.serial.u64, HEX);
                obj2[F("version")]  = String(iv->info.firmwareVersion);
                obj2[F("channels")] = iv->info.numCh;
                obj2[F("freq")]     = iv->getCmtFrequencyIndex();
                obj2[F("disnightcom")] = (bool)iv->disableNightCommunication;
                obj2[F("generation")]  = (uint8_t)iv->info.generation;
                obj2[F("max_pwr")]     = iv->info.powerCapacity;
                #warning max power not avail!
                if(0xff == iv->getPowerLevel()) {
                    if((AhoyLib::Generation::HMT == iv->info.generation) || (AhoyLib::Generation::HMS == iv->info.generation) || (AhoyLib::Generation::MIT == iv->info.generation))
                        obj2[F("pa")] = 10; // 0dBm
                    else
                        obj2[F("pa")] = 1; // low
                } else
                    obj2[F("pa")] = iv->getPowerLevel();

                for(uint8_t j = 0; j < iv->info.numCh; j ++) {
                    obj2[F("ch_yield_cor")][j] = (double)iv->yieldTotalCorrection[j];
                    obj2[F("ch_name")][j]      = iv->channelName[j];
                    obj2[F("ch_max_pwr")][j]   = iv->channelMaxPower[j];
                }
            });



            JsonObject fields = obj.createNestedObject("fields");
            for (auto& e : AhoyLib::inverterFields) {
                fields[String(static_cast<uint8_t>(e.id))] = e.name;
            }
            JsonObject categories = obj.createNestedObject("categories");
            for (auto& e : AhoyLib::inverterCategories) {
                categories[String(static_cast<uint8_t>(e.id))] = e.name;
            }
        }

        void getGridProfile(JsonObject obj, uint8_t id) {
            Inverter *iv = this->sys->findInverterById(id);
            if(NULL == iv)
                return;

            obj[F("name")] = iv->name;
            obj[F("grid")] = iv->getGridProfile();
        }


        void getInverter(JsonObject obj, uint8_t id) {
            Inverter *iv = this->sys->findInverterById(id);
            if(NULL == iv) {
                obj["error"] = F(INV_NOT_FOUND);
                return;
            }

            obj["id"] = id;

            dataClass.getInverter(id, [this, obj](std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data) {
                for(auto& [topic, point] : data) {
                    const char* cat = AhoyLib::ParserHelper::categoryToChar(static_cast<AhoyLib::InverterCategory>(topic.subCategory));
                    const char* field = AhoyLib::ParserHelper::fieldToChar(static_cast<AhoyLib::InverterField>(topic.field));

                    String idCat(cat);
                    JsonObject objFld;
                    if (!obj.containsKey(idCat))
                        objFld = obj.createNestedObject(idCat);
                    else
                        objFld = obj[idCat].as<JsonObject>();

                    objFld[String(field)] = round(point.value * 1000) / 1000.0;
                }
            });
        }

        void getIvAlarms(JsonObject obj, uint8_t id) {
            Inverter *iv = this->sys->findInverterById(id);
            if(NULL == iv) {
                obj[F("error")] = F(INV_NOT_FOUND);
                return;
            }

            obj[F("iv_id")]   = id;
            obj[F("iv_name")] = iv->name;
            #warning the index is not the alarm count!
            obj[F("cnt")]     = iv->alarmLastProcessedIndex;

            JsonArray alarm = obj.createNestedArray(F("alarm"));

            // find oldest alarm
            uint8_t offset = 0;
            uint32_t oldestStart = 0xffffffff;
            for(uint8_t i = 0; i < Inverter::MaxAlarmNum; i++) {
                if((iv->lastAlarm[i].start != 0) && (iv->lastAlarm[i].start < oldestStart)) {
                    offset = i;
                    oldestStart = iv->lastAlarm[i].start;
                }
            }

            uint8_t arrIdx = 0;
            for(uint8_t i = 0; i < Inverter::MaxAlarmNum; i++) {
                uint8_t pos = (i + offset) % Inverter::MaxAlarmNum;
                if((iv->lastAlarm[pos].start == 0) && (iv->lastAlarm[pos].end == 0))
                    continue;

                alarm[arrIdx][F("id")]    = iv->lastAlarm[pos].id;
                alarm[arrIdx][F("code")]  = iv->lastAlarm[pos].code;
                alarm[arrIdx][F("str")]   = AhoyAlarmParser::getAlarmStr(iv->lastAlarm[pos].code, iv->getGeneration());
                alarm[arrIdx][F("start")] = iv->lastAlarm[pos].start;
                alarm[arrIdx][F("end")]   = iv->lastAlarm[pos].end;
                arrIdx++;
            }
        }

        void getIvInfo(JsonObject obj, uint8_t id) {
            Inverter *iv = this->sys->findInverterById(id);
            if(NULL == iv) {
                obj[F("error")] = F(INV_NOT_FOUND);
                return;
            }

            obj[F("id")]         = id;
            obj[F("part_num")]   = iv->info.partNumber;
            obj[F("hw_ver")]     = iv->info.hardwareVersion;
            obj[F("prod_cw")]    = iv->info.prodKw;
            obj[F("prod_year")]  = iv->info.prodYear;


            char buf[20];
            uint32_t val;

            val = iv->info.firmwareBuild[1];
            snprintf(buf, sizeof(buf), "-%02d-%02d", (val / 100), (val % 100));
            obj[F("fw_date")]    = String(iv->info.firmwareBuild[0]) + String(buf);
            val = iv->info.firmwareBuild[2];
            snprintf(buf, sizeof(buf), "%02d:%02d", (val / 100), (val % 100));
            obj[F("fw_time")]    = String(buf);
            val = iv->info.firmwareVersion;
            snprintf(buf, sizeof(buf), "%d.%02d.%02d", (val / 10000), ((val % 10000) / 100), (val % 100));
            obj[F("fw_ver")]     = String(buf);
            obj[F("boot_ver")]   = iv->info.bootloaderVersion;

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
        }

        #if defined(ENABLE_PLUGIN_POWERMETER)
        void getPowermeter(AsyncWebServerRequest *request, JsonObject obj) {
            getGeneric(request, obj.createNestedObject(F("generic")));

            obj[F("ts")] = Timer.getTimestamp();

            obj[F("enabled")] = this->mConfig->powermeter.enabled;

            JsonArray cfgArr = obj.createNestedArray(F("cfgs"));

            this->pm->forEachCfg([cfgArr](PowermeterCfg& cfg) {
                JsonObject cfgObj = cfgArr.createNestedObject();
                cfgObj[F("enabled")] = cfg.enabled;
                cfgObj[F("name")] = cfg.name;
                return true;
            });
        }
        #endif

        #if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
        void getConsumer(AsyncWebServerRequest *request, JsonObject obj) {
            getGeneric(request, obj.createNestedObject(F("generic")));

            obj[F("ts")] = Timer.getTimestamp();

            obj[F("enabled")] = this->mConfig->consumer.enabled;

            JsonArray cfgArr = obj.createNestedArray(F("cfgs"));

            this->con->forEachCfg([cfgArr](ConsumerCfg& cfg) {
                JsonObject cfgObj = cfgArr.createNestedObject();
                cfgObj[F("enabled")] = cfg.enabled;
                cfgObj[F("name")] = cfg.name;
                return true;
            });
        }
        #endif

        #if defined(ENABLE_PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)
        void getZeroExport(AsyncWebServerRequest *request, JsonObject obj) {
            getGeneric(request, obj.createNestedObject(F("generic")));

            obj[F("ts")] = Timer.getTimestamp();

            obj[F("enabled")] = this->mConfig->zeroExport.enabled;

            JsonArray grpArr = obj.createNestedArray(F("groups"));

            this->ze->forEachCfg([grpArr](ZeroExport_Cfg& grp) {
                JsonObject grpObj = grpArr.createNestedObject();
                grpObj[F("enabled")] = grp.enabled;
                grpObj[F("name")] = grp.name;

                JsonArray ivArr = grpObj.createNestedArray(F("inverters"));
                grp.loopThroughInverters([ivArr](ZeroExport_Cfg_Inverter *iv) {
                    JsonObject ivObj = ivArr.createNestedObject();
                    ivObj[F("enabled")] = iv->enabled;

                    return true;
                });

                return true;
            });
        }
        #endif

        #if defined(ENABLE_PLUGIN_BATTERY)
        void getBattery(AsyncWebServerRequest *request, JsonObject obj) {
            getGeneric(request, obj.createNestedObject(F("generic")));

            obj[F("ts")] = Timer.getTimestamp();

            obj[F("enabled")] = this->mConfig->battery.enabled;

            JsonArray cfgArr = obj.createNestedArray(F("cfgs"));

            this->bat->forEachCfg([cfgArr](BatteryCfg& cfg) {
                JsonObject cfgObj = cfgArr.createNestedObject();
                cfgObj[F("enabled")] = cfg.enabled;
                cfgObj[F("name")] = cfg.name;
                return true;
            });
        }
        #endif

        #if defined(ENABLE_PLUGIN_FORECAST)
        void getForecast(AsyncWebServerRequest *request, JsonObject obj) {
            getGeneric(request, obj.createNestedObject(F("generic")));

            obj[F("ts")] = Timer.getTimestamp();

            obj[F("enabled")] = this->mConfig->forecast.enabled;

            JsonArray cfgArr = obj.createNestedArray(F("cfgs"));

            this->fo->forEachCfg([cfgArr](Forecast_Cfg& cfg) {
                JsonObject cfgObj = cfgArr.createNestedObject();
                cfgObj[F("enabled")] = cfg.enabled;
                cfgObj[F("name")] = cfg.name;
                return true;
            });
        }
        #endif

        #if defined(ENABLE_PLUGIN_CASHFLOW)
        void getCashflow(AsyncWebServerRequest *request, JsonObject obj) {
            getGeneric(request, obj.createNestedObject(F("generic")));

            obj[F("ts")] = Timer.getTimestamp();

            obj[F("enabled")] = this->mConfig->cashflow.enabled;

            JsonArray cfgArr = obj.createNestedArray(F("cfgs"));

            this->cf->forEachCfg([cfgArr](CashflowCfg& cfg) {
                JsonObject cfgObj = cfgArr.createNestedObject();
                cfgObj[F("enabled")] = cfg.enabled;
                cfgObj[F("name")] = cfg.name;
                return true;
            });
        }
        #endif

        #if defined(ESP32)
        void getRadioCmtInfo(JsonObject obj) {
            obj[F("en")] = (bool) mConfig->cmt.enabled;
            auto cmt = this->sys->getRadio(Radio::Type::CMT);
            if(nullptr != cmt) {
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
            snprintf(ip, sizeof(ip), "%u.%u.%u.%u", mConfig->syslog.ip[0], mConfig->syslog.ip[1], mConfig->syslog.ip[2], mConfig->syslog.ip[3]);

            obj[F("en")] = mConfig->syslog.enabled;
            obj[F("ip")] = ip;
            obj[F("port")] = mConfig->syslog.port;
            obj[F("hostname")] = mConfig->syslog.hostname.empty() ? mConfig->sys.deviceName : mConfig->syslog.hostname;
        }
        #endif

        void getNetworkInfo(JsonObject obj) {
            #if defined(ETHERNET)
            bool isWired = this->app->isWiredConnection();
            if(!isWired) {
                obj[F("wifi_channel")] = WiFi.channel();

                char bssidStr[18];
                if(WiFi.isConnected()) {
                    uint8_t *bssid = WiFi.BSSID();
                    snprintf(bssidStr, 18, "%02X:%02X:%02X:%02X:%02X:%02X", bssid[0], bssid[1], bssid[2], bssid[3], bssid[4], bssid[5]);
                } else
                    snprintf(bssidStr, 18, "n/a");

                obj[F("bssid")] = String(bssidStr);
            }

            obj[F("wired")] = isWired;
            #else
                obj[F("wired")]        = false;
                obj[F("wifi_channel")] = WiFi.channel();
            #endif

            obj["ap_pwd"]  = mConfig->wifi.apPwd;
            obj["ssid"]    =  mConfig->wifi.stationSsid;
            obj["hidd"]    = mConfig->wifi.isHidden;
            obj["mac"]     = this->app->getMac();
            obj["ip"]      = this->app->getIp();
            obj["con_cnt"] = this->app->getWifiConnectCount();

            #if defined(ENABLE_PLUGIN_WIREGUARD)
            this->app->getWireGuardInfos(obj.createNestedObject("wg"));
            #endif
        }

        void getChipInfo(JsonObject obj) {
            obj[F("cpu_freq")]     = ESP.getCpuFreqMHz();
            obj[F("sdk")]          = ESP.getSdkVersion();

            #if defined(ESP32)
                obj[F("temp_sensor_c")] = ah::readTemperature();
                obj[F("revision")] = ESP.getChipRevision();
                obj[F("model")]    = ESP.getChipModel();
                obj[F("cores")]    = ESP.getChipCores();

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

                const esp_partition_t *partition = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_COREDUMP, "coredump");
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
                obj[F("heap_total")] = 24*1014; // FIXME: don't know correct value
            #endif
        }

        void getRadioNrf(JsonObject obj) {
            obj[F("en")] = (bool) mConfig->nrf.enabled;
            auto nrf = this->sys->getRadio(Radio::Type::NRF);
            if(nullptr != nrf) {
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
            this->app->getMqttInfos([obj](const bool connected, const uint8_t reason, const uint32_t rxCnt, const uint32_t txCnt, const uint32_t failCnt, const uint32_t publishDelay[]) {
                obj["connected"] = connected;
                obj["info"]      = reason;
                obj["tx_cnt"] = txCnt;
                obj["rx_cnt"] = rxCnt;
                obj["fail_cnt"] = failCnt;
                JsonArray arr = obj.createNestedArray("delay");
                for(uint8_t i = 0; i < 3; i++)
                    arr.add(publishDelay[i]);
            });
            this->app->getSubscriptionList(obj);
            #endif
            obj["en"] = mConfig->mqtt.enabled;
        }

        void getIp(JsonObject obj) {
            obj[F("ip")] = this->app->getIp();
        }

        void getDashboard(JsonObject obj, const char *clientIP) {
            getGeneric(nullptr, obj.createNestedObject(F("generic")), clientIP);
            obj[F("ts_sunrise")] = this->app->getSunrise() + mConfig->sun.offsetSecMorning;
            obj[F("ts_sunset")] = this->app->getSunset() + mConfig->sun.offsetSecEvening;

            JsonArray note = obj.createNestedArray(F("notification"));
            JsonArray ivArr = obj.createNestedArray(F("inverter"));
            this->sys->loopThroughInverters([this, ivArr, note](Inverter* iv) {
                JsonObject ivObj = ivArr.createNestedObject();
                ivObj[F("id")] = iv->getIndex();
                ivObj[F("enabled")] = (bool)iv->enable;
                ivObj[F("name")] = iv->name;
                ivObj[F("serial")] = String(iv->info.serial.u64, HEX);
                ivObj[F("disnightcom")] = (bool)iv->disableNightCommunication;

                // find newest alarm
                uint8_t offset = 0;
                uint32_t newestAlarm = 0;
                for(uint8_t i = 0; i < Inverter::MaxAlarmNum; i++) {
                    if((iv->lastAlarm[i].start != 0) && (iv->lastAlarm[i].start > newestAlarm)) {
                        offset = i;
                        newestAlarm = iv->lastAlarm[i].start;
                    }
                }

                for(uint8_t i = 0; i < Inverter::MaxAlarmNum; i++) {
                    uint8_t pos = (i + offset) % Inverter::MaxAlarmNum;
                    if((iv->lastAlarm[pos].start == 0) && (iv->lastAlarm[pos].end == 0))
                        continue;
                    if(iv->lastAlarm[pos].code == 1) // inverter start
                        continue;

                    char info[50];
                    snprintf(info, 50, "%s (%d)", AhoyAlarmParser::getAlarmStr(iv->lastAlarm[pos].code, iv->getGeneration()).c_str(), iv->lastAlarm[pos].code);
                    JsonObject noteObj = note.createNestedObject();
                    noteObj[F("type")] = String("alarm");
                    noteObj[F("iv_name")] = iv->name;
                    noteObj[F("info")] = String(info);
                    noteObj[F("cnt")] = iv->alarmLastProcessedIndex;
                    break;
                }
            });
        }

        DynamicJsonDocument* apiInfo(JsonObject jsonIn, const char *clientIP) {
#warning("getMaxAllocHeap used here, ensure sufficient memory is available!")
            DynamicJsonDocument* doc = new DynamicJsonDocument(5000);
            JsonObject jsonOut = doc->to<JsonObject>();

            bool retval = true;

            if(jsonIn.containsKey(F("auth"))) {
                if(mConfig->sys.adminPwd.compare(jsonIn[F("auth")].as<std::string>()) == 0) {
                    jsonOut[F("token")] = this->app->unlock(clientIP, false);
                    jsonIn[F("token")] = jsonOut[F("token")];
                } else {
                    jsonOut[F("error")] = F("ERR_AUTH");
                    retval = false;
                }
            }

            if(jsonIn.containsKey(F("cmd"))) {
                bool prot = false;
                if(isProtected(jsonIn, jsonOut, clientIP))
                    prot = true;

                retval = !prot;

                const String cmd = jsonIn["cmd"];
                if(cmd == "get_networks")
                    jsonOut[F("scan_ready")] = this->app->getAvailNetworks(jsonOut);
                else if(cmd == "get_wifi_state") {
                    jsonOut[F("connected")] = this->app->isNetworkConnected([jsonOut](String ip) {
                        jsonOut[F("ip")] = ip;
                    });
                } else if(cmd == "get_dashboard") {
                    if(prot) {
                        if((mConfig->sys.protectionMask & SettingSystem::ProtectionMaskIndex) == SettingSystem::ProtectionMaskIndex)
                            retval = false;
                    }
                    getDashboard(jsonOut, clientIP);
                }
            }

            jsonOut["success"] = retval;

            return doc;
        }

        DynamicJsonDocument* apiCtrl(JsonObject jsonIn, const char *clientIP) {
#warning("getMaxAllocHeap used here, ensure sufficient memory is available!")
            DynamicJsonDocument* doc = new DynamicJsonDocument(1000);
            JsonObject jsonOut = doc->to<JsonObject>();

            bool retval = true;

            if(jsonIn.containsKey(F("auth"))) {
                if(mConfig->sys.adminPwd.compare(jsonIn[F("auth")].as<std::string>()) == 0) {
                    jsonOut[F("token")] = this->app->unlock(clientIP, false);
                    jsonIn[F("token")] = jsonOut[F("token")];
                } else {
                    jsonOut[F("error")] = F("ERR_AUTH");
                    retval = false;
                }
            }

            if(retval && jsonIn.containsKey(F("cmd")) && !isProtected(jsonIn, jsonOut, clientIP)) {
                const String cmd = jsonIn["cmd"];
                if(cmd == "scan_networks")
                    this->app->scanNetworks();
                else if(cmd == "disable_ap")
                    this->app->disableAP(jsonIn[F("delay")]);
                else if(cmd == "restart_ahoy")
                    this->app->setRebootFlag();
                else if(cmd == "reset_rtc")
                    this->app->resetRtcMemory();
                else if(cmd == "cmt_search") {
                    if(!this->app->cmtSearch(jsonIn[F("id")], jsonIn[F("to_ch")])) {
                        jsonOut[F("error")] = F("ERR_INVERTER_NOT_FOUND");
                        retval = false;
                    }
                } else if(cmd == "catch_from_ch") {
                    this->app->cmtCatchFromCh(jsonIn[F("id")], jsonIn[F("from_channel")]);
                }
                #if defined(ENABLE_PLUGIN_BATTERY)
                else if(cmd == "bat_state_toggle") {
                    jsonOut[F("id")] = jsonIn[F("id")];
                    BatteryCfg* cfg = this->bat->findCfgById((uint8_t)jsonIn[F("id")]);
                    if(nullptr != cfg) {
                        cfg->state = toTristate(jsonIn[F("val")]);
                        jsonOut[F("val")] = toBool(cfg->state);
                    }
                }
                #endif /*ENABLE_PLUGIN_BATTERY*/
                else {
                    Inverter *iv = nullptr;
                    bool accepted = true;
                    if(jsonIn.containsKey(F("id"))) {
                        iv = this->sys->findInverterById(jsonIn[F("id")]);
                        jsonOut[F("id")] = jsonIn[F("id")];
                    }

                    if(nullptr == iv) {
                        jsonOut[F("error")] = F("ERR_INDEX");
                        retval = false;
                    } else {
                        if(cmd == "power") {
                            accepted = iv->setDevControlRequest((jsonIn[F("val")] == 1) ? TurnOn : TurnOff);
                        } else if(cmd == "restart") {
                            accepted = iv->setDevControlRequest(Restart);
                        } else if(cmd.startsWith("limit_")) {
                            iv->powerLimitSetPoint[0] = static_cast<uint16_t>(std::round(jsonIn["val"].as<float>() * 10.0));
                            if(cmd == "limit_persistent_relative")
                                iv->powerLimitSetPoint[1] = RelativPersistent;
                            else if(cmd == "limit_persistent_absolute")
                                iv->powerLimitSetPoint[1] = AbsolutPersistent;
                            else if(cmd == "limit_nonpersistent_relative")
                                iv->powerLimitSetPoint[1] = RelativNonPersistent;
                            else if(cmd == "limit_nonpersistent_absolute")
                                iv->powerLimitSetPoint[1] = AbsolutNonPersistent;

                            accepted = iv->setDevControlRequest(ActivePowerContr);
                        } else if(cmd == "dev") {
                            Log.info(DebugPrint::Function::System, "dev cmd");
                            iv->setDevCommand(jsonIn[F("val")].as<int>());
                        } else {
                            jsonOut[F("error")] = F("ERR_UNKNOWN_CMD");
                            retval = false;
                        }

                        if(!accepted) {
                            jsonOut[F("error")] = F("ERR_LIMIT_NOT_ACCEPT");
                            retval = false;
                        } else
                            app->triggerTickSend(iv->getIndex());
                    }
                }
            } else
                retval = false;

            jsonOut["success"] = retval;

            return doc;
        }

        DynamicJsonDocument* apiSetup(JsonObject jsonIn, const char *clientIP) {
            const String cmd = jsonIn["cmd"];
#warning("getMaxAllocHeap used here, ensure sufficient memory is available!")
            DynamicJsonDocument* doc;

            if(cmd == F("get_config"))
                doc = new DynamicJsonDocument(ah::getMaxAllocHeap());
            else
#warning("getMaxAllocHeap used here, ensure sufficient memory is available!")
                doc = new DynamicJsonDocument(1000);

            JsonObject jsonOut = doc->to<JsonObject>();
            bool retval = true;

            if(isProtected(jsonIn, jsonOut, clientIP))
                retval = false;
            else {
                if(cmd == F("get_config")) {
                    jsonIn.clear();
                    this->app->getConfiguration(jsonOut);
                    Log.moduleList(jsonOut, "serial_modules");
                } else if(cmd == F("set_config"))
                    retval = this->app->setConfiguration(jsonIn);
                else if(cmd == F("clear_config"))
                    this->app->eraseSettings();
                else if(cmd == F("set_time"))
                    this->app->setTimestamp(jsonIn[F("val")]);
                else if(cmd == F("sync_ntp"))
                    this->app->setTimestamp(0); // 0: update ntp flag
                else if(cmd == F("serial_utc_offset"))
                    mTimezoneOffset = jsonIn[F("val")];
            #if defined(ENABLE_MQTT)
                else if(cmd == F("discovery_cfg"))
                    this->app->setMqttDiscoveryFlag(); // for homeassistant
            #endif
                else if(cmd == F("save_wifi")) {
                    this->app->setWifiCredentials(jsonIn);
                } else if(cmd == "set_dtu_pwd") {
                    retval = this->app->setDtuPassword(jsonIn["pwd"]);
                } else if(cmd == "set_privacy") {
                    mConfig->sys.onlineUpdate = jsonIn["online"];
                    mConfig->sys.anonymousStatistics = jsonIn["stats"];
                } else {
                    jsonOut[F("error")] = F("ERR_UNKNOWN_CMD");
                    retval = false;
                }
            }

            jsonOut["success"] = retval;

            return doc;
        }

        bool isProtected(JsonObject jsonIn, JsonObject jsonOut, const char *clientIP) {
            if(mConfig->sys.adminPwd.length() > 0) { // check if admin password is set
                if(strncmp("*", clientIP, 1) != 0) { // no call from MqTT
                    const char* token = nullptr;
                    if(jsonIn.containsKey(F("token")))
                        token = jsonIn["token"];

                    if(!this->app->isProtected(clientIP, token, false))
                        return false;

                    jsonOut[F("error")] = F("ERR_PROTECTED");
                    return true;
                }
            }

            return false;
        }

        void handlePathWithId(const String& path, const String& prefix, std::function<void(uint8_t)> handler) {
            if (path.startsWith(prefix)) {
                uint8_t id = static_cast<uint8_t>(path.substring(prefix.length()).toInt());
                handler(id);
            }
        }

    private:
        /*constexpr static uint8_t acList[] = {FLD_UAC, FLD_IAC, FLD_PAC, FLD_F, FLD_PF, FLD_T, FLD_YT,
            FLD_YD, FLD_PDC, FLD_EFF, FLD_Q, FLD_MP, FLD_MT};
        constexpr static uint8_t acListHmt[] = {FLD_UAC_1N, FLD_IAC_1, FLD_PAC, FLD_F, FLD_PF, FLD_T,
            FLD_YT, FLD_YD, FLD_PDC, FLD_EFF, FLD_Q, FLD_MP, FLD_MT};
        constexpr static uint8_t dcList[] = {FLD_UDC, FLD_IDC, FLD_PDC, FLD_YD, FLD_YT, FLD_IRR, FLD_MP};
*/

    private:
        IApp *app;
        HmSystem *sys;
        AsyncWebServer *webServer;
        Settings *settings;
        Settings::Config *mConfig;
        DataManagement::RestApiHelper dataClass;

        uint32_t mTimezoneOffset = 0;
        uint32_t mHeapFree = 0, mHeapFreeBlk = 0;
        uint8_t mHeapFrag = 0;
        uint8_t *mTmpBuf = nullptr;
        uint32_t mTmpSize = 0;

        #if defined(ENABLE_PLUGIN_ZEROEXPORT)
        ZeroExport *ze;
        #endif

        #if defined(ENABLE_PLUGIN_POWERMETER)
        Powermeter *pm;
        #endif

        #if defined(ENABLE_PLUGIN_CONSUMER)
        Consumer *con;
        #endif

        #if defined(ENABLE_PLUGIN_BATTERY)
        Battery *bat;
        #endif

        #if defined(ENABLE_PLUGIN_FORECAST)
        Forecast *fo;
        #endif

        #if defined(ENABLE_PLUGIN_CASHFLOW)
        Cashflow *cf;
        #endif
   };

#endif /*__WEB_API_H__*/
