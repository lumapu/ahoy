//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __WEB_H__
#define __WEB_H__

#include <vector>
#include <algorithm>

#include "../core/Component.hpp"

#include "../utils/DebugPrint.hpp"
#ifdef ESP32
#include "Update.h"
#endif
#include "../appInterface.h"
#include "../hm/HmSystem.hpp"
#include "../utils/helper.h"
#include "ESPAsyncWebServer.h"

#include "html/h/api_js.h"
#include "html/h/colorBright_css.h"
#include "html/h/colorDark_css.h"
#include "html/h/favicon_ico.h"
#include "html/h/grid_info_json.h"
#include "html/h/index_html.h"
#include "html/h/login_html.h"
#include "html/h/serial_html.h"
#include "html/h/setup_html.h"
#include "html/h/style_css.h"
#include "html/h/system_html.h"
#include "html/h/update_html.h"
#include "html/h/visualization_html.h"
#include "html/h/about_html.h"
#include "html/h/wizard_html.h"
#if defined(ENABLE_HISTORY)
    #include "html/h/history_html.h"
#endif
#if defined(PLUGIN_ZEROEXPORT)
    #include "html/h/zeroexport_html.h"
    #include "../plugins/zeroExport/ZeroExport.hpp"
#endif
#if defined(PLUGIN_POWERMETER)
    #include "html/h/powermeter_html.h"
    #include "../plugins/powermeter/Powermeter.hpp"
#endif
#if defined(PLUGIN_CONSUMER)
    #include "html/h/consumer_html.h"
    #include "../plugins/consumer/Consumer.hpp"
#endif
#if defined(PLUGIN_BATTERY)
    #include "html/h/battery_html.h"
    #include "../plugins/battery/Battery.hpp"
#endif

//#define WEB_SERIAL_BUF_SIZE 2048
#define WEB_SERIAL_BUF_SIZE 3072

const char* const pinArgNames[] = {
    "pinCs", "pinCe", "pinIrq", "pinSclk", "pinMosi", "pinMiso", "pinLed0",
    "pinLed1", "pinLed2", "pinLedHighActive", "pinLedLum", "pinCmtSclk",
    "pinSdio", "pinCsb", "pinFcsb", "pinGpio3"
    #if defined (ETHERNET)
    , "ethCs", "ethSclk", "ethMiso", "ethMosi", "ethIrq", "ethRst"
    #endif
};

#if !defined(ESP32)
    #if !defined(vSemaphoreDelete)
        #define vSemaphoreDelete(a)
        #define xSemaphoreTake(a, b) { while(a) { yield(); } a = true; }
        #define xSemaphoreGive(a) { a = false; }
    #endif
#endif

class Web : public Component {
    private: /* types */
        enum class WebsocketType {
            Console,
            Live,
            History,
            ZeroExport,
            Powermeter,
            Consumer,
            Battery
        };

   public:
        Web(IApp *app, HmSystem *sys)
            : Component("Web")
            , mApp {app}
            , mSys {sys}
            , mWeb(80)
            , ws {"/ws"}
            #if defined (FEATURE_WEBSERIAL)
            , wsLogMillis {0}
            #endif
            #if defined(PLUGIN_ZEROEXPORT)
            , ze {nullptr}
            #endif
        {
            #if defined(ESP32)
                this->logMutex = xSemaphoreCreateBinaryStatic(&logMutexBuffer);
                xSemaphoreGive(this->logMutex);
                this->wsMutex = xSemaphoreCreateBinaryStatic(&wsMutexBuffer);
                xSemaphoreGive(this->wsMutex);
            #else
                this->logMutex = false;
                this->wsMutex = false;
            #endif
        }

