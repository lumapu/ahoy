//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __WEB_API_H__
#define __WEB_API_H__

#include "../utils/dbg.h"
#include "../appInterface.h"
#include "../hm/HmSystem.hpp"
#include "../utils/helper.h"
#include "lang.h"
#include "AsyncJson.h"
#include "ESPAsyncWebServer.h"

#include "plugins/history.h"
#include <base64.h>

#if defined(F) && defined(ESP32)
#undef F
#define F(sl) (sl)
#endif

template<class HMSYSTEM>
class RestApi {
    public:
        RestApi() {
            mTimezoneOffset = 0;
            mHeapFree       = 0;
            mHeapFreeBlk    = 0;
            mHeapFrag       = 0;
        }

        void setup(IApp *app, HMSYSTEM *sys, AsyncWebServer *srv, Settings::Config *config) {
            mApp      = app;
            mSrv      = srv;
            mSys      = sys;
            mConfig   = config;

            #if defined(ENABLE_HISTORY_LOAD_DATA)
            mSrv->on("/api/addYDHist",
                             HTTP_POST, std::bind(&RestApi::onApiPost, this, std::placeholders::_1),
                                        std::bind(&RestApi::onApiPostYDHist,this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3, std::placeholders::_4, std::placeholders::_5, std::placeholders::_6));
            #endif
            mSrv->on("/api", HTTP_POST, std::bind(&RestApi::onApiPost,     this, std::placeholders::_1)).onBody(
                                        std::bind(&RestApi::onApiPostBody, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3, std::placeholders::_4, std::placeholders::_5));
            mSrv->on("/api", HTTP_GET,  std::bind(&RestApi::onApi,         this, std::placeholders::_1));

            mSrv->on("/get_setup", HTTP_GET,  std::bind(&RestApi::onDwnldSetup, this, std::placeholders::_1));
            #if defined(ESP32)
            mSrv->on("/coredump", HTTP_GET,  std::bind(&RestApi::getCoreDump, this, std::placeholders::_1));
            #endif
        }

        uint32_t getTimezoneOffset(void) {
            return mTimezoneOffset;
        }

        void ctrlRequest(JsonObject obj) {
            DynamicJsonDocument json(128);
            JsonObject dummy = json.as<JsonObject>();
            if(obj[F("path")] == "info")
                apiInfo(obj, dummy, "*");
            else if(obj[F("path")] == "ctrl")
                apiCtrl(obj, dummy, "*");
            else if(obj[F("path")] == "setup")
                apiSetup(obj, dummy, "*");
        }

    private:
        void onApi(AsyncWebServerRequest *request) {
            DPRINTLN(DBG_VERBOSE, String("onApi: ") + String((uint16_t)request->method())); // 1 == Get, 3 == POST

            mHeapFree = ESP.getFreeHeap();
            #ifndef ESP32
            mHeapFreeBlk = ESP.getMaxFreeBlockSize();
            mHeapFrag = ESP.getHeapFragmentation();
            #else
            mHeapFreeBlk = heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT);
            if(mHeapFree > 0)
                mHeapFrag = 100 - ((mHeapFreeBlk * 100) / mHeapFree);
            else
                mHeapFrag = 0;
            #endif

            #if defined(ESP32)
            AsyncJsonResponse* response = new AsyncJsonResponse(false, 10000);
            #else
            AsyncJsonResponse* response = new AsyncJsonResponse(false, 6000);
            #endif
            JsonObject root = response->getRoot();

            String path = request->url().substring(5);
            if(path == "system")              getSysInfo(request, root);
            else if(path == "generic")        getGeneric(request, root);
            else if(path == "inverter/list")  getInverterList(request, root);
            else if(path == "index")          getIndex(request, root);
            else if(path == "setup/networks") getNetworks(root);
            else if(path == "setup/getip")    getIp(root);
            else if(path == "live")           getLive(request,root);
            #if defined(ENABLE_HISTORY)
            else if (path == "powerHistory")  getPowerHistory(request, root, HistoryStorageType::POWER);
            else if (path == "powerHistoryDay")  getPowerHistory(request, root, HistoryStorageType::POWER_DAY);
            #endif /*ENABLE_HISTORY*/
            else {
                if(path.substring(0, 12) == "inverter/id/")
                    getInverter(root, request->url().substring(17).toInt());
                else if(path.substring(0, 15) == "inverter/alarm/")
                    getIvAlarms(root, request->url().substring(20).toInt());
                else if(path.substring(0, 14) == "inverter/info/")
                    getIvInfo(root, request->url().substring(19).toInt());
                else if(path.substring(0, 16) == "inverter/pwrack/")
                    getIvPowerLimitAck(root, request->url().substring(21).toInt());
                else if(path.substring(0, 14) == "inverter/grid/")
                    getGridProfile(root, request->url().substring(19).toInt());
                else
                    getNotFound(root, F("http://") + request->host() + F("/api/"));
            }

