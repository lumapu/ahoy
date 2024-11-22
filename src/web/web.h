//-----------------------------------------------------------------------------
// 2024 Ahoy, https://www.mikrocontroller.net/topic/525778
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __WEB_H__
#define __WEB_H__

#include <vector>
#include <algorithm>

#include "../utils/dbg.h"
#ifdef ESP32
#include "Update.h"
#endif
#include "../appInterface.h"
#include "../hm/hmSystem.h"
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
#include "html/h/save_html.h"
#include "html/h/update_html.h"
#include "html/h/visualization_html.h"
#include "html/h/about_html.h"
#include "html/h/wizard_html.h"
#include "html/h/history_html.h"

#define WEB_SERIAL_BUF_SIZE 2048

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

template <class HMSYSTEM>
class Web {
   public:
        Web(void)
            : mWeb(80)
            , ws {"/ws"}
            , wsLogMillis {0}
        {
            #if defined(ESP32)
                this->logMutex = xSemaphoreCreateBinaryStatic(&logMutexBuffer);
                xSemaphoreGive(this->logMutex);
            #else
                this->logMutex = false;
            #endif
        }

        void setup(IApp *app, HMSYSTEM *sys, Settings::Config *config) {
            mApp     = app;
            mSys     = sys;
            mConfig  = config;

            DPRINTLN(DBG_VERBOSE, F("app::setup-on"));
            mWeb.on("/",               HTTP_GET,  std::bind(&Web::onIndex,        this, std::placeholders::_1, true));
            mWeb.on("/index",          HTTP_GET,  std::bind(&Web::onIndex,        this, std::placeholders::_1, false));
            mWeb.on("/login",          HTTP_ANY,  std::bind(&Web::onLogin,        this, std::placeholders::_1));
            mWeb.on("/logout",         HTTP_GET,  std::bind(&Web::onLogout,       this, std::placeholders::_1));
            mWeb.on("/colors.css",     HTTP_GET,  std::bind(&Web::onColor,        this, std::placeholders::_1));
            mWeb.on("/style.css",      HTTP_GET,  std::bind(&Web::onCss,          this, std::placeholders::_1));
            mWeb.on("/api.js",         HTTP_GET,  std::bind(&Web::onApiJs,        this, std::placeholders::_1));
            mWeb.on("/grid_info.json", HTTP_GET,  std::bind(&Web::onGridInfoJson, this, std::placeholders::_1));
            mWeb.on("/favicon.ico",    HTTP_GET,  std::bind(&Web::onFavicon,      this, std::placeholders::_1));
            mWeb.onNotFound (                     std::bind(&Web::showNotFound,   this, std::placeholders::_1));
            mWeb.on("/reboot",         HTTP_ANY,  std::bind(&Web::onReboot,       this, std::placeholders::_1));
            mWeb.on("/system",         HTTP_ANY,  std::bind(&Web::onSystem,       this, std::placeholders::_1));
            mWeb.on("/erase",          HTTP_ANY,  std::bind(&Web::showHtml,       this, std::placeholders::_1));
            mWeb.on("/erasetrue",      HTTP_ANY,  std::bind(&Web::showHtml,       this, std::placeholders::_1));
            mWeb.on("/factory",        HTTP_ANY,  std::bind(&Web::showHtml,       this, std::placeholders::_1));
            mWeb.on("/factorytrue",    HTTP_ANY,  std::bind(&Web::showHtml,       this, std::placeholders::_1));

            mWeb.on("/setup",          HTTP_GET,  std::bind(&Web::onSetup,        this, std::placeholders::_1));
            mWeb.on("/wizard",         HTTP_GET,  std::bind(&Web::onWizard,       this, std::placeholders::_1));
            mWeb.on("/generate_204",   HTTP_GET,  std::bind(&Web::onWizard,       this, std::placeholders::_1));   // Android captive portal
            mWeb.on("/save",           HTTP_POST, std::bind(&Web::showSave,       this, std::placeholders::_1));

            mWeb.on("/live",           HTTP_ANY,  std::bind(&Web::onLive,         this, std::placeholders::_1));
            mWeb.on("/history",        HTTP_ANY, std::bind(&Web::onHistory,       this, std::placeholders::_1));

        #ifdef ENABLE_PROMETHEUS_EP
            mWeb.on("/metrics",        HTTP_ANY,  std::bind(&Web::showMetrics,    this, std::placeholders::_1));
        #endif

            mWeb.on("/update",         HTTP_POST, std::bind(&Web::showUpdate,     this, std::placeholders::_1),
                                                  std::bind(&Web::showUpdate2,    this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3, std::placeholders::_4, std::placeholders::_5, std::placeholders::_6));
            mWeb.on("/update",         HTTP_GET,  std::bind(&Web::onUpdate,       this, std::placeholders::_1));
            mWeb.on("/upload",         HTTP_POST, std::bind(&Web::onUpload,       this, std::placeholders::_1),
                                                  std::bind(&Web::onUpload2,      this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3, std::placeholders::_4, std::placeholders::_5, std::placeholders::_6));
            mWeb.on("/serial",         HTTP_GET,  std::bind(&Web::onSerial,       this, std::placeholders::_1));
            mWeb.on("/about",          HTTP_GET,  std::bind(&Web::onAbout,        this, std::placeholders::_1));
            mWeb.on("/debug",          HTTP_GET,  std::bind(&Web::onDebug,        this, std::placeholders::_1));


            this->ws.onEvent([this](AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type, void *arg, uint8_t *data, size_t len) {
                //if (type == WS_EVT_CONNECT) {
                //} else
                if (type == WS_EVT_DISCONNECT) {
                    DPRINTLN(DBG_DEBUG, F("Client disconnected"));
                    wsConsole.erase(std::remove(wsConsole.begin(), wsConsole.end(), client), wsConsole.end());
                    wsLive.erase(std::remove(wsLive.begin(), wsLive.end(), client), wsLive.end());
                } else if (type == WS_EVT_DATA) {
                    DynamicJsonDocument json(50);
                    DeserializationError error = deserializeJson(json, data, len);
                    if (!error) {
                        String wsType = json[F("type")];
                        if (String("console") == wsType) {
                            DPRINTLN(DBG_DEBUG, F("Console started"));
                            wsConsole.push_back(client);
                        }
                        else if (String("live") == wsType) {
                            DPRINTLN(DBG_DEBUG, F("Live started"));
                            wsLive.push_back(client);
                            for(uint8_t i = 0; i < MAX_NUM_INVERTERS; i++) {
                                Inverter<> *iv = mSys->getInverterByPos(i);
                                if(nullptr != iv)
                                    payloadEvent(RealTimeRunData_Debug, iv);
                            }
                        }
                    }
                }
            });

            registerDebugCb([this](char level, String msg) { // debugPrint.h
                if(this->wsConsole.size() == 0)
                    return;

                this->wsLogMillis = millis();

                xSemaphoreTake(this->logMutex, portMAX_DELAY);
                if(this->wsLog.memoryUsage() > 800)
                    sendLogJson();

                JsonObject it = this->wsLog.createNestedObject();
                it[F("ts")] = mApp->getTimestampMs();
                it[F("level")] = String(level);
                it[F("msg")] = msg;
                xSemaphoreGive(this->logMutex);
            });

            mWeb.addHandler(&this->ws);
            mWeb.begin();

            mUploadFail = false;
        }