        void setup(Settings::Config *config
            #if defined(PLUGIN_ZEROEXPORT)
            , ZeroExport* ze
            #endif
            #if defined(PLUGIN_POWERMETER)
            , Powermeter* pm
            #endif
            #if defined(PLUGIN_CONSUMER)
            , Consumer* con
            #endif
            #if defined(PLUGIN_BATTERY)
            , Battery* bat
            #endif
        ) {
            mConfig   = config;
            #if defined(PLUGIN_ZEROEXPORT)
            this->ze = ze;
            #endif
            #if defined(PLUGIN_POWERMETER)
            this->pm = pm;
            #endif
            #if defined(PLUGIN_CONSUMER)
            this->con = con;
            #endif
            #if defined(PLUGIN_BATTERY)
            this->bat = bat;
            #endif

            Log.verbose(DebugPrint::Function::Web, "app::setup-on");
            mWeb.on("/",               HTTP_GET,  [this](AsyncWebServerRequest* request) { onIndex(request, true); });
            mWeb.on("/index",          HTTP_GET,  [this](AsyncWebServerRequest* request) { onIndex(request, false); });
            mWeb.on("/health-check",   HTTP_HEAD, [](AsyncWebServerRequest* request) { request->send(200); });
            mWeb.on("/login",          HTTP_ANY,  [this](AsyncWebServerRequest* request) { onLogin(request); });
            mWeb.on("/logout",         HTTP_GET,  [this](AsyncWebServerRequest* request) { onLogout(request); });
            mWeb.on("/colors.css",     HTTP_GET,  [this](AsyncWebServerRequest* request) { onColor(request); });
            mWeb.on("/style.css",      HTTP_GET,  [this](AsyncWebServerRequest* request) { onCss(request); });
            mWeb.on("/api.js",         HTTP_GET,  [this](AsyncWebServerRequest* request) { onApiJs(request); });
            mWeb.on("/grid_info.json", HTTP_GET,  [this](AsyncWebServerRequest* request) { onGridInfoJson(request); });
            mWeb.on("/favicon.ico",    HTTP_GET,  [this](AsyncWebServerRequest* request) { onFavicon(request); });
            mWeb.onNotFound(                      [this](AsyncWebServerRequest* request) { showNotFound(request); });
            mWeb.on("/reboot",         HTTP_ANY,  [this](AsyncWebServerRequest* request) { onReboot(request); });
            mWeb.on("/system",         HTTP_ANY,  [this](AsyncWebServerRequest* request) { onSystem(request); });

            mWeb.on("/setup",          HTTP_GET,  [this](AsyncWebServerRequest* request) { onSetup(request); });
            mWeb.on("/wizard",         HTTP_GET,  [this](AsyncWebServerRequest* request) { onWizard(request); });
            mWeb.on("/generate_204",   HTTP_GET,  [this](AsyncWebServerRequest* request) { onWizard(request); }); // Android captive portal

            mWeb.on("/live",           HTTP_ANY,  [this](AsyncWebServerRequest* request) { onLive(request); });
            #if defined(ENABLE_HISTORY)
            mWeb.on("/history",        HTTP_ANY,  [this](AsyncWebServerRequest* request) { onHistory(request); });
            #endif
            #if defined(PLUGIN_ZEROEXPORT)
            mWeb.on("/zeroexport",     HTTP_ANY,  [this](AsyncWebServerRequest* request) { onZeroExport(request); });
            #endif
            #if defined(PLUGIN_POWERMETER)
            mWeb.on("/powermeter",     HTTP_ANY,  [this](AsyncWebServerRequest* request) { onPowermeter(request); });
            #endif
            #if defined(PLUGIN_CONSUMER)
            mWeb.on("/consumer",       HTTP_ANY,  [this](AsyncWebServerRequest* request) { onConsumer(request); });
            #endif
            #if defined(PLUGIN_BATTERY)
            mWeb.on("/battery",        HTTP_ANY,  [this](AsyncWebServerRequest* request) { onBattery(request); });
            #endif
        #ifdef ENABLE_PROMETHEUS_EP
            mWeb.on("/metrics",        HTTP_ANY,  [this](AsyncWebServerRequest* request) { showMetrics(request); });
        #endif

            mWeb.on("/update", HTTP_GET, [this](AsyncWebServerRequest *request) { onUpdate(request); });
            mWeb.on("/do_update", HTTP_POST,
                [this](AsyncWebServerRequest *request) { doUpdate(request); },
                [this](AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final) { doUpdateBody(filename, index, data, len, final); }
            );

            mWeb.on("/upload", HTTP_POST,
                [this](AsyncWebServerRequest *request) { doUpload(request); },
                [this](AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final) { doUploadBody(filename, index, data, len, final); }
            );

            mWeb.on("/serial", HTTP_GET, [this](AsyncWebServerRequest *request) { onSerial(request); });
            mWeb.on("/about", HTTP_GET, [this](AsyncWebServerRequest *request) { onAbout(request); });
            mWeb.on("/debug", HTTP_GET, [this](AsyncWebServerRequest *request) { onDebug(request); });

            this->ws.onEvent([this](AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type, void *arg, uint8_t *data, size_t len) {
                //if (type == WS_EVT_CONNECT) {
                //} else
                if (type == WS_EVT_DISCONNECT) {
                    Log.debug(DebugPrint::Function::Web, "Client disconnected");
                    uint32_t idToDelete = client->id();
                    webSocket.erase(
                        std::remove_if(webSocket.begin(), webSocket.end(), [idToDelete](const auto& pair) {
                            return pair.second == idToDelete;
                        }),
                        webSocket.end()
                    );
                } else if (type == WS_EVT_DATA) {
                    DynamicJsonDocument json(50);
                    DeserializationError error = deserializeJson(json, data, len);
                    if (!error) {
                        uint32_t clientId = client->id();
                        std::string_view wsType = json["type"].as<std::string_view>();
                        if (wsType == "console") {
                            #if defined (FEATURE_WEBSERIAL)
                            if (std::none_of(webSocket.begin(), webSocket.end(), [clientId](const auto& pair) { return pair.second == clientId; })) {
                                webSocket.emplace_back(WebsocketType::Console, clientId);
                            }
                            #endif
                        } else if (wsType == "live") {
                            if (std::none_of(webSocket.begin(), webSocket.end(), [clientId](const auto& pair) { return pair.second == clientId; })) {
                                webSocket.emplace_back(WebsocketType::Live, clientId);
                                mSys->loopThroughInverters([this](Inverter* iv) {
                                    payloadEvent(RealTimeRunData_Debug, iv);
                                });
                            }
                        } else if(wsType == "reboot") {
                            this->ws.closeAll();
                            mApp->setRebootFlag();
                        }

                        #if defined(ENABLE_HISTORY)
                        else if (wsType == "history") {
                            if (std::none_of(webSocket.begin(), webSocket.end(), [clientId](const auto& pair) { return pair.second == clientId; })) {
                                webSocket.emplace_back(WebsocketType::History, clientId);
                                historyEvent(HistoryData::StorageType::PowerDay);
                            }
                        }
                        #endif
                        #if defined(PLUGIN_ZEROEXPORT)
                        else if(wsType == "ze") {
                            if (std::none_of(webSocket.begin(), webSocket.end(), [clientId](const auto& pair) { return pair.second == clientId; })) {
                                webSocket.emplace_back(WebsocketType::ZeroExport, clientId);
                                payloadEvent(RealTimeRunData_Debug, mSys->findInverterById(0));
                            }
                        }
                        #endif
                        #if defined(PLUGIN_POWERMETER)
                        else if(wsType == "pm") {
                            if (std::none_of(webSocket.begin(), webSocket.end(), [clientId](const auto& pair) { return pair.second == clientId; })) {
                                webSocket.emplace_back(WebsocketType::Powermeter, clientId);
                                payloadEventPowermeter();
                            }
                        }
                        #endif
                        #if defined(PLUGIN_CONSUMER)
                        else if(wsType == "con") {
                            if (std::none_of(webSocket.begin(), webSocket.end(), [clientId](const auto& pair) { return pair.second == clientId; })) {
                                webSocket.emplace_back(WebsocketType::Consumer, clientId);
                                payloadEventConsumer();
                            }
                        } else if(wsType == "con_act") {
                            ConsumerCfg* cfg = this->con->findCfgById(json[F("id")].as<uint8_t>());
                            if(nullptr != cfg) {
                                cfg->sollwertTsp = millis();
                                cfg->sollwertValue = json[F("val")].as<uint8_t>();
                            }
                        }
                        #endif
                        #if defined(PLUGIN_BATTERY)
                        else if(wsType == "bat") {
                            if (std::none_of(webSocket.begin(), webSocket.end(), [clientId](const auto& pair) { return pair.second == clientId; })) {
                                webSocket.emplace_back(WebsocketType::Battery, clientId);
                                payloadEventBattery();
                            }
                        }
                        #endif
                    }
                }
            });

            mWeb.addHandler(&this->ws);
            mWeb.begin();

            this->ws.textAll(F("online"));

            mUploadFail = false;
        }

        void debugLogCallback(DebugPrint::Level level, uint64_t timestamp, const char* msg) {
            #if defined (FEATURE_WEBSERIAL)
            if (std::none_of(webSocket.begin(), webSocket.end(), [](const auto& pair) { return pair.first == WebsocketType::Console; }))
                return;

            this->wsLogMillis = millis();

            xSemaphoreTake(this->logMutex, portMAX_DELAY);
            if(this->wsLog.memoryUsage() > 1700)
                sendLogJson();

            JsonObject it = this->wsLog.createNestedObject();
            it[F("ts")] = timestamp;
            it[F("level")] = Log.levelToString(level);
            it[F("msg")] = String(msg);
            xSemaphoreGive(this->logMutex);
            #endif
        }

        #if defined (FEATURE_WEBSERIAL)
        void sendLogJson() {
            this->wsLogMillis = 0;
            String json;
            serializeJson(this->wsLog, json);
            for (const auto& [type, clientId] : this->webSocket) {
                if(WebsocketType::Console == type)
                    this->ws.text(clientId, json);
            }
            this->wsLog.clear();
        }
        #endif

        void loop() {
            ws.cleanupClients();
            #if defined (FEATURE_WEBSERIAL)
            if(!this->wsLog.isNull()) {
                if((this->wsLogMillis) && ((millis() - this->wsLogMillis) > 200)) {
                    xSemaphoreTake(this->logMutex, portMAX_DELAY);
                    sendLogJson();
                    xSemaphoreGive(this->logMutex);
                }
            }
            #endif
        }