            //DPRINTLN(DBG_INFO, "API mem usage: " + String(root.memoryUsage()));
            response->addHeader("Access-Control-Allow-Origin", "*");
            response->addHeader("Access-Control-Allow-Headers", "content-type");
            response->setLength();
            request->send(response);
        }

        void onApiPost(AsyncWebServerRequest *request) {
            DPRINTLN(DBG_VERBOSE, "onApiPost");
            #if defined(ETHERNET)
            // workaround for AsyncWebServer_ESP32_W5500, because it can't distinguish
            // between HTTP_GET and HTTP_POST if both are registered
            if(request->method() == HTTP_GET)
                onApi(request);
            #endif
        }

        #if defined(ENABLE_HISTORY_LOAD_DATA)
        // VArt67: For debugging history graph. Loading data into graph
        void onApiPostYDHist(AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, size_t final) {
            uint32_t total = request->contentLength();
            DPRINTLN(DBG_DEBUG, "[onApiPostYieldDHistory ] " + filename + " index:" + index + " len:" + len + " total:" + total + " final:" + final);

            if (0 == index) {
                if (NULL != mTmpBuf)
                    delete[] mTmpBuf;
                mTmpBuf = new uint8_t[total + 1];
                mTmpSize = total;
            }
            if (mTmpSize >= (len + index))
                memcpy(&mTmpBuf[index], data, len);

            if (!final)
                return;  // not last frame - nothing to do

            mTmpSize = len + index;  // correct the total size
            mTmpBuf[mTmpSize] = 0;

            #ifndef ESP32
            DynamicJsonDocument json(ESP.getMaxFreeBlockSize() - 512);  // need some memory on heap
            #else
            DynamicJsonDocument json(12000);  // does this work? I have no ESP32 :-(
            #endif
            DeserializationError err = deserializeJson(json, static_cast<const char *>(mTmpBuf, mTmpSize));
            json.shrinkToFit();
            JsonObject obj = json.as<JsonObject>();

            // Debugging
            // mTmpBuf[mTmpSize] = 0;
            // DPRINTLN(DBG_DEBUG, (const char *)mTmpBuf);

            if (!err && obj) {
                // insert data into yieldDayHistory object
                HistoryStorageType dataType;
                if (obj["maxDay"] > 0)  // this is power history data
                {
                    dataType = HistoryStorageType::POWER;
                    if (obj["refresh"] > 60)
                        dataType = HistoryStorageType::POWER_DAY;

                }
                else
                    dataType = HistoryStorageType::YIELD;

                size_t cnt = obj[F("value")].size();
                DPRINTLN(DBG_DEBUG, "ArraySize: " + String(cnt));

                for (uint16_t i = 0; i < cnt; i++) {
                    uint16_t val = obj[F("value")][i];
                    mApp->addValueToHistory((uint8_t)dataType, 0, val);
                    // DPRINT(DBG_VERBOSE, "value " + String(i) + ": " + String(val) + ", ");
                }
                uint32_t refresh = obj[F("refresh")];
                mApp->addValueToHistory((uint8_t)dataType, 1, refresh);
                if (dataType != HistoryStorageType::YIELD) {
                    uint32_t ts = obj[F("lastValueTs")];
                    mApp->addValueToHistory((uint8_t)dataType, 2, ts);
                }

            } else {
                switch (err.code()) {
                    case DeserializationError::Ok:
                        break;
                    case DeserializationError::IncompleteInput:
                        DPRINTLN(DBG_DEBUG, F("Incomplete input"));
                        break;
                    case DeserializationError::InvalidInput:
                        DPRINTLN(DBG_DEBUG, F("Invalid input"));
                        break;
                    case DeserializationError::NoMemory:
                        DPRINTLN(DBG_DEBUG, F("Not enough memory ") + String(json.capacity()) + " bytes");
                        break;
                    default:
                        DPRINTLN(DBG_DEBUG, F("Deserialization failed"));
                        break;
                }
            }

            request->send(204);  // Success with no page load
            delete[] mTmpBuf;
            mTmpBuf = NULL;
        }
        #endif

        void onApiPostBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
            DPRINTLN(DBG_VERBOSE, "onApiPostBody");

            if(0 == index) {
                if(nullptr != mTmpBuf)
                    delete[] mTmpBuf;
                mTmpBuf = new uint8_t[total+1];
                mTmpSize = total;
            }
            if(mTmpSize >= (len + index))
                memcpy(&mTmpBuf[index], data, len);

            if((len + index) != total)
                return; // not last frame - nothing to do

            #if defined(PLUGIN_ZEROEXPORT)
            DynamicJsonDocument json(total * 2);
            AsyncJsonResponse* response = new AsyncJsonResponse(false, 12000);
            #else
            DynamicJsonDocument json(8000);
            AsyncJsonResponse* response = new AsyncJsonResponse(false, 8000);
            #endif

            JsonObject root = response->getRoot();
            DeserializationError err = deserializeJson(json, reinterpret_cast<const char*>(mTmpBuf), mTmpSize);

            DPRINTLN(DBG_DEBUG, "total size: " + String(total));
            DPRINTLN(DBG_DEBUG, "json size:" + String(json.memoryUsage()));

            if(!json.is<JsonObject>())
                root[F("error")] = F(DESER_FAILED);
            else {
                JsonObject obj = json.as<JsonObject>();

                root[F("success")] = (err) ? false : true;
                if(!err) {
                    String path = request->url().substring(5);
                    if(path == "info")
                        root[F("success")] = apiInfo(obj, root, request->client()->remoteIP().toString().c_str());
                    else if(path == "ctrl")
                        root[F("success")] = apiCtrl(obj, root, request->client()->remoteIP().toString().c_str());
                    else if(path == "setup")
                        root[F("success")] = apiSetup(obj, root, request->client()->remoteIP().toString().c_str());
                    else {
                        root[F("success")] = false;
                        root[F("error")]   = F(PATH_NOT_FOUND) + path;
                    }
                } else {
                    switch (err.code()) {
                        case DeserializationError::Ok: break;
                        case DeserializationError::IncompleteInput: root[F("error")] = F(INCOMPLETE_INPUT); break;
                        case DeserializationError::InvalidInput:    root[F("error")] = F(INVALID_INPUT);    break;
                        case DeserializationError::NoMemory:        root[F("error")] = F(NOT_ENOUGH_MEM);   break;
                        default:                                    root[F("error")] = F(DESER_FAILED);     break;
                    }
                }
            }

            response->setLength();
            request->send(response);
            delete[] mTmpBuf;
            mTmpBuf = nullptr;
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
            #if defined(ENABLE_HISTORY)
            ep[F("powerHistory")]     = url + F("powerHistory");
            ep[F("powerHistoryDay")]  = url + F("powerHistoryDay");
            #endif
        }


        void onDwnldSetup(AsyncWebServerRequest *request) {
            AsyncWebServerResponse *response;

            // save settings to have latest firmware changes in export
            mApp->saveSettings(false);

            File fp = LittleFS.open("/settings.json", "r");
            if(!fp) {
                DPRINTLN(DBG_ERROR, F("failed to load settings"));
                response = request->beginResponse(200, F("application/json; charset=utf-8"), "{}");
            }
            else {
                String tmp = fp.readString();
                int i = 0;
                // remove all passwords
                while (i != -1) {
                    i = tmp.indexOf("\"pwd\":", i);
                    if(-1 != i) {
                        i+=7;
                        tmp.remove(i, tmp.indexOf("\"", i)-i);
                    }
                }
                i = 0;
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

            String filename = ah::getDateTimeStrFile(gTimezone.toLocal(mApp->getTimestamp()));
            filename += "_v" + String(mApp->getVersion());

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
                        DPRINTLN(DBG_ERROR, F("can't read partition"));

                    return maxLen;
                });

                String filename = ah::getDateTimeStrFile(gTimezone.toLocal(mApp->getTimestamp()));
                filename += "_v" + String(mApp->getVersion());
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

        void getGeneric(AsyncWebServerRequest *request, JsonObject obj, const char* ip = nullptr) {
            mApp->resetLockTimeout();
            #if defined(ETHERNET)
                obj[F("wired")] = mApp->isWiredConnection();
            #else
                obj[F("wired")]        = false;
            #endif
            obj[F("wifi_rssi")]   = (WiFi.status() != WL_CONNECTED) ? 0 : WiFi.RSSI();
            obj[F("ts_uptime")]   = mApp->getUptime();
            obj[F("ts_now")]      = mApp->getTimestamp();
            obj[F("version")]     = String(mApp->getVersion());
            obj[F("modules")]     = String(mApp->getVersionModules());
            obj[F("build")]       = String(AUTO_GIT_HASH);
            obj[F("env")]         = String(ENV_NAME);
            obj[F("host")]        = mConfig->sys.deviceName;
            if(nullptr != request)
                obj[F("menu_prot")]   = mApp->isProtected(request->client()->remoteIP().toString().c_str(), "", true);
            else if(nullptr != ip)
                obj[F("menu_prot")] = mApp->isProtected(ip, "", true);
            obj[F("menu_mask")]   = (uint16_t)(mConfig->sys.protectionMask );
            obj[F("menu_protEn")] = (bool) (mConfig->sys.adminPwd[0] != '\0');
            obj[F("cst_lnk")]     = String(mConfig->web.customLink);
            obj[F("cst_lnk_txt")] = String(mConfig->web.customLinkText);
            obj[F("region")]      = mConfig->sys.region;
            obj[F("timezone")]    = mConfig->sys.timezone;

        #if defined(ESP32)
            obj[F("esp_type")]    = F("ESP32");
        #else
            obj[F("esp_type")]    = F("ESP8266");
        #endif
        }

        void getSysInfo(AsyncWebServerRequest *request, JsonObject obj) {
            obj[F("device_name")]  = mConfig->sys.deviceName;
            obj[F("dark_mode")]    = (bool)mConfig->sys.darkMode;
            obj[F("sched_reboot")] = (bool)mConfig->sys.schedReboot;

            obj[F("pwd_set")]      = (strlen(mConfig->sys.adminPwd) > 0);
            obj[F("prot_mask")]    = mConfig->sys.protectionMask;

            getGeneric(request, obj.createNestedObject(F("generic")));
            getChipInfo(obj.createNestedObject(F("chip")));
            getRadioNrf(obj.createNestedObject(F("radioNrf")));
            getMqttInfo(obj.createNestedObject(F("mqtt")));
            getNetworkInfo(obj.createNestedObject(F("network")));
            getMemoryInfo(obj.createNestedObject(F("memory")));
            #if defined(ESP32)
            getRadioCmtInfo(obj.createNestedObject(F("radioCmt")));
            #endif

            /*uint8_t max;
            mApp->getSchedulerInfo(&max);
            obj[F("schMax")] = max;*/
        }

        void getIvPowerLimitAck(JsonObject obj, uint8_t id) {
            Inverter *iv = mSys->findInverterById(id);
            if(NULL == iv) {
                obj[F("error")] = F(INV_NOT_FOUND);
                return;
            }
            obj["ack"] = (bool)iv->powerLimitAck;
        }

        void getInverterList(AsyncWebServerRequest *request, JsonObject obj) {
            getGeneric(request, obj.createNestedObject(F("generic")));

            obj[F("ts_ref")] = mApp->getTimestamp();
            JsonArray invArr = obj.createNestedArray(F("inverter"));

            mSys->loopThroughInverters([this, invArr](Inverter* iv) {
                JsonObject obj2 = invArr.createNestedObject();
                obj2[F("id")]       = iv->getIndex();
                obj2[F("enabled")]  = (bool)iv->enableCommunication;
                obj2[F("name")]     = String(iv->name);
                obj2[F("serial")]   = String(iv->info.serial.u64, HEX);
                obj2[F("version")]  = String(iv->getFwVersion());
                obj2[F("channels")] = iv->info.numCh;
                obj2[F("freq")]     = iv->getFrequency();
                obj2[F("disnightcom")] = (bool)iv->disableNightCommunication;
                obj2[F("generation")]  = (uint8_t)iv->info.generation;
                obj2[F("max_pwr")] = iv->getMaxPower();
                if(0xff == iv->getPowerLevel()) {
                    if((AhoyLib::Generation::HMT == iv->info.generation) || (AhoyLib::Generation::HMS == iv->info.generation))
                        obj2[F("pa")] = 30; // 20dBm
                    else
                        obj2[F("pa")] = 1; // low
                } else
                    obj2[F("pa")] = iv->getPowerLevel();

                for(uint8_t j = 0; j < iv->info.numCh; j ++) {
                    obj2[F("ch_yield_cor")][j] = (double)iv->yieldCorrection[j];
                    obj2[F("ch_name")][j]      = iv->channelName[j];
                    obj2[F("ch_max_pwr")][j]   = iv->channelMaxPower[j];
                }
            });
        }


        void getInverter(JsonObject obj, uint8_t id) {
            Inverter *iv = mSys->findInverterById(id);
            if(NULL == iv) {
                obj[F("error")] = F(INV_NOT_FOUND);
                return;
            }

            record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
            obj[F("id")]               = id;
            obj[F("power_limit_read")] = ah::round1(iv->getChannelFieldValue(CH0, FLD_ACT_ACTIVE_PWR_LIMIT, iv->getRecordStruct(SystemConfigPara)));
            obj[F("power_limit_ack")]  = iv->powerLimitAck;
            obj[F("ts_last_success")]  = rec->ts;
            obj[F("status")]           = (uint8_t)iv->getStatus();
            obj[F("alarm_cnt")]        = iv->alarmCnt;
            obj[F("rssi")]             = iv->rssi;
            obj[F("ts_max_ac_pwr")]    = iv->tsMaxAcPower;
            obj[F("ts_max_temp")]      = iv->tsMaxTemperature;

            JsonArray ch = obj.createNestedArray("ch");

            // AC
            uint8_t pos;
            obj[F("ch_name")][0] = "AC";
            JsonArray ch0 = ch.createNestedArray();
            if(AhoyLib::Generation::HMT == iv->info.generation) {
                for (uint8_t fld = 0; fld < sizeof(acListHmt); fld++) {
                    pos = (iv->getPosByChFld(CH0, acListHmt[fld], rec));
                    ch0[fld] = (0xff != pos) ? ah::round3(iv->getValue(pos, rec)) : 0.0;
                }
            } else  {
                for (uint8_t fld = 0; fld < sizeof(acList); fld++) {
                    pos = (iv->getPosByChFld(CH0, acList[fld], rec));
                    ch0[fld] = (0xff != pos) ? ah::round3(iv->getValue(pos, rec)) : 0.0;
                }
            }

            // DC
            for(uint8_t j = 0; j < iv->info.numCh; j ++) {
                obj[F("ch_name")][j+1] = iv->channelName[j];
                obj[F("ch_max_pwr")][j+1] = iv->channelMaxPower[j];
                JsonArray cur = ch.createNestedArray();
                for (uint8_t fld = 0; fld < sizeof(dcList); fld++) {
                    pos = (iv->getPosByChFld((j+1), dcList[fld], rec));
                    cur[fld] = (0xff != pos) ? ah::round3(iv->getValue(pos, rec)) : 0.0;
                }
            }
        }

        void getGridProfile(JsonObject obj, uint8_t id) {
            Inverter *iv = mSys->findInverterById(id);
            if(NULL == iv) {
                return;
            }

            obj[F("name")] = String(iv->name);
            obj[F("grid")] = iv->getGridProfile();
        }

        void getIvAlarms(JsonObject obj, uint8_t id) {
            Inverter *iv = mSys->findInverterById(id);
            if(NULL == iv) {
                obj[F("error")] = F(INV_NOT_FOUND);
                return;
            }

            obj[F("iv_id")]   = id;
            obj[F("iv_name")] = String(iv->name);
            obj[F("cnt")]     = iv->alarmCnt;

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

                alarm[arrIdx][F("code")]  = iv->lastAlarm[pos].code;
                alarm[arrIdx][F("str")]   = iv->getAlarmStr(iv->lastAlarm[pos].code);
                alarm[arrIdx][F("start")] = iv->lastAlarm[pos].start;
                alarm[arrIdx][F("end")]   = iv->lastAlarm[pos].end;
                arrIdx++;
            }
        }

        void getIvInfo(JsonObject obj, uint8_t id) {
            Inverter *iv = mSys->findInverterById(id);
            if(NULL == iv) {
                obj[F("error")] = F(INV_NOT_FOUND);
                return;
            }

            record_t *rec = iv->getRecordStruct(InverterDevInform_Simple);

            obj[F("id")]         = id;
            obj[F("name")]       = String(iv->name);
            obj[F("serial")]     = String(iv->info.serial.u64, HEX);
            obj[F("generation")] = (uint8_t)iv->info.generation;
            obj[F("max_pwr")]    = iv->getMaxPower();
            obj[F("part_num")]   = iv->getChannelFieldValueInt(CH0, FLD_PART_NUM, rec);
            obj[F("hw_ver")]     = iv->getChannelFieldValueInt(CH0, FLD_HW_VERSION, rec);
            obj[F("prod_cw")]    = iv->info.prodKw;
            obj[F("prod_year")]  = iv->info.prodYear;


            rec = iv->getRecordStruct(InverterDevInform_All);
            char buf[10];
            uint16_t val;

            val = iv->getChannelFieldValueInt(CH0, FLD_FW_BUILD_MONTH_DAY, rec);
            snprintf(buf, 10, "-%02d-%02d", (val / 100), (val % 100));
            obj[F("fw_date")]    = String(iv->getChannelFieldValueInt(CH0, FLD_FW_BUILD_YEAR, rec)) + String(buf);
            val = iv->getChannelFieldValueInt(CH0, FLD_FW_BUILD_HOUR_MINUTE, rec);
            snprintf(buf, 10, "%02d:%02d", (val / 100), (val % 100));
            obj[F("fw_time")]    = String(buf);
            val = iv->getChannelFieldValueInt(CH0, FLD_FW_VERSION, rec);
            snprintf(buf, 10, "%d.%02d.%02d", (val / 10000), ((val % 10000) / 100), (val % 100));
            obj[F("fw_ver")]     = String(buf);
            obj[F("boot_ver")]   = iv->getChannelFieldValueInt(CH0, FLD_BOOTLOADER_VER, rec);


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
            obj[F("rssi")]           = iv->rssi;
        }

        #if defined(ESP32)
        void getRadioCmtInfo(JsonObject obj) {
            obj[F("en")] = (bool) mConfig->cmt.enabled;
            if(mConfig->cmt.enabled) {
                Radio* cmt = mSys->getRadio(Radio::Type::CMT);
                if(nullptr != cmt) {
                    obj[F("isconnected")] = cmt->isChipConnected();
                    obj[F("sn")]          = String(cmt->getDTUSn(), HEX);
                    obj[F("irqOk")]       = cmt->mIrqOk;
                } else
                    obj[F("isconnected")] = false;
            }
        }
        #endif

        void getNetworkInfo(JsonObject obj) {
            #if defined(ETHERNET)
            bool isWired = mApp->isWiredConnection();
            if(!isWired)
                obj[F("wifi_channel")] = WiFi.channel();

            obj[F("wired")] = isWired;
            #else
                obj[F("wired")]        = false;
                obj[F("wifi_channel")] = WiFi.channel();
            #endif

            obj[F("ap_pwd")] = mConfig->wifi.apPwd;
            obj[F("ssid")]   = mConfig->wifi.stationSsid;
            obj[F("hidd")]   = mConfig->wifi.isHidden;
            obj[F("mac")]    = mApp->getMac();
            obj[F("ip")]     = mApp->getIp();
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
            if(mConfig->nrf.enabled) {
                Radio* nrf = mSys->getRadio(Radio::Type::NRF);
                if(nullptr != nrf) {
                    obj[F("isconnected")] = nrf->isChipConnected();
                    obj[F("dataRate")]    = nrf->getDataRate();
                    obj[F("sn")]          = String(nrf->getDTUSn(), HEX);
                    obj[F("irqOk")]       = nrf->mIrqOk;
                } else {
                    obj[F("isconnected")] = false;
                }
            }
        }

        void getMqttInfo(JsonObject obj) {
            obj[F("enabled")]   = (mConfig->mqtt.broker[0] != '\0');
            obj[F("connected")] = mApp->getMqttIsConnected();
            obj[F("tx_cnt")]    = mApp->getMqttTxCnt();
            obj[F("rx_cnt")]    = mApp->getMqttRxCnt();
            obj[F("interval")]  = mConfig->mqtt.interval;
        }

        void getIndex(AsyncWebServerRequest *request, JsonObject obj) {
            getGeneric(request, obj.createNestedObject(F("generic")));
            obj[F("ts_now")]     = mApp->getTimestamp();
            obj[F("ts_sunrise")] = mApp->getSunrise();
            obj[F("ts_sunset")]  = mApp->getSunset();
            obj[F("ts_offsSr")]  = mConfig->sun.offsetSecMorning;
            obj[F("ts_offsSs")]  = mConfig->sun.offsetSecEvening;

            JsonArray inv = obj.createNestedArray(F("inverter"));

            bool disNightCom = false;
            mSys->loopThroughInverters([this, inv, &disNightCom](Inverter* iv) {
                record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
                JsonObject invObj = inv.createNestedObject();
                invObj[F("enabled")]         = (bool)iv->enableCommunication;
                invObj[F("id")]              = iv->getIndex();
                invObj[F("name")]            = String(iv->name);
                invObj[F("cur_pwr")]         = ah::round3(iv->getChannelFieldValue(CH0, FLD_PAC, rec));
                invObj[F("is_avail")]        = iv->isAvailable();
                invObj[F("is_producing")]    = iv->isProducing();
                invObj[F("ts_last_success")] = iv->getLastTs(rec);
                if(iv->disableNightCommunication)
                    disNightCom = true;
            });
            obj[F("disNightComm")] = disNightCom;

            JsonArray warn = obj.createNestedArray(F("warnings"));
            if(mApp->getRebootRequestState())
                warn.add(F(REBOOT_ESP_APPLY_CHANGES));
            if(0 == mApp->getTimestamp())
                warn.add(F(TIME_NOT_SET));
            #if !defined(ESP32)
            if(mApp->getWasInCh12to14())
                warn.add(F(WAS_IN_CH_12_TO_14));
            #endif
        }

        void getNetworks(JsonObject obj) {
            obj[F("success")] = mApp->getAvailNetworks(obj);
            obj[F("ip")] = mApp->getIp();
        }

        void getIp(JsonObject obj) {
            obj[F("ip")] = mApp->getIp();
        }

        void getLive(AsyncWebServerRequest *request, JsonObject obj) {
            getGeneric(request, obj.createNestedObject(F("generic")));
            obj[F("refresh")] = mConfig->dtu.sendInterval;
            obj[F("max_total_pwr")] = ah::round3(mApp->getTotalMaxPower());

            for (uint8_t fld = 0; fld < sizeof(acList); fld++) {
                obj[F("ch0_fld_units")][fld] = String(units[fieldUnits[acList[fld]]]);
                obj[F("ch0_fld_names")][fld] = String(fields[acList[fld]]);
            }
            for (uint8_t fld = 0; fld < sizeof(dcList); fld++) {
                obj[F("fld_units")][fld] = String(units[fieldUnits[dcList[fld]]]);
                obj[F("fld_names")][fld] = String(fields[dcList[fld]]);
            }

            mSys->loopThroughInverters([this, obj](Inverter* iv) {
                bool parse = false;
                if(NULL != iv)
                    parse = iv->enableCommunication;
                obj[F("iv")][iv->getIndex()] = parse;
            });
        }

        void getDashboard(JsonObject obj, const char *clientIP) {
            getGeneric(nullptr, obj.createNestedObject(F("generic")), clientIP);

            JsonArray note = obj.createNestedArray(F("notification"));
            JsonArray ivArr = obj.createNestedArray(F("inverter"));
            mSys->loopThroughInverters([this, ivArr, note](Inverter* iv) {
                JsonObject ivObj = ivArr.createNestedObject();
                ivObj[F("id")] = iv->getIndex();
                ivObj[F("enabled")] = (bool)iv->enableCommunication;
                ivObj[F("name")] = String(iv->name);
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
                    snprintf(info, 50, "%s (%d)", iv->getAlarmStr(iv->lastAlarm[pos].code).c_str(), iv->lastAlarm[pos].code);
                    JsonObject noteObj = note.createNestedObject();
                    noteObj[F("type")] = String("alarm");
                    noteObj[F("iv_name")] = String(iv->name);
                    noteObj[F("info")] = String(info);
                    noteObj[F("cnt")] = iv->alarmCnt;
                    break;
                }
            });
        }

        #if defined(ENABLE_HISTORY)
        void getPowerHistory(AsyncWebServerRequest *request, JsonObject obj, HistoryStorageType type) {
            getGeneric(request, obj.createNestedObject(F("generic")));
            obj[F("refresh")] = mApp->getHistoryPeriod(static_cast<uint8_t>(type));

            uint16_t max = 0;
            for (uint16_t fld = 0; fld < HISTORY_DATA_ARR_LENGTH; fld++) {
                uint16_t value = mApp->getHistoryValue(static_cast<uint8_t>(type), fld);
                obj[F("value")][fld] = value;
                if (value > max)
                    max = value;
            }
            obj[F("max")] = max;

            if(HistoryStorageType::POWER_DAY == type) {
                float yldDay = 0;
                mSys->loopThroughInverters([this, &yldDay](Inverter* iv) {
                    record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
                    yldDay += iv->getChannelFieldValue(CH0, FLD_YD, rec);
                });
                obj[F("yld")] = ah::round3(yldDay / 1000.0);
            }

            obj[F("lastValueTs")] = mApp->getHistoryLastValueTs(static_cast<uint8_t>(type));
        }
        #endif /*ENABLE_HISTORY*/


        #if defined(ENABLE_HISTORY_YIELD_PER_DAY)
        void getYieldDayHistory(AsyncWebServerRequest *request, JsonObject obj) {
            obj[F("refresh")] = mApp->getHistoryPeriod((uint8_t)HistoryStorageType::YIELD);
            uint16_t max = 0;
            for (uint16_t fld = 0; fld < HISTORY_DATA_ARR_LENGTH; fld++) {
                uint16_t value = mApp->getHistoryValue((uint8_t)HistoryStorageType::YIELD, fld);
                obj[F("value")][fld] = value;
                if (value > max)
                    max = value;
            }
            obj[F("max")] = max;
        }
        #endif /*ENABLE_HISTORY_YIELD_PER_DAY*/

        bool apiInfo(JsonObject jsonIn, JsonObject jsonOut, const char *clientIP) {
            if(jsonIn.containsKey(F("auth"))) {
                if(String(jsonIn[F("auth")]) == String(mConfig->sys.adminPwd)) {
                    jsonOut[F("token")] = mApp->unlock(clientIP, false);
                    jsonIn[F("token")] = jsonOut[F("token")];
                } else {
                    jsonOut[F("error")] = F("ERR_AUTH");
                    return false;
                }
                if(!jsonIn.containsKey(F("cmd")))
                    return true;
            }

            if(isProtected(jsonIn, jsonOut, clientIP))
                return false;

            String cmd = jsonIn[F("cmd")];
            if(String("get_networks") == cmd)
                jsonOut[F("scan_ready")] = mApp->getAvailNetworks(jsonOut);
            else if(String("get_wifi_state") == cmd) {
                jsonOut[F("connected")] = mApp->isNetworkConnected([jsonOut](String ip) {
                    jsonOut[F("ip")] = ip;
                });
            } else if(String("get_dashboard") == cmd)
                getDashboard(jsonOut, clientIP);

            return true;
        }

        bool apiCtrl(JsonObject jsonIn, JsonObject jsonOut, const char *clientIP) {
            if(jsonIn.containsKey(F("auth"))) {
                if(String(jsonIn[F("auth")]) == String(mConfig->sys.adminPwd)) {
                    jsonOut[F("token")] = mApp->unlock(clientIP, false);
                    jsonIn[F("token")] = jsonOut[F("token")];
                } else {
                    jsonOut[F("error")] = F("ERR_AUTH");
                    return false;
                }
                if(!jsonIn.containsKey(F("cmd")))
                    return true;
            }

            if(isProtected(jsonIn, jsonOut, clientIP))
                return false;

            Inverter *iv;
            bool accepted = true;
            if(jsonIn.containsKey(F("id"))) {
                iv = mSys->findInverterById(jsonIn[F("id")]);
                if(NULL == iv) {
                    jsonOut[F("error")] = F("ERR_INDEX");
                    return false;
                }
                jsonOut[F("id")] = jsonIn[F("id")];
            }

            String cmd = jsonIn[F("cmd")];
            if(String("scan_networks") == cmd)
                mApp->scanNetworks();
            else if(String("disable_ap") == cmd)
                mApp->disableAP(jsonIn[F("delay")]);
            else if(String("restart_ahoy") == cmd)
                mApp->setRebootFlag();

            else if(String("power") == cmd)
                accepted = iv->setDevControlRequest((jsonIn[F("val")] == 1) ? TurnOn : TurnOff);
            else if(String("restart") == cmd)
                accepted = iv->setDevControlRequest(Restart);
            else if(cmd.startsWith("limit_")) {
                iv->powerLimit[0] = static_cast<uint16_t>(jsonIn["val"].as<float>() * 10.0);
                if(String("limit_persistent_relative") == cmd)
                    iv->powerLimit[1] = RelativPersistent;
                else if(String("limit_persistent_absolute") == cmd)
                    iv->powerLimit[1] = AbsolutPersistent;
                else if(String("limit_nonpersistent_relative") == cmd)
                    iv->powerLimit[1] = RelativNonPersistent;
                else if(String("limit_nonpersistent_absolute") == cmd)
                    iv->powerLimit[1] = AbsolutNonPersistent;

                accepted = iv->setDevControlRequest(ActivePowerContr);
            } else if(String("dev") == cmd) {
                DPRINTLN(DBG_INFO, F("dev cmd"));
                iv->setDevCommand(jsonIn[F("val")].as<int>());
            } else if(String("cmt_search") == cmd) {
                if(!mApp->cmtSearch(jsonIn[F("id")], jsonIn[F("to_ch")])) {
                    jsonOut[F("error")] = F("ERR_INVERTER_NOT_FOUND");
                    return false;
                }
            } else {
                jsonOut[F("error")] = F("ERR_UNKNOWN_CMD");
                return false;
            }

            if(!accepted) {
                jsonOut[F("error")] = F("ERR_LIMIT_NOT_ACCEPT");
                return false;
            }

            return true;
        }

        bool apiSetup(JsonObject jsonIn, JsonObject jsonOut, const char *clientIP) {
            if(isProtected(jsonIn, jsonOut, clientIP))
                return false;
            String cmd = jsonIn[F("cmd")];
            if(String("get_config") == cmd)
                mApp->getConfiguration(jsonOut);
            else if(String("set_config") == cmd)
                mApp->setConfiguration(jsonIn);
            else if(String("clear_config") == cmd)
                mApp->eraseSettings();
            else if(String("set_time") == cmd)
                mApp->setTimestamp(jsonIn[F("val")]);
            else if(String("sync_ntp") == cmd)
                mApp->setTimestamp(0); // 0: update ntp flag
            else if(String("serial_utc_offset") == cmd)
                mTimezoneOffset = jsonIn[F("val")];
            else if(String("discovery_cfg") == cmd)
                mApp->setMqttDiscoveryFlag(); // for homeassistant
            else if(String("save_wifi") == cmd) {
                mApp->setWifiCredentials(jsonIn);
            } else {
                jsonOut[F("error")] = F("ERR_UNKNOWN_CMD");
                return false;
            }

            return true;
        }

        bool isProtected(JsonObject jsonIn, JsonObject jsonOut, const char *clientIP) {
            if(mConfig->sys.adminPwd[0] != '\0') { // check if admin password is set
                if(strncmp("*", clientIP, 1) != 0) { // no call from MqTT
                    const char* token = nullptr;
                    if(jsonIn.containsKey(F("token")))
                        token = jsonIn["token"];

                    if(!mApp->isProtected(clientIP, token, false))
                        return false;

                    jsonOut[F("error")] = F("ERR_PROTECTED");
                    return true;
                }
            }

            return false;
        }

    private:
        constexpr static uint8_t acList[] = {FLD_UAC, FLD_IAC, FLD_PAC, FLD_F, FLD_PF, FLD_T, FLD_YT,
            FLD_YD, FLD_PDC, FLD_EFF, FLD_Q, FLD_MP, FLD_MT};
        constexpr static uint8_t acListHmt[] = {FLD_UAC_1N, FLD_IAC_1, FLD_PAC, FLD_F, FLD_PF, FLD_T,
            FLD_YT, FLD_YD, FLD_PDC, FLD_EFF, FLD_Q, FLD_MP, FLD_MT};
        constexpr static uint8_t dcList[] = {FLD_UDC, FLD_IDC, FLD_PDC, FLD_YD, FLD_YT, FLD_IRR, FLD_MP};

    private:
        IApp *mApp = nullptr;
        HMSYSTEM *mSys = nullptr;
        AsyncWebServer *mSrv = nullptr;
        Settings::Config *mConfig = nullptr;

        uint32_t mTimezoneOffset = 0;
        uint32_t mHeapFree = 0, mHeapFreeBlk = 0;
        uint8_t mHeapFrag = 0;
        uint8_t *mTmpBuf = nullptr;
        uint32_t mTmpSize = 0;
};

#endif /*__WEB_API_H__*/