        void sendLogJson() {
            this->wsLogMillis = 0;
            String json;
            serializeJson(this->wsLog, json);
            for(AsyncWebSocketClient *c : this->wsConsole) {
                this->ws.text(c->id(), json);
            }
            this->wsLog.clear();
        }

        void loop() {
            ws.cleanupClients();
            if(!this->wsLog.isNull()) {
                if((this->wsLogMillis) && ((millis() - this->wsLogMillis) > 200)) {
                    xSemaphoreTake(this->logMutex, portMAX_DELAY);
                    sendLogJson();
                    xSemaphoreGive(this->logMutex);
                }
            }
        }

        AsyncWebServer *getWebSrvPtr(void) {
            return &mWeb;
        }

        void payloadEvent(uint8_t cmd, Inverter<> *iv) {
            if(wsLive.size() == 0)
                return;

            this->wsJson.clear();

            record_t<> *rec = iv->getRecordStruct(RealTimeRunData_Debug);
            (this->wsJson)[F("id")]      = iv->id;
            (this->wsJson)[F("power_limit_read")] = ah::round1(iv->getChannelFieldValue(CH0, FLD_ACT_ACTIVE_PWR_LIMIT, iv->getRecordStruct(SystemConfigPara)));
            (this->wsJson)[F("power_limit_ack")]  = iv->powerLimitAck;
            (this->wsJson)[F("ts_last_success")]  = rec->ts;
            (this->wsJson)[F("status")]           = (uint8_t)iv->getStatus();
            (this->wsJson)[F("alarm_cnt")]        = iv->alarmCnt;
            (this->wsJson)[F("rssi")]             = iv->rssi;
            (this->wsJson)[F("ts_max_ac_pwr")]    = iv->tsMaxAcPower;
            (this->wsJson)[F("ts_max_temp")]      = iv->tsMaxTemperature;

            JsonArray ch = (this->wsJson).createNestedArray("ch");

            // AC
            uint8_t pos;
            JsonArray ch0 = ch.createNestedArray();
            if(IV_HMT == iv->ivGen) {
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
            for(uint8_t j = 0; j < iv->channels; j ++) {
                JsonArray cur = ch.createNestedArray();
                for (uint8_t fld = 0; fld < sizeof(dcList); fld++) {
                    pos = (iv->getPosByChFld((j+1), dcList[fld], rec));
                    cur[fld] = (0xff != pos) ? ah::round3(iv->getValue(pos, rec)) : 0.0;
                }
            }


            String json;
            serializeJson(this->wsJson, json);
            for(AsyncWebSocketClient *c : wsLive) {
                this->ws.text(c->id(), json);
            }
        }

        void showUpdate2(AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final) {
            if (!index) {
                Serial.printf("Update Start: %s\n", filename.c_str());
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
                    Serial.printf("Update Success: %uB\n", index + len);
                else
                    Update.printError(Serial);
            }
        }

        void onUpload2(AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final) {
            if (!index) {
                mUploadFail = false;
                mUploadFp = LittleFS.open("/tmp.json", "w");
                if (!mUploadFp) {
                    DPRINTLN(DBG_ERROR, F("can't open file!"));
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
                    DPRINTLN(DBG_ERROR, F("upload JSON error!"));
                } else {
                    LittleFS.remove("/tmp.json");
                    strncpy(mConfig->wifi.stationPwd, pwd, SettingWifi::MaxPasswordLength); // restore WiFi PWD
                    for(uint8_t i = 0; i < MAX_NUM_INVERTERS; i++) {
                        if((mConfig->dtu.iv[i].serial.u64 != 0) && (mConfig->dtu.iv[i].serial.u64 < 138999999999)) { // hexadecimal
                            mConfig->dtu.iv[i].serial.u64 = ah::Serial2u64(String(mConfig->dtu.iv[i].serial.u64).c_str());
                        }
                    }
                    mApp->saveSettings(true);
                }
                if (!mUploadFail)
                    DPRINTLN(DBG_INFO, F("upload finished!"));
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

        void showUpdate(AsyncWebServerRequest *request) {
            #if defined(ETHERNET)
            // workaround for AsyncWebServer_ESP32_W5500, because it can't distinguish
            // between HTTP_GET and HTTP_POST if both are registered
            if(request->method() == HTTP_GET)
                onUpdate(request);
            #endif

            bool reboot = (!Update.hasError());

            String html = F("<!doctype html><html><head><title>Update</title><meta http-equiv=\"refresh\" content=\"");
            #if defined(ETHERNET)
                html += (mConfig->eth.enabled) ? F("5") : F("20");
            #else
                html += F("20");
            #endif
            html += F("; URL=/\"></head><body>Update: ");
            if (reboot)
                html += "success";
            else
                html += "failed";
            html += F("<br/><br/>rebooting ...</body></html>");

            AsyncWebServerResponse *response = request->beginResponse(200, F("text/html; charset=UTF-8"), html);
            response->addHeader("Connection", "close");
            request->send(response);
            mApp->setRebootFlag();
        }

        void onUpload(AsyncWebServerRequest *request) {
            bool reboot = !mUploadFail;

            String html = F("<!doctype html><html><head><title>Upload</title><meta http-equiv=\"refresh\" content=\"20; URL=/\"></head><body>Upload: ");
            if (reboot)
                html += "success";
            else
                html += "failed";
            html += F("<br/><br/>rebooting ... auto reload after 20s</body></html>");

            AsyncWebServerResponse *response = request->beginResponse(200, F("text/html; charset=UTF-8"), html);
            response->addHeader("Connection", "close");
            request->send(response);
            mApp->setRebootFlag();
        }

        void onIndex(AsyncWebServerRequest *request, bool checkAp = true) {
            #if !defined(ETHERNET)
            if(mApp->isApActive() && checkAp) {
                onWizard(request);
                return;
            }
            #else
            // show wizard only if ethernet is not configured
            if(mApp->isApActive() && checkAp && !mConfig->eth.enabled) {
                onWizard(request);
                return;
            }
            #endif
            getPage(request, SettingSystem::ProtectionMaskIndex, index_html, index_html_len);
        }

        void onLogin(AsyncWebServerRequest *request) {
            DPRINTLN(DBG_VERBOSE, F("onLogin"));

            if (request->args() > 0) {
                if (String(request->arg("pwd")) == String(mConfig->sys.adminPwd)) {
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
            DPRINTLN(DBG_VERBOSE, F("onLogout"));

            checkProtection(request);
            mApp->lock(true);

            AsyncWebServerResponse *response = beginResponse(request, 200, F("text/html; charset=UTF-8"), system_html, system_html_len);
            response->addHeader(F("Content-Encoding"), "gzip");
            request->send(response);
        }

        void onColor(AsyncWebServerRequest *request) {
            DPRINTLN(DBG_VERBOSE, F("onColor"));
            AsyncWebServerResponse *response;
            if (mConfig->sys.darkMode)
                response = beginResponse(request, 200, F("text/css"), colorDark_css, colorDark_css_len);
            else
                response = beginResponse(request, 200, F("text/css"), colorBright_css, colorBright_css_len);
            response->addHeader(F("Content-Encoding"), "gzip");
            if(request->hasParam("v")) {
                response->addHeader(F("Cache-Control"), F("max-age=604800"));
            }
            request->send(response);
        }

        void onCss(AsyncWebServerRequest *request) {
            DPRINTLN(DBG_VERBOSE, F("onCss"));
            AsyncWebServerResponse *response = beginResponse(request, 200, F("text/css"), style_css, style_css_len);
            response->addHeader(F("Content-Encoding"), "gzip");
            if(request->hasParam("v")) {
                response->addHeader(F("Cache-Control"), F("max-age=604800"));
            }
            request->send(response);
        }

        void onApiJs(AsyncWebServerRequest *request) {
            DPRINTLN(DBG_VERBOSE, F("onApiJs"));

            AsyncWebServerResponse *response = beginResponse(request, 200, F("text/javascript"), api_js, api_js_len);
            response->addHeader(F("Content-Encoding"), "gzip");
            if(request->hasParam("v"))
                response->addHeader(F("Cache-Control"), F("max-age=604800"));
            request->send(response);
        }

        void onGridInfoJson(AsyncWebServerRequest *request) {
            DPRINTLN(DBG_VERBOSE, F("onGridInfoJson"));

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

        void showSave(AsyncWebServerRequest *request) {
            DPRINTLN(DBG_VERBOSE, F("showSave"));

            checkProtection(request);

            if (request->args() == 0)
                return;

            char buf[20] = {0};

            // general
            if (request->arg("ssid") != "")
                request->arg("ssid").toCharArray(mConfig->wifi.stationSsid, SettingWifi::MaxSsidLength);
            if (request->arg("pwd") != "{PWD}")
                request->arg("pwd").toCharArray(mConfig->wifi.stationPwd, SettingWifi::MaxPasswordLength);
            mConfig->wifi.isHidden = (request->arg("hidd") == "on");

            if (request->arg("ap_pwd") != "")
                request->arg("ap_pwd").toCharArray(mConfig->wifi.apPwd, SettingWifi::MaxPasswordLength);
            if (request->arg("device") != "")
                mConfig->sys.setDefaultDeviceName(mConfig->sys.deviceName, SettingSystem::MaxDeviceNameLength);
            mConfig->sys.darkMode = (request->arg("darkMode") == "on");
            mConfig->sys.schedReboot = (request->arg("schedReboot") == "on");
            mConfig->sys.region = (request->arg("region")).toInt();
            mConfig->sys.timezone = (request->arg("timezone")).toInt() - 12;

            if (request->arg("cstLnk") != "") {
                request->arg("cstLnk").toCharArray(mConfig->web.customLink, MAX_CUSTOM_LINK_LEN);
                request->arg("cstLnkTxt").toCharArray(mConfig->web.customLinkText, MAX_CUSTOM_LINK_TEXT_LEN);
            } else {
                mConfig->web.customLink[0] = '\0';
                mConfig->web.customLinkText[0] = '\0';
            }

            // protection
            if (request->arg("adminpwd") != "{PWD}") {
                request->arg("adminpwd").toCharArray(mConfig->sys.adminPwd, SettingSystem::MaxPasswordLength);
                mApp->lock(false);
            }
            mConfig->sys.protectionMask = 0x0000;
            for (uint8_t i = 0; i < 7; i++) {
                if (request->arg("protMask" + String(i)) == "on")
                    mConfig->sys.protectionMask |= (1 << i);
            }

            // static ip
            request->arg("ipAddr").toCharArray(buf, 20);
            ah::ip2Arr(mConfig->ip.ip, buf);
            request->arg("ipMask").toCharArray(buf, 20);
            ah::ip2Arr(mConfig->ip.mask, buf);
            request->arg("ipDns1").toCharArray(buf, 20);
            ah::ip2Arr(mConfig->ip.dns1, buf);
            request->arg("ipDns2").toCharArray(buf, 20);
            ah::ip2Arr(mConfig->ip.dns2, buf);
            request->arg("ipGateway").toCharArray(buf, 20);
            ah::ip2Arr(mConfig->ip.gateway, buf);

            if (request->arg("invInterval") != "")
                mConfig->dtu.sendInterval = request->arg("invInterval").toInt();
            mConfig->dtu.rstValsAtMidNight = (request->arg("invRstMid") == "on");
            mConfig->dtu.rstValsCommStop = (request->arg("invRstComStop") == "on");
            mConfig->dtu.rstValsCommStart = (request->arg("invRstComStart") == "on");
            mConfig->dtu.rstValsNotAvail = (request->arg("invRstNotAvail") == "on");
            mConfig->dtu.startWithoutTime = (request->arg("strtWthtTm") == "on");
            mConfig->dtu.readGrid = (request->arg("rdGrid") == "on");
            mConfig->dtu.rstIncludeMaxVals = (request->arg("invRstMaxMid") == "on");


            // pinout
            #if defined(ETHERNET)
            for (uint8_t i = 0; i < 22; i++)
            #else
            for (uint8_t i = 0; i < 16; i++)
            #endif
            {
                uint8_t pin = request->arg(String(pinArgNames[i])).toInt();
                switch(i) {
                    case 0:  mConfig->nrf.pinCs    = ((pin != 0xff) ? pin : DEF_NRF_CS_PIN);  break;
                    case 1:  mConfig->nrf.pinCe    = ((pin != 0xff) ? pin : DEF_NRF_CE_PIN);  break;
                    case 2:  mConfig->nrf.pinIrq   = ((pin != 0xff) ? pin : DEF_NRF_IRQ_PIN); break;
                    case 3:  mConfig->nrf.pinSclk  = ((pin != 0xff) ? pin : DEF_NRF_SCLK_PIN); break;
                    case 4:  mConfig->nrf.pinMosi  = ((pin != 0xff) ? pin : DEF_NRF_MOSI_PIN); break;
                    case 5:  mConfig->nrf.pinMiso  = ((pin != 0xff) ? pin : DEF_NRF_MISO_PIN); break;
                    case 6:  mConfig->led.led[0]   = pin; break;
                    case 7:  mConfig->led.led[1]   = pin; break;
                    case 8:  mConfig->led.led[2]   = pin; break;
                    case 9:  mConfig->led.highActive = pin; break;  // this is not really a pin but a polarity, but handling it close to here makes sense
                    case 10:  mConfig->led.luminance = pin; break;  // this is not really a pin but a polarity, but handling it close to here makes sense
                    case 11: mConfig->cmt.pinSclk  = pin; break;
                    case 12: mConfig->cmt.pinSdio  = pin; break;
                    case 13: mConfig->cmt.pinCsb   = pin; break;
                    case 14: mConfig->cmt.pinFcsb  = pin; break;
                    case 15: mConfig->cmt.pinIrq   = pin; break;

                    #if defined(ETHERNET)
                    case 16: mConfig->eth.pinCs   = pin; break;
                    case 17: mConfig->eth.pinSclk = pin; break;
                    case 18: mConfig->eth.pinMiso = pin; break;
                    case 19: mConfig->eth.pinMosi = pin; break;
                    case 20: mConfig->eth.pinIrq  = pin; break;
                    case 21: mConfig->eth.pinRst  = pin; break;
                    #endif
                }
            }

            mConfig->nrf.enabled = (request->arg("nrfEnable") == "on");
            mConfig->cmt.enabled = (request->arg("cmtEnable") == "on");
            #if defined(ETHERNET)
            mConfig->eth.enabled = (request->arg("ethEn") == "on");
            #endif

            // ntp
            if (request->arg("ntpAddr") != "") {
                request->arg("ntpAddr").toCharArray(mConfig->ntp.addr, SettingNtp::MaxAddressLength);
                mConfig->ntp.port = request->arg("ntpPort").toInt() & 0xffff;
                mConfig->ntp.interval = request->arg("ntpIntvl").toInt() & 0xffff;
            }

            // sun
            if (request->arg("sunLat") == "" || (request->arg("sunLon") == "")) {
                mConfig->sun.lat = 0.0;
                mConfig->sun.lon = 0.0;
                mConfig->sun.offsetSecMorning = 0;
                mConfig->sun.offsetSecEvening = 0;
            } else {
                mConfig->sun.lat = request->arg("sunLat").toFloat();
                mConfig->sun.lon = request->arg("sunLon").toFloat();
                mConfig->sun.offsetSecMorning = request->arg("sunOffsSr").toInt() * 60;
                mConfig->sun.offsetSecEvening = request->arg("sunOffsSs").toInt() * 60;
            }

            // mqtt
            if (request->arg("mqttAddr") != "") {
                String addr = request->arg("mqttAddr");
                addr.trim();
                addr.toCharArray(mConfig->mqtt.broker, SettingMqtt::MqttMaxAddressLength);
            } else
                mConfig->mqtt.broker[0] = '\0';
            request->arg("mqttClientId").toCharArray(mConfig->mqtt.clientId, SettingMqtt::MqttMaxClientIdLength);
            request->arg("mqttUser").toCharArray(mConfig->mqtt.user, SettingMqtt::MqttMaxUserLength);
            if (request->arg("mqttPwd") != "{PWD}")
                request->arg("mqttPwd").toCharArray(mConfig->mqtt.pwd, SettingMqtt::MqttMaxPasswordLength);
            request->arg("mqttTopic").toCharArray(mConfig->mqtt.topic, SettingMqtt::MqttMaxTopicLength);
            mConfig->mqtt.json = (request->arg("mqttJson") == "on");
            mConfig->mqtt.port = request->arg("mqttPort").toInt();
            mConfig->mqtt.interval = request->arg("mqttInterval").toInt();
            mConfig->mqtt.enableRetain = (request->arg("retain") == "on");

            // serial console
            mConfig->serial.debug = (request->arg("serDbg") == "on");
            mConfig->serial.privacyLog = (request->arg("priv") == "on");
            mConfig->serial.printWholeTrace = (request->arg("wholeTrace") == "on");
            mConfig->serial.showIv = (request->arg("serEn") == "on");
            mConfig->serial.log2mqtt = (request->arg("log2mqtt") == "on");

            // display
            mConfig->display.pwrSaveAtIvOffline = (request->arg("disp_pwr") == "on");
            mConfig->display.graph_size  = request->arg("disp_graph_size").toInt();
            mConfig->display.rot         = request->arg("disp_rot").toInt();
            mConfig->display.type        = request->arg("disp_typ").toInt();
            mConfig->display.contrast    = (mConfig->display.type  == DISP_TYPE_T0_NONE) ||   // contrast available only according optionsMap in setup.html, otherwise default value
                                                  (mConfig->display.type  == DISP_TYPE_T10_EPAPER) ? 140 : request->arg("disp_cont").toInt();
            mConfig->display.screenSaver = ((mConfig->display.type == DISP_TYPE_T1_SSD1306_128X64) // screensaver available only according optionsMap in setup.html, otherwise default value
                                                || (mConfig->display.type == DISP_TYPE_T2_SH1106_128X64)
                                                || (mConfig->display.type == DISP_TYPE_T4_SSD1306_128X32)
                                                || (mConfig->display.type == DISP_TYPE_T5_SSD1306_64X48)
                                                || (mConfig->display.type == DISP_TYPE_T6_SSD1309_128X64)) ? request->arg("disp_screensaver").toInt() : 0;
            mConfig->display.graph_ratio = ((mConfig->display.type == DISP_TYPE_T1_SSD1306_128X64) // display graph available only according optionsMap in setup.html, otherwise has to be 0
                                                || (mConfig->display.type == DISP_TYPE_T2_SH1106_128X64)
                                                || (mConfig->display.type == DISP_TYPE_T3_PCD8544_84X48)
                                                || (mConfig->display.type == DISP_TYPE_T6_SSD1309_128X64)) ? request->arg("disp_graph_ratio").toInt() : 0;

                                                                                           // available pins according pinMap in setup.html, otherwise default value
            mConfig->display.disp_data   = (mConfig->display.type == DISP_TYPE_T0_NONE) ? DEF_PIN_OFF : request->arg("disp_data").toInt();
            mConfig->display.disp_clk    = (mConfig->display.type == DISP_TYPE_T0_NONE) ? DEF_PIN_OFF : request->arg("disp_clk").toInt();
            mConfig->display.disp_cs     = (mConfig->display.type != DISP_TYPE_T3_PCD8544_84X48)
                                               && (mConfig->display.type != DISP_TYPE_T10_EPAPER) ? DEF_PIN_OFF : request->arg("disp_cs").toInt();
            mConfig->display.disp_dc     = (mConfig->display.type != DISP_TYPE_T3_PCD8544_84X48)
                                               && (mConfig->display.type != DISP_TYPE_T10_EPAPER) ? DEF_PIN_OFF : request->arg("disp_dc").toInt();
            mConfig->display.disp_reset  = (mConfig->display.type != DISP_TYPE_T10_EPAPER) ? DEF_PIN_OFF : request->arg("disp_rst").toInt();
            mConfig->display.disp_busy   = (mConfig->display.type != DISP_TYPE_T10_EPAPER) ? DEF_PIN_OFF : request->arg("disp_bsy").toInt();
            mConfig->display.pirPin      = (mConfig->display.screenSaver != DISP_TYPE_T2_SH1106_128X64) ? DEF_PIN_OFF : request->arg("pir_pin").toInt(); // pir pin only for motion screensaver
                                                                                                                                              // otherweise default value

            mApp->saveSettings((request->arg("reboot") == "on"));

            AsyncWebServerResponse *response = beginResponse(request, 200, F("text/html; charset=UTF-8"), save_html, save_html_len);
            response->addHeader(F("Content-Encoding"), "gzip");
            request->send(response);
        }

        void onLive(AsyncWebServerRequest *request) {
            getPage(request, SettingSystem::ProtectionMaskLive, visualization_html, visualization_html_len);
        }

        void onHistory(AsyncWebServerRequest *request) {
            getPage(request, SettingSystem::ProtectionMaskHistory, history_html, history_html_len);
        }

        void onAbout(AsyncWebServerRequest *request) {
            AsyncWebServerResponse *response = beginResponse(request, 200, F("text/html; charset=UTF-8"), about_html, about_html_len);
            response->addHeader(F("Content-Encoding"), "gzip");
            response->addHeader(F("content-type"), "text/html; charset=UTF-8");
            if(request->hasParam("v")) {
                response->addHeader(F("Cache-Control"), F("max-age=604800"));
            }

            request->send(response);
        }

        void onDebug(AsyncWebServerRequest *request) {
            mApp->getSchedulerNames();
            AsyncWebServerResponse *response = request->beginResponse(200, F("text/html; charset=UTF-8"), "ok");
            request->send(response);
            DPRINTLN(DBG_INFO, String(CONFIG_LWIP_MAX_SOCKETS));
            DPRINTLN(DBG_INFO, String(ws.count()));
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
        AsyncWebServer mWeb;
        AsyncWebSocket ws;
        IApp *mApp = nullptr;
        HMSYSTEM *mSys = nullptr;
        std::vector<AsyncWebSocketClient*> wsConsole;
        std::vector<AsyncWebSocketClient*> wsLive;

        Settings::Config *mConfig = nullptr;

        File mUploadFp;
        bool mUploadFail = false;

        StaticJsonDocument<2000> wsJson;
        StaticJsonDocument<1000> wsLog;
        uint32_t wsLogMillis;
        #if defined(ESP32)
        SemaphoreHandle_t logMutex;
        StaticSemaphore_t logMutexBuffer;
        #else
        bool logMutex;
        #endif

    private:
        constexpr static uint8_t acList[] = {FLD_UAC, FLD_IAC, FLD_PAC, FLD_F, FLD_PF, FLD_T, FLD_YT,
            FLD_YD, FLD_PDC, FLD_EFF, FLD_Q, FLD_MP, FLD_MT};
        constexpr static uint8_t acListHmt[] = {FLD_UAC_1N, FLD_IAC_1, FLD_PAC, FLD_F, FLD_PF, FLD_T,
            FLD_YT, FLD_YD, FLD_PDC, FLD_EFF, FLD_Q, FLD_MP, FLD_MT};
        constexpr static uint8_t dcList[] = {FLD_UDC, FLD_IDC, FLD_PDC, FLD_YD, FLD_YT, FLD_IRR, FLD_MP};
};

#endif /*__WEB_H__*/