        AsyncWebServer *getWebSrvPtr(void) {
            return &mWeb;
        }

        void payloadEvent(uint8_t cmd, Inverter *iv) {
            if(nullptr == iv)
                return;

            for (const auto& [type, clientId] : this->webSocket) {
                if(WebsocketType::Live == type)
                    payloadEventLive(cmd, iv);

                #if defined(PLUGIN_ZEROEXPORT)
                else if(WebsocketType::ZeroExport == type)
                    payloadEventZeroExport();
                #endif
            }
        }

        #if defined(PLUGIN_ZEROEXPORT)
        void payloadEventZeroExport() {
            xSemaphoreTake(this->wsMutex, portMAX_DELAY);
            this->wsJson.clear();

            JsonArray grpArr = (this->wsJson).createNestedArray(F("groups"));

            this->ze->loopThroughGroups([grpArr](ZeroExportGroup* grp) {
                JsonObject grpObj = grpArr.createNestedObject();
                grpObj[F("id")] = grp->id;
                grpObj[F("sleep")] = grp->sleep;
                grpObj[F("RegelabweichungSum")] = grp->RegelabweichungSum;
                grpObj[F("RegelabweichungL1")] = grp->RegelabweichungL1;
                grpObj[F("RegelabweichungL2")] = grp->RegelabweichungL2;
                grpObj[F("RegelabweichungL3")] = grp->RegelabweichungL3;
                grpObj[F("powerSum")] = grp->powerSum;
                grpObj[F("powerL1")] = grp->powerL1;
                grpObj[F("powerL2")] = grp->powerL2;
                grpObj[F("powerL3")] = grp->powerL3;
//                grpObj[F("battSwitch")] = grp->battSwitch;

                JsonArray ivArr = grpObj.createNestedArray(F("inverters"));
                grp->loopThroughInverters([ivArr](ZeroExportGroupInverter *iv) {
                    JsonObject ivObj = ivArr.createNestedObject();
                    ivObj[F("limit")] = iv->limit;

                    return true;
                });

                return true;
            });

            String json;
            serializeJson(this->wsJson, json);
            for (const auto& [type, clientId] : this->webSocket) {
                if(WebsocketType::ZeroExport == type)
                    this->ws.text(clientId, json);
            }
            xSemaphoreGive(this->wsMutex);
        }
        #endif

        #if defined(PLUGIN_POWERMETER)
        void payloadEventPowermeter() {
            if (std::none_of(webSocket.begin(), webSocket.end(), [](const auto& pair) { return pair.first == WebsocketType::Powermeter; }))
                return;

            xSemaphoreTake(this->wsMutex, portMAX_DELAY);
            this->wsJson.clear();

            JsonArray cfgArr = (this->wsJson).createNestedArray(F("cfgs"));

            this->pm->loopThroughCfgs([cfgArr](PowermeterCfg* cfg) {
                JsonObject cfgObj = cfgArr.createNestedObject();
                cfgObj[F("id")] = cfg->id;
                cfgObj[F("powerSum")] = cfg->powerSum;
                cfgObj[F("powerL1")] = cfg->powerL1;
                cfgObj[F("powerL2")] = cfg->powerL2;
                cfgObj[F("powerL3")] = cfg->powerL3;
                cfgObj[F("consum")] = cfg->consum;
                cfgObj[F("deliver")] = cfg->deliver;

                return true;
            });

            String json;
            serializeJson(this->wsJson, json);
            for (const auto& [type, clientId] : this->webSocket) {
                if(WebsocketType::Powermeter == type)
                    this->ws.text(clientId, json);
            }
            xSemaphoreGive(this->wsMutex);
        }
        #endif

        #if defined(PLUGIN_CONSUMER)
        void payloadEventConsumer() {
            if (std::none_of(webSocket.begin(), webSocket.end(), [](const auto& pair) { return pair.first == WebsocketType::Consumer; }))
                return;

            xSemaphoreTake(this->wsMutex, portMAX_DELAY);
            this->wsJson.clear();

            JsonArray cfgArr = (this->wsJson).createNestedArray(F("cfgs"));

            this->con->loopThroughCfgs([cfgArr](ConsumerCfg* cfg) {
                JsonObject cfgObj = cfgArr.createNestedObject();
                cfgObj[F("id")] = cfg->id;
                cfgObj[F("sollwertValue")] = cfg->sollwertValue;
                cfgObj[F("istwertValue")] = cfg->istwertValue;
                cfgObj[F("power")] = cfg->power;

                return true;
            });

            String json;
            serializeJson(this->wsJson, json);
            for (const auto& [type, clientId] : this->webSocket) {
                if(WebsocketType::Consumer == type)
                    this->ws.text(clientId, json);
            }
            xSemaphoreGive(this->wsMutex);
        }
        #endif

        #if defined(PLUGIN_BATTERY)
        void payloadEventBattery() {
            if (std::none_of(webSocket.begin(), webSocket.end(), [](const auto& pair) { return pair.first == WebsocketType::Battery; }))
                return;

            xSemaphoreTake(this->wsMutex, portMAX_DELAY);
            this->wsJson.clear();

            JsonArray cfgArr = (this->wsJson).createNestedArray(F("cfgs"));

            this->bat->loopThroughCfgs([cfgArr](BatteryCfg* cfg) {
                JsonObject cfgObj = cfgArr.createNestedObject();
                cfgObj[F("id")] = cfg->id;
                cfgObj[F("state")] = cfg->state;
                cfgObj[F("mainSwitch")] = cfg->mainSwitch;
                cfgObj[F("SoC")] = cfg->SoC;
                cfgObj[F("U")] = cfg->U;
                cfgObj[F("P")] = cfg->P;

                return true;
            });

            String json;
            serializeJson(this->wsJson, json);
            for (const auto& [type, clientId] : this->webSocket) {
                if(WebsocketType::Battery == type)
                    this->ws.text(clientId, json);
            }
            xSemaphoreGive(this->wsMutex);
        }
        #endif

        void payloadEventLive(uint8_t cmd, Inverter *iv) {
            xSemaphoreTake(this->wsMutex, portMAX_DELAY);
            this->wsJson.clear();

            record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
            (this->wsJson)[F("id")]               = iv->getIndex();
            (this->wsJson)[F("status")]           = (uint8_t)iv->getStatus();
            (this->wsJson)[F("power_limit_read")] = ah::round1(iv->getChannelFieldValue(CH0, FLD_ACT_ACTIVE_PWR_LIMIT, iv->getRecordStruct(SystemConfigPara)));
            (this->wsJson)[F("power_limit_ack")]  = iv->powerLimitAck;
            (this->wsJson)[F("ts_last_success")]  = rec->ts;
            (this->wsJson)[F("alarm_cnt")]        = iv->alarmCnt;
            (this->wsJson)[F("rssi")]             = iv->getRssi();
            (this->wsJson)[F("ts_max_ac_pwr")]    = iv->tsMaxAcPower;
            (this->wsJson)[F("ts_max_temp")]      = iv->tsMaxTemperature;

            if(0 == iv->getIndex()) {
                (this->wsJson)[F("ts_total_max_ac_pwr")] = mApp->getTotalMaxPower().first;
                (this->wsJson)[F("total_max_ac_pwr")] = mApp->getTotalMaxPower().second;
            }

            JsonArray ch = (this->wsJson).createNestedArray("ch");

            // AC
            uint8_t pos;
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
                JsonArray cur = ch.createNestedArray();
                for (uint8_t fld = 0; fld < sizeof(dcList); fld++) {
                    pos = (iv->getPosByChFld((j+1), dcList[fld], rec));
                    cur[fld] = (0xff != pos) ? ah::round3(iv->getValue(pos, rec)) : 0.0;
                }
            }

            String json;
            serializeJson(this->wsJson, json);
            for (const auto& [type, clientId] : this->webSocket) {
                if(WebsocketType::Live == type)
                    this->ws.text(clientId, json);
            }
            xSemaphoreGive(this->wsMutex);
        }

        #if defined(ENABLE_HISTORY)
        void historyEvent(HistoryData::StorageType type) {
            if (std::none_of(webSocket.begin(), webSocket.end(), [](const auto& pair) { return pair.first == WebsocketType::History; }))
                return;

            xSemaphoreTake(this->wsMutex, portMAX_DELAY);
            this->wsJson.clear();

            switch(type) {
                default:
                    [[fallthrough]];
                case HistoryData::StorageType::PowerDay:
                    (this->wsJson)[F("type")] = "power_day";
                    break;
            }
            (this->wsJson)[F("refresh")] = mApp->getHistoryPeriod(static_cast<uint8_t>(type));

            JsonArray data = (this->wsJson).createNestedArray("value");
            mApp->getValues(static_cast<uint8_t>(type), data);
            (this->wsJson)[F("lastValueTs")] = mApp->getHistoryLastValueTs(static_cast<uint8_t>(type));

            double yield = 0;
            mSys->loopThroughInverters([&yield](Inverter* iv) {
                record_t* rec = iv->getRecordStruct(RealTimeRunData_Debug);
                yield += iv->getChannelFieldValue(CH0, FLD_YD, rec);
            });
            (this->wsJson)[F("yld")] = ah::round2(yield);

            String json;
            serializeJson(this->wsJson, json);
            for (const auto& [type, clientId] : this->webSocket) {
                if(WebsocketType::History == type)
                    this->ws.text(clientId, json);
            }
            xSemaphoreGive(this->wsMutex);
        }
        #endif

        void doUpdateBody(String filename, size_t index, uint8_t *data, size_t len, bool final) {
            if (!index) {
                Log.info("Update Start: %s", filename.c_str());
                #ifndef ESP32
                Update.runAsync(true);
                #endif
                if (!Update.begin((ESP.getFreeSketchSpace() - 0x1000) & 0xFFFFF000)) {
                    Update.printError(Serial);
                }
            }
            if (!Update.hasError()) {
                if (Update.write(data, len) != len)
                    Update.printError(Serial);
            }
            if (final) {
                if (Update.end(true))
                    Log.info("Update Success: %uB\n", index + len);
                else
                    Update.printError(Serial);
            }
        }

        void doUploadBody(String filename, size_t index, uint8_t *data, size_t len, bool final) {
            if (!index) {
                mUploadFail = false;
                mUploadFp = LittleFS.open("/tmp.json", "w");
                if (!mUploadFp) {
                    Log.error("can't open file!");
                    mUploadFail = true;
                    mUploadFp.close();
                    return;
                }
            }
            mUploadFp.write(data, len);
            if (final) {
                mUploadFp.close();
                char pwd[SettingWifi::MaxPasswordLength];
                strncpy(pwd, mConfig->wifi.stationPwd, SettingSystem::MaxPasswordLength); // backup WiFi PWD
                if (!mApp->readSettings("/tmp.json")) {
                    mUploadFail = true;
                    Log.error("upload JSON error!");
                } else {
                    LittleFS.remove("/tmp.json");
                    strncpy(mConfig->wifi.stationPwd, pwd, SettingWifi::MaxPasswordLength); // restore WiFi PWD
                    mApp->saveSettings(true);
                }
                if (!mUploadFail)
                    Log.info("upload finished!");
            }
        }

    private:
        bool checkProtection(AsyncWebServerRequest *request) {
            if(mApp->isProtected(request->client()->remoteIP().toString().c_str(), "", true)) {
                if ((mConfig->sys.protectionMask & SettingSystem::ProtectionMaskIndex) != SettingSystem::ProtectionMaskIndex) {
                    request->redirect(F("/index"));
                    return true;
                } else if ((mConfig->sys.protectionMask & SettingSystem::ProtectionMaskLive) != SettingSystem::ProtectionMaskLive) {
                    request->redirect(F("/live"));
                    return true;
                } else if ((mConfig->sys.protectionMask & SettingSystem::ProtectionMaskHistory) != SettingSystem::ProtectionMaskHistory) {
                    request->redirect(F("/history"));
                    return true;
                } else if ((mConfig->sys.protectionMask & SettingSystem::ProtectionMaskSerial) != SettingSystem::ProtectionMaskSerial) {
                    request->redirect(F("/serial"));
                    return true;
                } else if ((mConfig->sys.protectionMask & SettingSystem::ProtectionMaskSystem) != SettingSystem::ProtectionMaskSystem) {
                    request->redirect(F("/system"));
                    return true;
                } else {
                    request->redirect(F("/login"));
                    return true;
                }
            }

            return false;
        }

        void getPage(AsyncWebServerRequest *request, uint16_t mask, const uint8_t *zippedHtml, uint32_t len) {
            if (CHECK_MASK(mConfig->sys.protectionMask, mask))
                if(checkProtection(request))
                    return;

            AsyncWebServerResponse *response = beginResponse(request, 200, F("text/html; charset=UTF-8"), zippedHtml, len);
            response->addHeader(F("Content-Encoding"), "gzip");
            response->addHeader(F("content-type"), "text/html; charset=UTF-8");
            if(request->hasParam("v"))
                response->addHeader(F("Cache-Control"), F("max-age=604800"));
            request->send(response);
        }

        void onUpdate(AsyncWebServerRequest *request) {
            getPage(request, SettingSystem::ProtectionMaskUpdate, update_html, update_html_len);
        }

        void doUpdate(AsyncWebServerRequest *request) {
            String txt;
            if (!Update.hasError())
                txt = "success";
            else
                txt = "failed";

            AsyncWebServerResponse *response = request->beginResponse(200, F("text/plain"), txt);
            response->addHeader("Connection", "close");
            request->send(response);
        }

        void doUpload(AsyncWebServerRequest *request) {
            String txt;
            if (!mUploadFail)
                txt = "success";
            else
                txt = "failed";

            AsyncWebServerResponse *response = request->beginResponse(200, F("text/plain"), txt);
            response->addHeader("Connection", "close");
            request->send(response);
        }

        void onIndex(AsyncWebServerRequest *request, bool checkAp = true) {
            if(!mApp->isNetworkConnected([](String ip) {}) && checkAp) {
                onWizard(request);
                return;
            }
            getPage(request, SettingSystem::ProtectionMaskIndex, index_html, index_html_len);
        }

        void onLogin(AsyncWebServerRequest *request) {
            Log.verbose(DebugPrint::Function::Web, "onLogin");

            if (request->args() > 0) {
                if (mConfig->sys.adminPwd.compare(request->arg("pwd").c_str()) == 0) {
                    mApp->unlock(request->client()->remoteIP().toString().c_str(), true);
                    request->redirect("/index");
                    return;
                }
            }

            AsyncWebServerResponse *response = beginResponse(request, 200, F("text/html; charset=UTF-8"), login_html, login_html_len);
            response->addHeader(F("Content-Encoding"), "gzip");
            request->send(response);
        }

        void onLogout(AsyncWebServerRequest *request) {
            Log.verbose(DebugPrint::Function::Web, "onLogout");

            checkProtection(request);
            mApp->lock(true);

            AsyncWebServerResponse *response = beginResponse(request, 200, F("text/html; charset=UTF-8"), visualization_html, visualization_html_len);
            response->addHeader(F("Content-Encoding"), "gzip");
            request->send(response);
        }

        void onColor(AsyncWebServerRequest *request) {
            Log.verbose(DebugPrint::Function::Web, "onColor");
            AsyncWebServerResponse *response;
            if (mConfig->sys.darkMode)
                response = beginResponse(request, 200, F("text/css"), colorDark_css, colorDark_css_len);
            else
                response = beginResponse(request, 200, F("text/css"), colorBright_css, colorBright_css_len);
            response->addHeader(F("Content-Encoding"), "gzip");
            /*response->addHeader(F("Accept-Ranges"), "bytes");
            response->addHeader(F("Cache-Control"), F("public, max-age=604800"));
            response->addHeader(F("etag"), (mConfig->sys.darkMode ? colorDark_css_sha256 : colorBright_css_sha256));*/
            if(request->hasParam("v")) {
                response->addHeader(F("Cache-Control"), F("max-age=604800"));
            }
            request->send(response);

            /*for(int i = 0; i < request->headers(); i++)
                DPRINTLN(DBG_INFO, request->header(i));

            if(request->hasHeader(F("If-None-Match"))) {
                //request->getHeader(F("If-None-Match"))
            }*/
        }

        void onCss(AsyncWebServerRequest *request) {
            Log.verbose(DebugPrint::Function::Web, "onCss");
            AsyncWebServerResponse *response = beginResponse(request, 200, F("text/css"), style_css, style_css_len);
            response->addHeader(F("Content-Encoding"), "gzip");
            if(request->hasParam("v")) {
                response->addHeader(F("Cache-Control"), F("max-age=604800"));
            }
            request->send(response);
        }

        void onApiJs(AsyncWebServerRequest *request) {
            Log.verbose(DebugPrint::Function::Web, "onApiJs");

            AsyncWebServerResponse *response = beginResponse(request, 200, F("text/javascript"), api_js, api_js_len);
            response->addHeader(F("Content-Encoding"), "gzip");
            if(request->hasParam("v"))
                response->addHeader(F("Cache-Control"), F("max-age=604800"));
            request->send(response);
        }

        void onGridInfoJson(AsyncWebServerRequest *request) {
            Log.verbose(DebugPrint::Function::Web, "onGridInfoJson");

            AsyncWebServerResponse *response = beginResponse(request, 200, F("application/json; charset=utf-8"), grid_info_json, grid_info_json_len);
            response->addHeader(F("Content-Encoding"), "gzip");
            if(request->hasParam("v"))
                response->addHeader(F("Cache-Control"), F("max-age=604800"));
            request->send(response);
        }

        void onFavicon(AsyncWebServerRequest *request) {
            static const char favicon_type[] PROGMEM = "image/x-icon";
            AsyncWebServerResponse *response = beginResponse(request, 200, favicon_type, favicon_ico, favicon_ico_len);
            response->addHeader(F("Content-Encoding"), "gzip");
            response->addHeader(F("Cache-Control"), F("max-age=604800"));
            request->send(response);
        }

        void showNotFound(AsyncWebServerRequest *request) {
            checkProtection(request);
            //DBGPRINTLN(request->url());
            request->redirect("/wizard");
        }

        void onReboot(AsyncWebServerRequest *request) {
            mApp->setRebootFlag();
            AsyncWebServerResponse *response = beginResponse(request, 200, F("text/html; charset=UTF-8"), system_html, system_html_len);
            response->addHeader(F("Content-Encoding"), "gzip");
            request->send(response);
        }

        void showHtml(AsyncWebServerRequest *request) {
            checkProtection(request);

            AsyncWebServerResponse *response = beginResponse(request, 200, F("text/html; charset=UTF-8"), system_html, system_html_len);
            response->addHeader(F("Content-Encoding"), "gzip");
            request->send(response);
        }

        void onSetup(AsyncWebServerRequest *request) {
            getPage(request, SettingSystem::ProtectionMaskSetup, setup_html, setup_html_len);
        }

        void onWizard(AsyncWebServerRequest *request) {
            #if defined(ETHERNET)
            if(mConfig->eth.enabled) {
                getPage(request, SettingSystem::ProtectionMaskIndex, index_html, index_html_len);
                return;
            }
            #endif

            AsyncWebServerResponse *response = beginResponse(request, 200, F("text/html; charset=UTF-8"), wizard_html, wizard_html_len);
            response->addHeader(F("Content-Encoding"), "gzip");
            response->addHeader(F("content-type"), "text/html; charset=UTF-8");
            request->send(response);
        }

        void onLive(AsyncWebServerRequest *request) {
            getPage(request, SettingSystem::ProtectionMaskLive, visualization_html, visualization_html_len);
        }

        #if defined(ENABLE_HISTORY)
        void onHistory(AsyncWebServerRequest *request) {
            getPage(request, SettingSystem::ProtectionMaskHistory, history_html, history_html_len);
        }
        #endif

        #if defined(PLUGIN_ZEROEXPORT)
        void onZeroExport(AsyncWebServerRequest *request) {
            getPage(request, SettingSystem::ProtectionMaskLive, zeroexport_html, zeroexport_html_len);
        }
        #endif

        #if defined(PLUGIN_POWERMETER)
        void onPowermeter(AsyncWebServerRequest *request) {
            getPage(request, SettingSystem::ProtectionMaskLive, powermeter_html, powermeter_html_len);
        }
        #endif

        #if defined(PLUGIN_CONSUMER)
        void onConsumer(AsyncWebServerRequest *request) {
            getPage(request, SettingSystem::ProtectionMaskLive, consumer_html, consumer_html_len);
        }
        #endif

        #if defined(PLUGIN_BATTERY)
        void onBattery(AsyncWebServerRequest *request) {
            getPage(request, SettingSystem::ProtectionMaskLive, battery_html, battery_html_len);
        }
        #endif

        void onAbout(AsyncWebServerRequest *request) {
            AsyncWebServerResponse *response = beginResponse(request, 200, F("text/html; charset=UTF-8"), about_html, about_html_len);
            response->addHeader(F("Content-Encoding"), "gzip");
            response->addHeader(F("content-type"), "text/html; charset=UTF-8");
            if(request->hasParam("v")) {
                response->addHeader(F("Cache-Control"), F("max-age=604800"));
            }

            request->send(response);
        }

        int messNum = 0;

        void onDebug(AsyncWebServerRequest *request) {
            //Timer.printSchedulers();
            AsyncWebServerResponse *response = request->beginResponse(200, F("text/html; charset=UTF-8"), "ok");
            /*if(request->hasParam("n")) {
                messNum = request->getParam("n")->value().toInt();
                Timer.resetTickerByName("mess");

                Timer.everySec([this]() {
                    for(int i = 0; i < messNum; i++) {
                        Log.info("Long debug Log-Message to check webserial or stress it ... number #%3d", i);
                        yield();
                    }
                }, "mess");
            }*/
            request->send(response);
        }

        void onSerial(AsyncWebServerRequest *request) {
            getPage(request, SettingSystem::ProtectionMaskSerial, serial_html, serial_html_len);
        }

        void onSystem(AsyncWebServerRequest *request) {
            getPage(request, SettingSystem::ProtectionMaskSystem, system_html, system_html_len);
        }

        AsyncWebServerResponse* beginResponse(AsyncWebServerRequest *request, int code, const String& contentType, const uint8_t * content, size_t len, AwsTemplateProcessor callback=nullptr) {
            #if defined(ESP32)
                return request->beginResponse(code, contentType, content, len);
            #else
                return request->beginResponse_P(code, contentType, content, len);
            #endif
        }


#ifdef ENABLE_PROMETHEUS_EP
        // Note
        // Prometheus exposition format is defined here: https://github.com/prometheus/docs/blob/main/content/docs/instrumenting/exposition_formats.md
        // NOTE: Grouping for fields with channels and totals is currently not working
        // TODO: Handle grouping and sorting for independant from channel number
        // NOTE: Check packetsize for MAX_NUM_INVERTERS. Successfully Tested with 4 Inverters (each with 4 channels)
        const char* metricConstPrefix = "ahoy_solar_";
        const char* metricConstInverterFormat = " {inverter=\"%s\"} %d\n";
        typedef enum {
            metricsStateInverterInfo=0,           metricsStateInverterEnabled=1,        metricsStateInverterAvailable=2,
            metricsStateInverterProducing=3,      metricsStateInverterPowerLimitRead=4, metricsStateInverterPowerLimitAck=5,
            metricsStateInverterMaxPower=6,       metricsStateInverterRxSuccess=7,      metricsStateInverterRxFail=8,
            metricsStateInverterRxFailAnswer=9,   metricsStateInverterFrameCnt=10,      metricsStateInverterTxCnt=11,
            metricsStateInverterRetransmits=12,   metricsStateInverterIvRxCnt=13,       metricsStateInverterIvTxCnt=14,
            metricsStateInverterDtuRxCnt=15,      metricsStateInverterDtuTxCnt=16,
            metricStateRealtimeFieldId=metricsStateInverterDtuTxCnt+1, // ensure that this state follows the last per_inverter state
            metricStateRealtimeInverterId,
            metricsStateAlarmData,
            metricsStateStart,
            metricsStateEnd
        } MetricStep_t;
        MetricStep_t metricsStep = metricsStateInverterInfo;
        typedef struct {
            const char *topic;
            const char *type;
            const char *format;
            const std::function<uint64_t(Inverter<> *iv)> valueFunc;
        } InverterMetric_t;
        InverterMetric_t inverterMetrics[17] = {
            { "info",                 "gauge",   " {name=\"%s\",serial=\"%12llx\"} 1\n", [](Inverter<> *iv)-> uint64_t {return iv->config->serial.u64;} },
            { "is_enabled",           "gauge",   metricConstInverterFormat, [](Inverter<> *iv)-> uint64_t {return iv->config->enabled;} },
            { "is_available",         "gauge",   metricConstInverterFormat, [](Inverter<> *iv)-> uint64_t {return iv->isAvailable();} },
            { "is_producing",         "gauge",   metricConstInverterFormat, [](Inverter<> *iv)-> uint64_t {return iv->isProducing();} },
            { "power_limit_read",     "gauge",   metricConstInverterFormat, [](Inverter<> *iv)-> uint64_t {return iv->actPowerLimit;} },
            { "power_limit_ack",      "gauge",   metricConstInverterFormat, [](Inverter<> *iv)-> uint64_t {return (iv->powerLimitAck)?1:0;} },
            { "max_power",            "gauge",   metricConstInverterFormat, [](Inverter<> *iv)-> uint64_t {return iv->getMaxPower();} },
            { "radio_rx_success",     "counter" ,metricConstInverterFormat, [](Inverter<> *iv)-> uint64_t {return iv->radioStatistics.rxSuccess;} },
            { "radio_rx_fail",        "counter" ,metricConstInverterFormat, [](Inverter<> *iv)-> uint64_t {return iv->radioStatistics.rxFail;} },
            { "radio_rx_fail_answer", "counter" ,metricConstInverterFormat, [](Inverter<> *iv)-> uint64_t {return iv->radioStatistics.rxFailNoAnswer;} },
            { "radio_frame_cnt",      "counter" ,metricConstInverterFormat, [](Inverter<> *iv)-> uint64_t {return iv->radioStatistics.frmCnt;} },
            { "radio_tx_cnt",         "counter" ,metricConstInverterFormat, [](Inverter<> *iv)-> uint64_t {return iv->radioStatistics.txCnt;} },
            { "radio_retransmits",    "counter" ,metricConstInverterFormat, [](Inverter<> *iv)-> uint64_t {return iv->radioStatistics.retransmits;} },
            { "radio_iv_loss_cnt",    "counter" ,metricConstInverterFormat, [](Inverter<> *iv)-> uint64_t {return iv->radioStatistics.ivLoss;} },
            { "radio_iv_sent_cnt",    "counter" ,metricConstInverterFormat, [](Inverter<> *iv)-> uint64_t {return iv->radioStatistics.ivSent;} },
            { "radio_dtu_loss_cnt",   "counter" ,metricConstInverterFormat, [](Inverter<> *iv)-> uint64_t {return iv->radioStatistics.dtuLoss;} },
            { "radio_dtu_sent_cnt",   "counter" ,metricConstInverterFormat, [](Inverter<> *iv)-> uint64_t {return iv->radioStatistics.dtuSent;} }
        };

        void showMetrics(AsyncWebServerRequest *request) {
            DPRINTLN(DBG_VERBOSE, F("web::showMetrics"));
            metricsStep = metricsStateStart;
            AsyncWebServerResponse *response = request->beginChunkedResponse(F("text/plain"),
                                                                             [this](uint8_t *buffer, size_t maxLen, size_t filledLength) -> size_t
            {
                Inverter<> *iv;
                record_t<> *rec;
                String promUnit, promType;
                String metrics;
                char type[60], topic[100], val[25];
                size_t len = 0;
                int alarmChannelId;

                // Perform grouping on metrics according to format specification
                // Each step must return at least one character. Otherwise the processing of AsyncWebServerResponse stops.
                // So several "Info:" blocks are used to keep the transmission going
                switch (metricsStep) {
                    case metricsStateStart: // System Info  : fit to one packet
                        snprintf(type,sizeof(type),"# TYPE %sinfo gauge\n",metricConstPrefix);
                        snprintf(topic,sizeof(topic),"%sinfo{version=\"%s\",image=\"\",devicename=\"%s\"} 1\n",metricConstPrefix,
                            mApp->getVersion(), mConfig->sys.deviceName);
                        metrics = String(type) + String(topic);

                        snprintf(type,sizeof(type),"# TYPE %sfreeheap gauge\n",metricConstPrefix);
                        snprintf(topic,sizeof(topic),"%sfreeheap{devicename=\"%s\"} %u\n",metricConstPrefix,mConfig->sys.deviceName,ESP.getFreeHeap());
                        metrics += String(type) + String(topic);

                        snprintf(type,sizeof(type),"# TYPE %suptime counter\n",metricConstPrefix);
                        snprintf(topic,sizeof(topic),"%suptime{devicename=\"%s\"} %u\n",metricConstPrefix, mConfig->sys.deviceName, mApp->getUptime());
                        metrics += String(type) + String(topic);

                        snprintf(type,sizeof(type),"# TYPE %swifi_rssi_db gauge\n",metricConstPrefix);
                        snprintf(topic,sizeof(topic),"%swifi_rssi_db{devicename=\"%s\"} %d\n",metricConstPrefix, mConfig->sys.deviceName, WiFi.RSSI());
                        metrics += String(type) + String(topic);

                        len = snprintf(reinterpret_cast<char*>(buffer), maxLen,"%s",metrics.c_str());
                        // Next is Inverter information
                        metricsStep = metricsStateInverterInfo;
                        break;

                    // Information about all inverters configured : each metric for all inverters must fit to one network packet
                    case metricsStateInverterInfo:
                    case metricsStateInverterEnabled:
                    case metricsStateInverterAvailable:
                    case metricsStateInverterProducing:
                    case metricsStateInverterPowerLimitRead:
                    case metricsStateInverterPowerLimitAck:
                    case metricsStateInverterMaxPower:
                    case metricsStateInverterRxSuccess:
                    case metricsStateInverterRxFail:
                    case metricsStateInverterRxFailAnswer:
                    case metricsStateInverterFrameCnt:
                    case metricsStateInverterTxCnt:
                    case metricsStateInverterRetransmits:
                    case metricsStateInverterIvRxCnt:
                    case metricsStateInverterIvTxCnt:
                    case metricsStateInverterDtuRxCnt:
                    case metricsStateInverterDtuTxCnt:
                        metrics = "# TYPE ahoy_solar_inverter_" + String(inverterMetrics[metricsStep].topic) + " " + String(inverterMetrics[metricsStep].type) + "\n";
                        metrics += inverterMetric(topic, sizeof(topic),
                                        (String("ahoy_solar_inverter_") + inverterMetrics[metricsStep].topic +
                                            inverterMetrics[metricsStep].format).c_str(),
                                            inverterMetrics[metricsStep].valueFunc);
                        len = snprintf(reinterpret_cast<char*>(buffer), maxLen, "%s", metrics.c_str());
                        // ugly hack to increment the enum
                        metricsStep = static_cast<MetricStep_t>( static_cast<int>(metricsStep) + 1);
                        // Prepare  Realtime Field loop, which may be startet next
                        metricsFieldId = FLD_UDC;
                        break;


                    case metricStateRealtimeFieldId: // Iterate over all defined fields
                        if (metricsFieldId < FLD_LAST_ALARM_CODE) {
                            metrics = "# Info: processing realtime field #"+String(metricsFieldId)+"\n";
                            metricDeclared = false;
                            metricTotalDeclard = false;

                            metricsInverterId = 0;
                            metricsStep = metricStateRealtimeInverterId;
                        } else {
                            metrics = "# Info: all realtime fields processed\n";
                            metricsStep = metricsStateAlarmData;
                        }
                        len = snprintf(reinterpret_cast<char *>(buffer), maxLen, "%s", metrics.c_str());
                        break;

                  case metricStateRealtimeInverterId: // Iterate over all inverters for this field
                        metrics = "";
                        if (metricsInverterId < mSys->getNumInverters()) {
                            // process all channels of this inverter
                            iv = mSys->getInverterByPos(metricsInverterId);
                            if (NULL != iv) {
                                rec = iv->getRecordStruct(RealTimeRunData_Debug);
                                for (int metricsChannelId=0; metricsChannelId < rec->length;metricsChannelId++) {
                                    uint8_t channel = rec->assign[metricsChannelId].ch;

                                    // Try inverter channel (channel 0) or any channel with maxPwr > 0
                                    if (0 == channel || 0 != iv->config->chMaxPwr[channel-1]) {
                                        if (metricsFieldId == iv->getByteAssign(metricsChannelId, rec)->fieldId) {
                                            // This is the correct field to report
                                            std::tie(promUnit, promType) = convertToPromUnits(iv->getUnit(metricsChannelId, rec));
                                            // Declare metric only once
                                            if (channel != 0 && !metricDeclared) {
                                                snprintf(type, sizeof(type), "# TYPE %s%s%s %s\n",metricConstPrefix, iv->getFieldName(metricsChannelId, rec), promUnit.c_str(), promType.c_str());
                                                metrics += type;
                                                metricDeclared = true;
                                            }
                                            // report value
                                            if (0 == channel) {
                                                // Report a _total value if also channel values were reported. Otherwise report without _total
                                                char total[7] = {0};
                                                if (metricDeclared) {
                                                    // A declaration and value for channels have been delivered. So declare and deliver a _total metric
                                                    snprintf(total, sizeof(total), "_total");
                                                }
                                                if (!metricTotalDeclard) {
                                                    snprintf(type, sizeof(type), "# TYPE %s%s%s%s %s\n",metricConstPrefix, iv->getFieldName(metricsChannelId, rec), promUnit.c_str(), total, promType.c_str());
                                                    metrics += type;
                                                    metricTotalDeclard = true;
                                                }
                                                snprintf(topic, sizeof(topic), "%s%s%s%s{inverter=\"%s\"}",metricConstPrefix, iv->getFieldName(metricsChannelId, rec), promUnit.c_str(), total,iv->config->name);
                                            } else {
                                                // Report (non zero) channel value
                                                // Use a fallback channel name (ch0, ch1, ...)if non is given by user
                                                char chName[MAX_NAME_LENGTH];
                                                if (iv->config->chName[channel-1][0] != 0) {
                                                    strncpy(chName, iv->config->chName[channel-1], sizeof(chName));
                                                } else {
                                                    snprintf(chName,sizeof(chName),"ch%1d",channel);
                                                }
                                                snprintf(topic, sizeof(topic), "%s%s%s{inverter=\"%s\",channel=\"%s\"}",metricConstPrefix, iv->getFieldName(metricsChannelId, rec), promUnit.c_str(), iv->config->name,chName);
                                            }
                                            snprintf(val, sizeof(val), " %.3f\n", iv->getValue(metricsChannelId, rec));
                                            metrics += topic;
                                            metrics += val;
                                        }
                                    }
                                }
                                if (metrics.length() < 1) {
                                    metrics = "# Info: Field #"+String(metricsFieldId)+" (" + fields[metricsFieldId] +
                                                ") not available for inverter #"+String(metricsInverterId)+". Skipping remaining inverters\n";
                                    metricsFieldId++; // Process next field Id
                                    metricsStep = metricStateRealtimeFieldId;
                                }
                            } else {
                                metrics = "# Info: No data for field #"+String(metricsFieldId)+ " (" + fields[metricsFieldId] +
                                          ") of inverter #"+String(metricsInverterId)+". Skipping remaining inverters\n";
                                metricsFieldId++; // Process next field Id
                                metricsStep = metricStateRealtimeFieldId;
                            }
                            // Stay in this state and try next inverter
                            metricsInverterId++;
                        } else {
                            metrics = "# Info: All inverters for field #"+String(metricsFieldId)+" processed.\n";
                            metricsFieldId++; // Process next field Id
                            metricsStep = metricStateRealtimeFieldId;
                        }
                        len = snprintf(reinterpret_cast<char *>(buffer), maxLen, "%s", metrics.c_str());
                        break;

                    case metricsStateAlarmData: // Alarm Info loop : fit to one packet
                        // Perform grouping on metrics according to Prometheus exposition format specification
                        snprintf(type, sizeof(type),"# TYPE %s%s gauge\n",metricConstPrefix,fields[FLD_LAST_ALARM_CODE]);
                        metrics = type;

                        for (metricsInverterId = 0; metricsInverterId < mSys->getNumInverters();metricsInverterId++) {
                            iv = mSys->getInverterByPos(metricsInverterId);
                            if (NULL != iv) {
                                rec = iv->getRecordStruct(AlarmData);
                                // simple hack : there is only one channel with alarm data
                                // TODO: find the right one channel with the alarm id
                                alarmChannelId = 0;
                                if (alarmChannelId < rec->length) {
                                    std::tie(promUnit, promType) = convertToPromUnits(iv->getUnit(alarmChannelId, rec));
                                    snprintf(topic, sizeof(topic), "%s%s%s{inverter=\"%s\"}",metricConstPrefix, iv->getFieldName(alarmChannelId, rec), promUnit.c_str(), iv->config->name);
                                    snprintf(val, sizeof(val), " %.3f\n", iv->getValue(alarmChannelId, rec));
                                    metrics += topic;
                                    metrics += val;
                                }
                            }
                        }
                        len = snprintf(reinterpret_cast<char*>(buffer), maxLen, "%s", metrics.c_str());
                        metricsStep = metricsStateEnd;
                        break;

                    default: // end of transmission
                        DBGPRINT("E: Prometheus: Bad metricsStep=");
                        DBGPRINTLN(String(metricsStep));
                    case metricsStateEnd:
                        len = 0;
                        break;
                } // switch
                return len;
            });
            request->send(response);
        }


        // Traverse all inverters and collect the metric via valueFunc
        String inverterMetric(char *buffer, size_t len, const char *format, std::function<uint64_t(Inverter<> *iv)> valueFunc) {
            String metric = "";
            for (int id = 0; id < mSys->getNumInverters();id++) {
                Inverter<> *iv = mSys->getInverterByPos(id);
                if (NULL != iv) {
                    snprintf(buffer,len,format,iv->config->name, valueFunc(iv));
                    metric += String(buffer);
                }
            }
            return metric;
        }

        std::pair<String, String> convertToPromUnits(String shortUnit) {
            if(shortUnit == "A")    return {"_ampere", "gauge"};
            if(shortUnit == "V")    return {"_volt", "gauge"};
            if(shortUnit == "%")    return {"_ratio", "gauge"};
            if(shortUnit == "W")    return {"_watt", "gauge"};
            if(shortUnit == "Wh")   return {"_wattHours", "counter"};
            if(shortUnit == "kWh")  return {"_kilowattHours", "counter"};
            if(shortUnit == "°C")   return {"_celsius", "gauge"};
            if(shortUnit == "var")  return {"_var", "gauge"};
            if(shortUnit == "Hz")   return {"_hertz", "gauge"};
            return {"", "gauge"};
        }

    private:
        int metricsInverterId = 0;
        uint8_t metricsFieldId = 0;
        bool metricDeclared = false, metricTotalDeclard = false;
#endif
    private:
        IApp *mApp = nullptr;
        HmSystem *mSys = nullptr;
        AsyncWebServer mWeb;
        AsyncWebSocket ws;
        std::vector<std::pair<WebsocketType, uint32_t>> webSocket;
        #if defined(PLUGIN_ZEROEXPORT)
        ZeroExport *ze;
        #endif
        #if defined(PLUGIN_POWERMETER)
        Powermeter *pm;
        #endif
        #if defined(PLUGIN_CONSUMER)
        Consumer *con;
        #endif
        #if defined(PLUGIN_BATTERY)
        Battery *bat;
        #endif

        Settings::Config *mConfig = nullptr;

        File mUploadFp;
        bool mUploadFail = false;

        StaticJsonDocument<5000> wsJson; // 2000 prior history websocket
        #if defined (FEATURE_WEBSERIAL)
        StaticJsonDocument<2000> wsLog;
        uint32_t wsLogMillis;
        #endif
        #if defined(ESP32)
        SemaphoreHandle_t logMutex;
        StaticSemaphore_t logMutexBuffer;
        SemaphoreHandle_t wsMutex;
        StaticSemaphore_t wsMutexBuffer;
        #else
        bool logMutex;
        bool wsMutex;
        #endif

    private:
        constexpr static uint8_t acList[] = {FLD_UAC, FLD_IAC, FLD_PAC, FLD_F, FLD_PF, FLD_T, FLD_YT,
            FLD_YD, FLD_PDC, FLD_EFF, FLD_Q, FLD_MP, FLD_MT};
        constexpr static uint8_t acListHmt[] = {FLD_UAC_1N, FLD_IAC_1, FLD_PAC, FLD_F, FLD_PF, FLD_T,
            FLD_YT, FLD_YD, FLD_PDC, FLD_EFF, FLD_Q, FLD_MP, FLD_MT};
        constexpr static uint8_t dcList[] = {FLD_UDC, FLD_IDC, FLD_PDC, FLD_YD, FLD_YT, FLD_IRR, FLD_MP};
};

#endif /*__WEB_H__*/
