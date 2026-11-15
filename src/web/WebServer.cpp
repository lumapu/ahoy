//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "web/WebServer.hpp"
#include "web/Theme.h"
#include "web/RadioQuality.hpp"
#include "version.h"

#include <LittleFS.h>
#if defined(ENABLE_IV_FIRMWARE_UPDATE) && defined(ESP32)
    #include <esp_ota_ops.h>
    #include <esp_partition.h>
    #include <esp_heap_caps.h>
    #include <esp32-hal-psram.h>
    #include <cerrno>
    #include <climits>
    #include <cstdlib>
#endif

#include "utils/LittleFs.hpp"
#include "utils/Scheduler.hpp"

#include "web/html/h/api_js.h"
#include "web/html/h/colorBright_css.h"
#include "web/html/h/colorDark_css.h"
#include "web/html/h/favicon_ico.h"
#include "web/html/h/grid_info_json.h"
#include "web/html/h/index_html.h"
#include "web/html/h/login_html.h"
#include "web/html/h/serial_html.h"
#include "web/html/h/setup_html.h"
#include "web/html/h/zones_json.h"
#include "web/html/h/style_css.h"
#include "web/html/h/system_html.h"
#include "web/html/h/update_html.h"
#include "web/html/h/visualization_html.h"
#include "web/html/h/about_html.h"
#include "web/html/h/wizard_html.h"
#if defined(ENABLE_PLUGIN_HISTORY)
    #include "web/html/h/history_html.h"
#endif /*ENABLE_PLUGIN_HISTORY*/
#if defined(ENABLE_PLUGIN_ZEROEXPORT)
    #include "web/html/h/zeroexport_html.h"
    #include "plugins/zeroExport/ZeroExport.h"
#endif /*ENABLE_PLUGIN_ZEROEXPORT*/
#if defined(ENABLE_PLUGIN_POWERMETER)
    #include "web/html/h/powermeter_html.h"
    #include "plugins/powermeter/Powermeter.hpp"
#endif /*ENABLE_PLUGIN_POWERMETER*/
#if defined(ENABLE_PLUGIN_CONSUMER)
    #include "web/html/h/consumer_html.h"
    #include "plugins/consumer/Consumer.hpp"
#endif /*ENABLE_PLUGIN_CONSUMER*/
#if defined(ENABLE_PLUGIN_BATTERY)
    #include "web/html/h/battery_html.h"
    #include "plugins/battery/Battery.h"
#endif /*ENABLE_PLUGIN_BATTERY*/
#if defined(ENABLE_PLUGIN_FORECAST)
    #include "web/html/h/forecast_html.h"
    #include "plugins/forecast/Forecast.hpp"
#endif /*ENABLE_PLUGIN_FORECAST*/
#if defined(ENABLE_PLUGIN_CASHFLOW)
    #include "web/html/h/cashflow_html.h"
    #include "plugins/cashflow/Cashflow.h"
#endif /*ENABLE_PLUGIN_CASHFLOW*/

WebServer::WebServer(IApp* app, HmSystem* sys, std::shared_ptr<HttpClientQueue> httpQueue)
    : Component(Type::Webserver)
    , mApp {app}
    , mSys {sys}
    , httpQueue {httpQueue}
    , mWeb(80)
    , ws {"/ws"}
    , networkConnected {false}
#if defined(FEATURE_WEBSERIAL)
    , webSerial {[this](const String& json) {
        for (const auto& [type, clientId] : this->webSocket) {
            if (WebsocketType::Console == type)
                this->ws.text(clientId, json);
        }
    }}
    , mUploadFail {false}
    , otaDiff {0}
    , liveSubscriber {[this](std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data) {
        onInverterUpdate(std::move(data));
    }}
    , dashboardSubscriber {[this](std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data) {
        onDashboardUpdate(std::move(data));
    }}
#endif
#if defined(ENABLE_IV_FIRMWARE_UPDATE)
    , mInverterFirmwareService {app, sys}
    , mInverterFirmwareUploadPartition {nullptr}
    , mInverterFirmwareUploadPsram {nullptr}
    , mInverterFirmwareUploadHandle {0}
    , mInverterFirmwareUploadHandleActive {false}
    , mInverterFirmwareUploadStarted {false}
    , mInverterFirmwareUploadCapacity {0}
    , mInverterFirmwareUploadFail {false}
    , mInverterFirmwareUploadError {}
    , mInverterFirmwareUploadBytes {0}
    , mInverterFirmwareUploadName {}
#endif
#if defined(ENABLE_PLUGIN_ZEROEXPORT)
    , ze {nullptr}
#endif
    , wsLastCleanup {0} {
#if defined(ESP32)
    this->wsMutex = xSemaphoreCreateBinaryStatic(&wsMutexBuffer);
    xSemaphoreGive(this->wsMutex);
#else
    this->wsMutex = false;
#endif

#if defined(FEATURE_WEBSERIAL)
    app->registerComponent(&this->webSerial, nullptr, [this]() { this->webSerial.loop(); });
#endif
}

void WebServer::setup(Settings::Config* config
#if defined(ENABLE_PLUGIN_ZEROEXPORT)
                      ,
                      ZeroExport* ze
#endif
#if defined(ENABLE_PLUGIN_POWERMETER)
                      ,
                      Powermeter* pm
#endif
#if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
                      ,
                      Consumer* con
#endif
#if defined(ENABLE_PLUGIN_BATTERY)
                      ,
                      Battery* bat
#endif
#if defined(ENABLE_PLUGIN_FORECAST)
                      ,
                      Forecast* fc
#endif
#if defined(ENABLE_PLUGIN_CASHFLOW)
                      ,
                      Cashflow* cf
#endif
) {
    mConfig = config;
#if defined(ENABLE_PLUGIN_ZEROEXPORT)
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
    this->fc = fc;
#endif
#if defined(ENABLE_PLUGIN_CASHFLOW)
    this->cf = cf;
#endif

    Log.verbose(DebugPrint::Function::Web, "app::setup-on");
    mWeb.on("/", HTTP_GET, [this](AsyncWebServerRequest* request) { onIndex(request, true); });
    mWeb.on("/index", HTTP_GET, [this](AsyncWebServerRequest* request) { onIndex(request, false); });
    mWeb.on("/health-check", HTTP_HEAD, [](AsyncWebServerRequest* request) { request->send(200); });
    mWeb.on("/login", HTTP_ANY, [this](AsyncWebServerRequest* request) { onLogin(request); });
    mWeb.on("/logout", HTTP_GET, [this](AsyncWebServerRequest* request) { onLogout(request); });
    mWeb.on("/colors.css", HTTP_GET, [this](AsyncWebServerRequest* request) { onColor(request); });
    mWeb.on("/style.css", HTTP_GET, [this](AsyncWebServerRequest* request) { onCss(request); });
    mWeb.on("/api.js", HTTP_GET, [this](AsyncWebServerRequest* request) { onApiJs(request); });
    mWeb.on("/grid_info.json", HTTP_GET, [this](AsyncWebServerRequest* request) { onGridInfoJson(request); });
    mWeb.on("/zones.json", HTTP_GET, [this](AsyncWebServerRequest* request) { onZonesJson(request); });
    mWeb.on("/favicon.ico", HTTP_GET, [this](AsyncWebServerRequest* request) { onFavicon(request); });
    mWeb.onNotFound([this](AsyncWebServerRequest* request) { showNotFound(request); });
    mWeb.on("/reboot", HTTP_ANY, [this](AsyncWebServerRequest* request) { onReboot(request); });
    mWeb.on("/system", HTTP_ANY, [this](AsyncWebServerRequest* request) { onSystem(request); });

    mWeb.on("/setup", HTTP_GET, [this](AsyncWebServerRequest* request) { onSetup(request); });
    mWeb.on("/wizard", HTTP_GET, [this](AsyncWebServerRequest* request) { onWizard(request); });
    mWeb.on("/generate_204", HTTP_GET,
            [this](AsyncWebServerRequest* request) { onWizard(request); }); // Android captive portal

    mWeb.on("/live", HTTP_ANY, [this](AsyncWebServerRequest* request) { onLive(request); });
#if defined(ENABLE_PLUGIN_HISTORY)
    mWeb.on("/history", HTTP_ANY, [this](AsyncWebServerRequest* request) { onHistory(request); });
#endif
#if defined(ENABLE_PLUGIN_ZEROEXPORT)
    mWeb.on("/zeroexport", HTTP_ANY, [this](AsyncWebServerRequest* request) { onZeroExport(request); });
#endif
#if defined(ENABLE_PLUGIN_POWERMETER)
    mWeb.on("/powermeter", HTTP_ANY, [this](AsyncWebServerRequest* request) { onPowermeter(request); });
#endif
#if defined(ENABLE_PLUGIN_CONSUMER)
    mWeb.on("/consumer", HTTP_ANY, [this](AsyncWebServerRequest* request) { onConsumer(request); });
#endif
#if defined(ENABLE_PLUGIN_BATTERY)
    mWeb.on("/battery", HTTP_ANY, [this](AsyncWebServerRequest* request) { onBattery(request); });
#endif
#if defined(ENABLE_PLUGIN_FORECAST)
    mWeb.on("/forecast", HTTP_ANY, [this](AsyncWebServerRequest* request) { onForecast(request); });
#endif
#if defined(ENABLE_PLUGIN_CASHFLOW)
    mWeb.on("/cashflow", HTTP_ANY, [this](AsyncWebServerRequest* request) { onCashflow(request); });
#endif
#ifdef ENABLE_PROMETHEUS_EP
    mWeb.on("/metrics", HTTP_ANY, [this](AsyncWebServerRequest* request) { showMetrics(request); });
#endif

    mWeb.on("/update", HTTP_GET, [this](AsyncWebServerRequest* request) { onUpdate(request); });
#if defined(ENABLE_IV_FIRMWARE_UPDATE)
    mWeb.on("/api/iv_fwupdate/status", HTTP_GET,
            [this](AsyncWebServerRequest* request) { onInverterFirmwareStatus(request); });
    mWeb.on("/api/iv_fwupdate/preflight", HTTP_POST,
            [this](AsyncWebServerRequest* request) { doInverterFirmwarePreflight(request); });
    mWeb.on("/api/iv_fwupdate/start", HTTP_POST,
            [this](AsyncWebServerRequest* request) { doInverterFirmwareStart(request); });
    mWeb.on("/api/iv_fwupdate/abort", HTTP_POST,
            [this](AsyncWebServerRequest* request) { doInverterFirmwareAbort(request); });
    mWeb.on("/api/iv_fwupdate/clear_recovery", HTTP_POST,
            [this](AsyncWebServerRequest* request) { doInverterFirmwareClearRecovery(request); });
    mWeb.on(
        "/api/iv_fwupdate/upload", HTTP_POST,
        [this](AsyncWebServerRequest* request) { doInverterFirmwareUpload(request); },
        [this](AsyncWebServerRequest* request, String filename, size_t index, uint8_t* data, size_t len, bool final) {
            doInverterFirmwareUploadBody(request, filename, index, data, len, final);
        });
#endif
    mWeb.on(
        "/do_update", HTTP_POST, [this](AsyncWebServerRequest* request) { doUpdate(request); },
        [this](AsyncWebServerRequest* request, String filename, size_t index, uint8_t* data, size_t len, bool final) {
            doUpdateBody(filename, index, data, len, final);
        });

    mWeb.on(
        "/upload", HTTP_POST, [this](AsyncWebServerRequest* request) { doUpload(request); },
        [this](AsyncWebServerRequest* request, String filename, size_t index, uint8_t* data, size_t len, bool final) {
            doUploadBody(filename, index, data, len, final);
        });

    mWeb.on("/serial", HTTP_GET, [this](AsyncWebServerRequest* request) { onSerial(request); });
    mWeb.on("/about", HTTP_GET, [this](AsyncWebServerRequest* request) { onAbout(request); });
    mWeb.on("/debug", HTTP_GET, [this](AsyncWebServerRequest* request) { onDebug(request); });

    this->ws.onEvent([this](AsyncWebSocket* server, AsyncWebSocketClient* client, AwsEventType type, void* arg,
                            uint8_t* data, size_t len) {
        // if (type == WS_EVT_CONNECT) {
        // } else
        if (type == WS_EVT_DISCONNECT) {
            Log.verbose(DebugPrint::Function::Web, "Client disconnected");
            uint32_t idToDelete = client->id();
            webSocket.erase(std::remove_if(webSocket.begin(), webSocket.end(),
                                           [idToDelete](const auto& pair) { return pair.second == idToDelete; }),
                            webSocket.end());
#if defined(FEATURE_WEBSERIAL)
            if (std::none_of(webSocket.begin(), webSocket.end(),
                             [](const auto& pair) { return pair.first == WebsocketType::Console; }))
                this->webSerial.deactivate();
#endif
        } else if (type == WS_EVT_DATA) {
            JsonDocument json;
            DeserializationError error = deserializeJson(json, data, len);
            if (!error) {
                uint32_t clientId       = client->id();
                std::string_view wsType = json["type"].as<std::string_view>();
                if (wsType == "console") {
#if defined(FEATURE_WEBSERIAL)
                    if (std::none_of(webSocket.begin(), webSocket.end(),
                                     [clientId](const auto& pair) { return pair.second == clientId; })) {
                        this->webSerial.activate();
                        webSocket.emplace_back(WebsocketType::Console, clientId);
                        this->ws.text(clientId,
                                      "[{\"level\":\"I\",\"ts\":0,\"func\":\"System\",\"msg\":\"connected\"}]");
                    }
#endif
                } else if (wsType == "console_settings") {
#if defined(FEATURE_WEBSERIAL)
                    if (!json["level"].isNull())
                        Log.setLogLevel(static_cast<DebugPrint::Level>(json["level"].as<uint8_t>()));
                    if (!json["filter"].isNull())
                        Log.setFunctionFilter(json["filter"].as<JsonArray>());
#endif

                } else if (wsType == "command") {
#if defined(FEATURE_WEBSERIAL)
                    if (!json["cmd"].isNull()) {
                        std::string_view cmd = json["cmd"].as<std::string_view>();
                        if (cmd == "reboot") {
                            uint32_t closeId = client->id();
                            Timer.once([this, closeId]() { this->ws.close(closeId); }, 0, "ws close");
                            mApp->setRebootFlag();
                        } else if (cmd.substr(0, 5) == "catch") {
                            uint8_t id   = cmd[5] - '0';
                            Inverter* iv = mSys->findInverterById(id);
                            if (iv && !iv->cmtSearch.active)
                                iv->cmtSearch.start(iv->getRadio()->getChannelRange());
                        }
                    }
#endif

                } else if (wsType == "live") {
                    if (std::none_of(webSocket.begin(), webSocket.end(),
                                     [clientId](const auto& pair) { return pair.second == clientId; })) {
                        webSocket.emplace_back(WebsocketType::Live, clientId);
                        this->ws.text(clientId, "{}");
                        // asynchronous trigger
                        Timer.once([this]() { this->liveSubscriber.getAllData(); }, 0, "web live");
                    }
                } else if (wsType == "dashboard") {
                    if (std::none_of(webSocket.begin(), webSocket.end(),
                                     [clientId](const auto& pair) { return pair.second == clientId; })) {
                        webSocket.emplace_back(WebsocketType::Dashboard, clientId);
                        this->ws.text(clientId, "{}");
                        // asynchronous trigger
                        Timer.once([this]() { this->dashboardSubscriber.getAllData(); }, 0, "web dash");
                    }
                } else if (wsType == "reboot") {
                    uint32_t closeId = client->id();
                    Timer.once([this, closeId]() { this->ws.close(closeId); }, 0, "ws close");
                    mApp->setRebootFlag();
                } else if (wsType == "update") {
                    if (std::none_of(webSocket.begin(), webSocket.end(),
                                     [clientId](const auto& pair) { return pair.second == clientId; })) {
                        webSocket.emplace_back(WebsocketType::Update, clientId);

                        std::string updateUrl = json["url"].as<std::string>();
                        mApp->setUpdateState();
                        this->httpQueue->prepareForOta();

                        this->httpQueue->addOta("http://bin.ahoydtu.de/firmware/" + updateUrl,
                                                [this](uint32_t queueId, int total, const std::string& payload) {
                                                    if (payload.empty())
                                                        return;

                                                    char* endPtr      = nullptr;
                                                    errno             = 0;
                                                    const long parsed = std::strtol(payload.c_str(), &endPtr, 10);
                                                    if (endPtr == payload.c_str() || errno == ERANGE ||
                                                        parsed < INT_MIN || parsed > INT_MAX)
                                                        return;
                                                    int prog = static_cast<int>(parsed);
                                                    if ((this->otaDiff + 30000) < prog) {
                                                        this->wsJson["total"] = total;
                                                        this->wsJson["prog"]  = prog;
                                                        String json;
                                                        serializeJson(this->wsJson, json);
                                                        for (const auto& [type, clientId] : this->webSocket) {
                                                            if (WebsocketType::Update == type)
                                                                this->ws.text(clientId, json);
                                                        }
                                                        this->otaDiff = prog;
                                                    }
                                                });
                    }
                }

#if defined(ENABLE_PLUGIN_HISTORY)
                else if (wsType == "history") {
                    if (std::none_of(webSocket.begin(), webSocket.end(),
                                     [clientId](const auto& pair) { return pair.second == clientId; })) {
                        webSocket.emplace_back(WebsocketType::History, clientId);
                        this->ws.text(clientId, "{}");
                        historyEvent(HistoryData::StorageType::graphPower);
                        historyEvent(HistoryData::StorageType::graphYield);
                    }
                }
#endif
#if defined(ENABLE_PLUGIN_ZEROEXPORT)
                else if (wsType == "ze") {
                    if (std::none_of(webSocket.begin(), webSocket.end(),
                                     [clientId](const auto& pair) { return pair.second == clientId; })) {
                        webSocket.emplace_back(WebsocketType::ZeroExport, clientId);
                        Timer.once([this]() { payloadEventZeroExport(); }, 0, "web ze");
                    }
                }
#endif
#if defined(ENABLE_PLUGIN_POWERMETER)
                else if (wsType == "pm") {
                    if (std::none_of(webSocket.begin(), webSocket.end(),
                                     [clientId](const auto& pair) { return pair.second == clientId; })) {
                        webSocket.emplace_back(WebsocketType::Powermeter, clientId);
                        payloadEventPowermeter();
                    }
                }
#endif
#if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
                else if (wsType == "con") {
                    if (std::none_of(webSocket.begin(), webSocket.end(),
                                     [clientId](const auto& pair) { return pair.second == clientId; })) {
                        webSocket.emplace_back(WebsocketType::Consumer, clientId);
                        payloadEventConsumer();
                    }
                } else if (wsType == "con_act") {
                    ConsumerCfg* cfg = this->con->findCfgById(json[F("id")].as<uint8_t>());
                    if (nullptr != cfg) {
                        cfg->sollwertTsp   = millis();
                        cfg->sollwertValue = json[F("val")].as<uint8_t>();
                    }
                }
#endif
#if defined(ENABLE_PLUGIN_BATTERY)
                else if (wsType == "bat") {
                    if (std::none_of(webSocket.begin(), webSocket.end(),
                                     [clientId](const auto& pair) { return pair.second == clientId; })) {
                        webSocket.emplace_back(WebsocketType::Battery, clientId);
                        payloadEventBattery();
                    }
                }
#endif
#if defined(ENABLE_PLUGIN_FORECAST)
                else if (wsType == "fo") {
                    if (std::none_of(webSocket.begin(), webSocket.end(),
                                     [clientId](const auto& pair) { return pair.second == clientId; })) {
                        webSocket.emplace_back(WebsocketType::Forecast, clientId);
                        payloadEventForecast();
                    }
                }
#endif
#if defined(ENABLE_PLUGIN_CASHFLOW)
                else if (wsType == "cf") {
                    if (std::none_of(webSocket.begin(), webSocket.end(),
                                     [clientId](const auto& pair) { return pair.second == clientId; })) {
                        webSocket.emplace_back(WebsocketType::Cashflow, clientId);
                        payloadEventCashflow();
                    }
                }
#endif
                // client->text("{}");
            }
        }
    });

    mWeb.addHandler(&this->ws);
    mWeb.begin();

    this->ws.textAll("{}");

    Data.subscribe(&this->liveSubscriber);
    Data.subscribe(&this->dashboardSubscriber);

#if defined(FEATURE_WEBSERIAL)
    this->webSerial.setup();
#endif
}

void WebServer::debugLogCallback(const DebugPrint::Level& level, const uint64_t& timestamp,
                                 const DebugPrint::Function& function, const char* msg) {
    if (!this->networkConnected)
        return;

#if defined(FEATURE_WEBSERIAL)
    if (std::none_of(webSocket.begin(), webSocket.end(),
                     [](const auto& pair) { return pair.first == WebsocketType::Console; }))
        return;

    this->webSerial.add(WebSerial::LogMessage(timestamp, level, function, msg));
#endif
}

void WebServer::setNetworkState(bool connected) {
    this->networkConnected = connected;
    this->webSerial.setNetworkState(connected);
}

uint32_t WebServer::loop() {
#if defined(ENABLE_IV_FIRMWARE_UPDATE)
    this->mInverterFirmwareService.loop();
#endif

    uint32_t now = millis();
    if (now - this->wsLastCleanup >= 5000) {
        this->wsLastCleanup = now;
        ws.cleanupClients();
    }
    return 0;
}

void WebServer::lastWill() { ws.closeAll(); }

AsyncWebServer* WebServer::getWebSrvPtr(void) { return &mWeb; }

#if defined(ENABLE_PLUGIN_ZEROEXPORT)
void WebServer::payloadEventZeroExport() {
    xSemaphoreTake(this->wsMutex, portMAX_DELAY);
    this->wsJson.clear();

    JsonArray grpArr = (this->wsJson)[F("groups")].to<JsonArray>();

    this->ze->forEachCfg([grpArr](ZeroExport_Cfg& grp) {
        JsonObject grpObj            = grpArr.add<JsonObject>();
        grpObj["id"]                 = grp.id;
        grpObj["sleep"]              = grp.sleep;
        grpObj["RegelabweichungSum"] = grp.e.Sum;
        grpObj["RegelabweichungL1"]  = grp.e.L1;
        grpObj["RegelabweichungL2"]  = grp.e.L2;
        grpObj["RegelabweichungL3"]  = grp.e.L3;
        // grpObj["powerSum"] = grp.powerSum;
        // grpObj["powerL1"] = grp.powerL1;
        // grpObj["powerL2"] = grp.powerL2;
        // grpObj["powerL3"] = grp.powerL3;
        grpObj["powerSum"] = grp.y.Sum;
        grpObj["powerL1"]  = grp.y.L1;
        grpObj["powerL2"]  = grp.y.L2;
        grpObj["powerL3"]  = grp.y.L3;
    #warning ("TODO")

        JsonArray ivArr = grpObj[F("inverters")].to<JsonArray>();
        grp.loopThroughInverters([ivArr](ZeroExport_Cfg_Inverter* iv) {
            JsonObject ivObj = ivArr.add<JsonObject>();
            //            ivObj[F("limit")] = iv->limit;
            ivObj[F("limit")] = 0;
    #warning ("TODO")
            return true;
        });

        return true;
    });

    String json;
    serializeJson(this->wsJson, json);
    for (const auto& [type, clientId] : this->webSocket) {
        if (WebsocketType::ZeroExport == type)
            this->ws.text(clientId, json);
    }
    xSemaphoreGive(this->wsMutex);
}
#endif

#if defined(ENABLE_PLUGIN_POWERMETER)
void WebServer::payloadEventPowermeter() {
    if (std::none_of(webSocket.begin(), webSocket.end(),
                     [](const auto& pair) { return pair.first == WebsocketType::Powermeter; }))
        return;

    xSemaphoreTake(this->wsMutex, portMAX_DELAY);
    this->wsJson.clear();

    JsonArray cfgArr = (this->wsJson)[F("cfgs")].to<JsonArray>();

    this->pm->forEachCfg([cfgArr](PowermeterCfg& cfg) {
        JsonObject cfgObj     = cfgArr.add<JsonObject>();
        cfgObj[F("id")]       = cfg.id;
        cfgObj[F("powerSum")] = cfg.powerSum;
        cfgObj[F("powerL1")]  = cfg.powerL1;
        cfgObj[F("powerL2")]  = cfg.powerL2;
        cfgObj[F("powerL3")]  = cfg.powerL3;
        cfgObj[F("consum")]   = cfg.consum;
        cfgObj[F("deliver")]  = cfg.deliver;

        return true;
    });

    String json;
    serializeJson(this->wsJson, json);
    for (const auto& [type, clientId] : this->webSocket) {
        if (WebsocketType::Powermeter == type)
            this->ws.text(clientId, json);
    }
    xSemaphoreGive(this->wsMutex);
}
#endif

#if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
void WebServer::payloadEventConsumer() {
    if (std::none_of(webSocket.begin(), webSocket.end(),
                     [](const auto& pair) { return pair.first == WebsocketType::Consumer; }))
        return;

    xSemaphoreTake(this->wsMutex, portMAX_DELAY);
    this->wsJson.clear();

    JsonArray cfgArr = (this->wsJson)[F("cfgs")].to<JsonArray>();

    this->con->forEachCfg([cfgArr](ConsumerCfg& cfg) {
        JsonObject cfgObj          = cfgArr.add<JsonObject>();
        cfgObj[F("id")]            = cfg.id;
        cfgObj[F("sollwertValue")] = cfg.sollwertValue;
        cfgObj[F("istwertValue")]  = cfg.istwertValue;
        cfgObj[F("power")]         = cfg.power;

        return true;
    });

    String json;
    serializeJson(this->wsJson, json);
    for (const auto& [type, clientId] : this->webSocket) {
        if (WebsocketType::Consumer == type)
            this->ws.text(clientId, json);
    }
    xSemaphoreGive(this->wsMutex);
}
#endif

#if defined(ENABLE_PLUGIN_BATTERY)
void WebServer::payloadEventBattery() {
    if (std::none_of(webSocket.begin(), webSocket.end(),
                     [](const auto& pair) { return pair.first == WebsocketType::Battery; }))
        return;

    xSemaphoreTake(this->wsMutex, portMAX_DELAY);
    this->wsJson.clear();

    JsonArray cfgArr = (this->wsJson)[F("cfgs")].to<JsonArray>();

    this->bat->forEachCfg([cfgArr](BatteryCfg& cfg) {
        JsonObject cfgObj         = cfgArr.add<JsonObject>();
        cfgObj[F("id")]           = cfg.id;
        cfgObj[F("valueIsValid")] = cfg.valueIsValid;
        cfgObj[F("state")]        = toBool(cfg.state);
        Log.info(DebugPrint::Function::Battery, "isValid: %d, State: %d", (uint8_t)cfg.valueIsValid,
                 (uint8_t)cfg.state);
        cfgObj[F("SoC")] = cfg.SoC;
        cfgObj[F("U")]   = cfg.U;
        cfgObj[F("P")]   = cfg.P;

        return true;
    });

    String json;
    serializeJson(this->wsJson, json);
    for (const auto& [type, clientId] : this->webSocket) {
        if (WebsocketType::Battery == type)
            this->ws.text(clientId, json);
    }
    xSemaphoreGive(this->wsMutex);
}
#endif

#if defined(ENABLE_PLUGIN_FORECAST)
void WebServer::payloadEventForecast() {
    if (std::none_of(webSocket.begin(), webSocket.end(),
                     [](const auto& pair) { return pair.first == WebsocketType::Forecast; }))
        return;

    xSemaphoreTake(this->wsMutex, portMAX_DELAY);
    this->wsJson.clear();

    JsonArray cfgArr = (this->wsJson)[F("cfgs")].to<JsonArray>();

    this->fc->forEachCfg([cfgArr](Forecast_Cfg& cfg) {
        JsonObject cfgObj   = cfgArr.add<JsonObject>();
        cfgObj[F("id")]     = cfg.id;
        cfgObj[F("from")]   = cfg.from;
        cfgObj[F("to")]     = cfg.to;
        cfgObj[F("toEarn")] = cfg.toEarn;
        cfgObj[F("sum")]    = cfg.sum;
        return true;
    });

    String json;
    serializeJson(this->wsJson, json);
    for (const auto& [type, clientId] : this->webSocket) {
        if (WebsocketType::Forecast == type)
            this->ws.text(clientId, json);
    }
    xSemaphoreGive(this->wsMutex);
}
#endif

#if defined(ENABLE_PLUGIN_CASHFLOW)
void WebServer::payloadEventCashflow() {
    if (std::none_of(webSocket.begin(), webSocket.end(),
                     [](const auto& pair) { return pair.first == WebsocketType::Cashflow; }))
        return;

    xSemaphoreTake(this->wsMutex, portMAX_DELAY);
    this->wsJson.clear();

    JsonArray cfgArr = (this->wsJson)[F("cfgs")].to<JsonArray>();

    this->cf->forEachCfg([cfgArr](CashflowCfg& cfg) {
        JsonObject cfgObj = cfgArr.add<JsonObject>();
        cfgObj[F("id")]   = cfg.id;
    //        cfgObj[F("state")] = cfg.state;
    //        cfgObj[F("mainSwitch")] = cfg.mainSwitch;
    //        cfgObj[F("SoC")] = cfg.SoC;
    //        cfgObj[F("U")] = cfg.U;
    //        cfgObj[F("P")] = cfg.P;
    #warning ("@trick Cashflow WebSocket payloadEventCashflow not implemented yet")

        return true;
    });

    String json;
    serializeJson(this->wsJson, json);
    for (const auto& [type, clientId] : this->webSocket) {
        if (WebsocketType::Cashflow == type)
            this->ws.text(clientId, json);
    }
    xSemaphoreGive(this->wsMutex);
}
#endif

#if defined(ENABLE_PLUGIN_HISTORY)
void WebServer::historyEvent(HistoryData::StorageType type) {
    if (std::none_of(webSocket.begin(), webSocket.end(),
                     [](const auto& pair) { return pair.first == WebsocketType::History; }))
        return;

    xSemaphoreTake(this->wsMutex, portMAX_DELAY);
    this->wsJson.clear();

    JsonObject obj = this->wsJson.to<JsonObject>();
    switch (type) {
        case HistoryData::StorageType::graphPower:
            obj["type"] = "graphPower";
            break;
        case HistoryData::StorageType::graphYield:
            obj["type"] = "graphYield";
            break;
        default:
            obj["type"] = "graphUnknown";
            Log.error(DebugPrint::Function::History, "HistoryData::StorageType unknown.");
            break;
    }

    mApp->getHistoryValues(static_cast<uint8_t>(type), obj);

    String json;
    serializeJson(this->wsJson, json);
    for (const auto& [type, clientId] : this->webSocket) {
        if (WebsocketType::History == type)
            this->ws.text(clientId, json);
    }

    xSemaphoreGive(this->wsMutex);
}
#endif

void WebServer::doUpdateBody(String filename, size_t index, uint8_t* data, size_t len, bool final) {
    if (!index) {
        mApp->setUpdateState();
        this->httpQueue->prepareForOta();
        Log.info(DebugPrint::Function::System, "Update Start: %s", filename.c_str());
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
            Log.info(DebugPrint::Function::System, "Update Success: %uB\n", index + len);
        else
            Update.printError(Serial);
    }
}

void WebServer::doUploadBody(String filename, size_t index, uint8_t* data, size_t len, bool final) {
    if (filename.isEmpty()) {
        Log.error(DebugPrint::Function::System, "no file upload file given!");
        mUploadFail = true;
        mUploadFp.close();
        return;
    }

    if (!index) {
        mUploadFail = false; // reset
        auto lock   = LittleFs::instance().lock(portMAX_DELAY);
        if (lock) {
            mUploadFp = LittleFS.open("/tmp.json", "w");
            if (!mUploadFp) {
                Log.error(DebugPrint::Function::System, "can't open file!");
                mUploadFail = true;
                mUploadFp.close();
            }
        }
    }
    mUploadFp.write(data, len);
    if (final && !mUploadFail) {
        mUploadFp.close();
        char pwd[SettingWifi::MaxPasswordLength];
        strncpy(pwd, mConfig->wifi.stationPwd, SettingSystem::MaxPasswordLength); // backup WiFi PWD
        if (!mApp->readSettings("/tmp.json")) {
            mUploadFail = true;
            Log.error(DebugPrint::Function::System, "upload JSON error!");
        } else {
            {
                auto lock = LittleFs::instance().lock(portMAX_DELAY);
                if (lock)
                    LittleFS.remove("/tmp.json");
            }
            strncpy(mConfig->wifi.stationPwd, pwd, SettingWifi::MaxPasswordLength); // restore WiFi PWD
            mApp->saveSettings(true);
        }

        if (!mUploadFail)
            Log.info(DebugPrint::Function::System, "upload finished!");
    }
}

bool WebServer::checkProtection(AsyncWebServerRequest* request) {
    if (mApp->isProtected(request->client()->remoteIP().toString().c_str(), "", true)) {
        if ((mConfig->sys.protectionMask & SettingSystem::ProtectionMaskIndex) != SettingSystem::ProtectionMaskIndex) {
            request->redirect(F("/index"));
            return true;
        } else if ((mConfig->sys.protectionMask & SettingSystem::ProtectionMaskLive) !=
                   SettingSystem::ProtectionMaskLive) {
            request->redirect(F("/live"));
            return true;
        } else if ((mConfig->sys.protectionMask & SettingSystem::ProtectionMaskHistory) !=
                   SettingSystem::ProtectionMaskHistory) {
            request->redirect(F("/history"));
            return true;
        } else if ((mConfig->sys.protectionMask & SettingSystem::ProtectionMaskSerial) !=
                   SettingSystem::ProtectionMaskSerial) {
            request->redirect(F("/serial"));
            return true;
        } else if ((mConfig->sys.protectionMask & SettingSystem::ProtectionMaskSystem) !=
                   SettingSystem::ProtectionMaskSystem) {
            request->redirect(F("/system"));
            return true;
        } else {
            request->redirect(F("/login"));
            return true;
        }
    }

    return false;
}

void WebServer::getPage(AsyncWebServerRequest* request, uint16_t mask, const uint8_t* zippedHtml, uint32_t len) {
    if (CHECK_MASK(mConfig->sys.protectionMask, mask))
        if (checkProtection(request))
            return;

    AsyncWebServerResponse* response = beginResponse(request, 200, F("text/html; charset=UTF-8"), zippedHtml, len);
    response->addHeader(F("Content-Encoding"), "gzip");
    response->addHeader(F("content-type"), "text/html; charset=UTF-8");
    if (request->hasParam("v"))
        response->addHeader(F("Cache-Control"), F("max-age=604800"));
    request->send(response);
}

void WebServer::onUpdate(AsyncWebServerRequest* request) {
    getPage(request, SettingSystem::ProtectionMaskUpdate, update_html, update_html_len);
}

void WebServer::doUpdate(AsyncWebServerRequest* request) {
    String txt;
    if (Update.hasError())
        txt = "failed";
    else
        txt = "success";

    AsyncWebServerResponse* response = request->beginResponse(200, F("text/plain"), txt);
    response->addHeader("Connection", "close");
    request->send(response);
}

void WebServer::doUpload(AsyncWebServerRequest* request) {
    String txt;
    if (mUploadFail)
        txt = "failed";
    else
        txt = "success";

    AsyncWebServerResponse* response = request->beginResponse(200, F("text/plain"), txt);
    response->addHeader("Connection", "close");
    request->send(response);
}

void WebServer::onIndex(AsyncWebServerRequest* request, bool checkAp) {
    if (!mApp->isNetworkConnected([](String ip) {}) && checkAp) {
        onWizard(request);
        return;
    }
    getPage(request, SettingSystem::ProtectionMaskIndex, index_html, index_html_len);
}

void WebServer::onLogin(AsyncWebServerRequest* request) {
    Log.verbose(DebugPrint::Function::Web, "onLogin");

    if (request->args() > 0) {
        if (mConfig->sys.adminPwd.compare(request->arg("pwd").c_str()) == 0) {
            mApp->unlock(request->client()->remoteIP().toString().c_str(), true);
            request->redirect("/index");
            return;
        } else {
            Inverter* iv = mSys->findInverterById(0);
            if (nullptr != iv) {
                String arg = request->arg("pwd");
                arg.toLowerCase();
                if (String(iv->info.serial.u64, HEX) == arg.c_str()) {
                    mApp->unlock(request->client()->remoteIP().toString().c_str(), true);
                    request->redirect("/index");
                    return;
                }
            }
        }
    }

    AsyncWebServerResponse* response =
        beginResponse(request, 200, F("text/html; charset=UTF-8"), login_html, login_html_len);
    response->addHeader(F("Content-Encoding"), "gzip");
    request->send(response);
}

void WebServer::onLogout(AsyncWebServerRequest* request) {
    Log.verbose(DebugPrint::Function::Web, "onLogout");

    checkProtection(request);
    mApp->lock(true);

    AsyncWebServerResponse* response =
        beginResponse(request, 200, F("text/html; charset=UTF-8"), visualization_html, visualization_html_len);
    response->addHeader(F("Content-Encoding"), "gzip");
    request->send(response);
}

void WebServer::onColor(AsyncWebServerRequest* request) {
    Log.verbose(DebugPrint::Function::Web, "onColor");

    // cookie of the browser overrides the device setting
    const bool dark = themeIsDark(request, mConfig->sys.darkMode);

    // No max-age but revalidation: the ETag differs per theme and per build, so a
    // theme change or a new version always delivers the right file, otherwise a
    // tiny "304 Not Modified" is sent.
    const String etag = "\"" + String(VERSION_STRING) + "-" + String(AUTO_GIT_HASH) + (dark ? "-d\"" : "-b\"");

    AsyncWebServerResponse* response;
    if (etag == request->header("If-None-Match")) {
        response = request->beginResponse(304);
    } else {
        if (dark)
            response = beginResponse(request, 200, F("text/css"), colorDark_css, colorDark_css_len);
        else
            response = beginResponse(request, 200, F("text/css"), colorBright_css, colorBright_css_len);
        response->addHeader(F("Content-Encoding"), "gzip");
    }
    response->addHeader(F("ETag"), etag);
    response->addHeader(F("Cache-Control"), F("no-cache"));
    request->send(response);
}

void WebServer::onCss(AsyncWebServerRequest* request) {
    Log.verbose(DebugPrint::Function::Web, "onCss");
    AsyncWebServerResponse* response = beginResponse(request, 200, F("text/css"), style_css, style_css_len);
    response->addHeader(F("Content-Encoding"), "gzip");
    if (request->hasParam("v")) {
        response->addHeader(F("Cache-Control"), F("max-age=604800"));
    }
    request->send(response);
}

void WebServer::onApiJs(AsyncWebServerRequest* request) {
    AsyncWebServerResponse* response = beginResponse(request, 200, F("text/javascript"), api_js, api_js_len);
    response->addHeader(F("Content-Encoding"), "gzip");
    if (request->hasParam("v"))
        response->addHeader(F("Cache-Control"), F("max-age=604800"));
    request->send(response);
}

void WebServer::onGridInfoJson(AsyncWebServerRequest* request) {
    AsyncWebServerResponse* response =
        beginResponse(request, 200, F("application/json; charset=utf-8"), grid_info_json, grid_info_json_len);
    response->addHeader(F("Content-Encoding"), "gzip");
    if (request->hasParam("v"))
        response->addHeader(F("Cache-Control"), F("max-age=604800"));
    request->send(response);
}

void WebServer::onZonesJson(AsyncWebServerRequest* request) {
    AsyncWebServerResponse* response =
        beginResponse(request, 200, F("application/json; charset=utf-8"), zones_json, zones_json_len);
    response->addHeader(F("Content-Encoding"), "gzip");
    if (request->hasParam("v"))
        response->addHeader(F("Cache-Control"), F("max-age=604800"));
    request->send(response);
}

void WebServer::onFavicon(AsyncWebServerRequest* request) {
    static const char favicon_type[] PROGMEM = "image/x-icon";
    AsyncWebServerResponse* response         = beginResponse(request, 200, favicon_type, favicon_ico, favicon_ico_len);
    response->addHeader(F("Content-Encoding"), "gzip");
    response->addHeader(F("Cache-Control"), F("max-age=604800"));
    request->send(response);
}

void WebServer::showNotFound(AsyncWebServerRequest* request) {
    checkProtection(request);
    // DBGPRINTLN(request->url());
    request->redirect("/wizard");
}

void WebServer::onReboot(AsyncWebServerRequest* request) {
    mApp->setRebootFlag();
    AsyncWebServerResponse* response =
        beginResponse(request, 200, F("text/html; charset=UTF-8"), system_html, system_html_len);
    response->addHeader(F("Content-Encoding"), "gzip");
    request->send(response);
}

void WebServer::showHtml(AsyncWebServerRequest* request) {
    checkProtection(request);

    AsyncWebServerResponse* response =
        beginResponse(request, 200, F("text/html; charset=UTF-8"), system_html, system_html_len);
    response->addHeader(F("Content-Encoding"), "gzip");
    request->send(response);
}

void WebServer::onSetup(AsyncWebServerRequest* request) {
    getPage(request, SettingSystem::ProtectionMaskSetup, setup_html, setup_html_len);
}

void WebServer::onWizard(AsyncWebServerRequest* request) {
#if defined(ETHERNET)
    if (mConfig->eth.enabled) {
        getPage(request, SettingSystem::ProtectionMaskIndex, index_html, index_html_len);
        return;
    }
#endif

    AsyncWebServerResponse* response =
        beginResponse(request, 200, F("text/html; charset=UTF-8"), wizard_html, wizard_html_len);
    response->addHeader(F("Content-Encoding"), "gzip");
    response->addHeader(F("content-type"), "text/html; charset=UTF-8");
    request->send(response);
}

void WebServer::onLive(AsyncWebServerRequest* request) {
    getPage(request, SettingSystem::ProtectionMaskLive, visualization_html, visualization_html_len);
}

#if defined(ENABLE_PLUGIN_HISTORY)
void WebServer::onHistory(AsyncWebServerRequest* request) {
    getPage(request, SettingSystem::ProtectionMaskHistory, history_html, history_html_len);
}
#endif

#if defined(ENABLE_PLUGIN_ZEROEXPORT)
void WebServer::onZeroExport(AsyncWebServerRequest* request) {
    getPage(request, SettingSystem::ProtectionMaskLive, zeroexport_html, zeroexport_html_len);
}
#endif

#if defined(ENABLE_PLUGIN_POWERMETER)
void WebServer::onPowermeter(AsyncWebServerRequest* request) {
    getPage(request, SettingSystem::ProtectionMaskLive, powermeter_html, powermeter_html_len);
}
#endif

#if defined(ENABLE_PLUGIN_CONSUMER)
void WebServer::onConsumer(AsyncWebServerRequest* request) {
    getPage(request, SettingSystem::ProtectionMaskLive, consumer_html, consumer_html_len);
}
#endif

#if defined(ENABLE_PLUGIN_BATTERY)
void WebServer::onBattery(AsyncWebServerRequest* request) {
    getPage(request, SettingSystem::ProtectionMaskLive, battery_html, battery_html_len);
}
#endif

#if defined(ENABLE_PLUGIN_FORECAST)
void WebServer::onForecast(AsyncWebServerRequest* request) {
    getPage(request, SettingSystem::ProtectionMaskLive, forecast_html, forecast_html_len);
}
#endif

#if defined(ENABLE_PLUGIN_CASHFLOW)
void WebServer::onCashflow(AsyncWebServerRequest* request) {
    getPage(request, SettingSystem::ProtectionMaskLive, cashflow_html, cashflow_html_len);
}
#endif

void WebServer::onAbout(AsyncWebServerRequest* request) {
    AsyncWebServerResponse* response =
        beginResponse(request, 200, F("text/html; charset=UTF-8"), about_html, about_html_len);
    response->addHeader(F("Content-Encoding"), "gzip");
    response->addHeader(F("content-type"), "text/html; charset=UTF-8");
    if (request->hasParam("v")) {
        response->addHeader(F("Cache-Control"), F("max-age=604800"));
    }

    request->send(response);
}

void WebServer::onDebug(AsyncWebServerRequest* request) {
    AsyncWebServerResponse* response = request->beginResponse(200, F("text/html; charset=UTF-8"), "ok");
    /*if(request->hasParam("n")) {
        messNum = request->getParam("n")->value().toInt();
        Timer.resetTickerByName("mess");

        Timer.everySec([this]() {
            for(int i = 0; i < messNum; i++) {
                Log.info(DebugPrint::Function::System, "Long debug Log-Message to check webserial or stress it ...
    number #%3d", i); yield();
            }
        }, "mess");
    }*/
    request->send(response);
}

void WebServer::onSerial(AsyncWebServerRequest* request) {
    getPage(request, SettingSystem::ProtectionMaskSerial, serial_html, serial_html_len);
}

void WebServer::onSystem(AsyncWebServerRequest* request) {
    getPage(request, SettingSystem::ProtectionMaskSystem, system_html, system_html_len);
}

AsyncWebServerResponse* WebServer::beginResponse(AsyncWebServerRequest* request, int code, const String& contentType,
                                                 const uint8_t* content, size_t len, AwsTemplateProcessor callback) {
#if defined(ESP32)
    return request->beginResponse(code, contentType, content, len);
#else
    return request->beginResponse_P(code, contentType, content, len);
#endif
}

void WebServer::onInverterUpdate(std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data) {
    // check if websocket is active
    if (this->webSocket.end() == std::find_if(this->webSocket.begin(), this->webSocket.end(), [](const auto& pair) {
            return ((pair.first == WebsocketType::Live) || (pair.first == WebsocketType::ZeroExport));
        }))
        return;

    xSemaphoreTake(this->wsMutex, portMAX_DELAY);
    auto it = data.begin();
    while (it != data.end()) {
        this->wsJson.clear();
        JsonObject dataObj = this->wsJson["data"].to<JsonObject>();
        size_t entries     = 0;

        while (it != data.end()) {
            if (entries > 100) { // ~1.5kB junks
                this->wsJson["junked"] = true;
                break; // interrupt, send json
            }

            const auto& [topic, point] = *it;

            String idKey = String(topic.index);
            if (topic.category == static_cast<uint8_t>(DataManagement::SubscriptionTopic::Category::InverterSum))
                idKey = "total";

            JsonArray idArray;
            if (dataObj[idKey].isNull())
                idArray = dataObj[idKey].to<JsonArray>();
            else
                idArray = dataObj[idKey].as<JsonArray>();

            JsonArray e = idArray.add<JsonArray>();
            e.add(topic.field);
            e.add(topic.subCategory);
            e.add(round(point.value * 1000) / 1000.0);

            if ((topic.field == static_cast<uint8_t>(AhoyLib::InverterField::MaxTemperature)) ||
                (topic.field == static_cast<uint8_t>(AhoyLib::InverterField::MaxPower)) ||
                (topic.field == static_cast<uint8_t>(AhoyLib::InverterField::LastHeartbeat))) {
                e.add(point.lastChangeTimestamp);
            }

            ++entries;
            ++it;
        }
        addRadioQuality(this->wsJson.as<JsonObject>(), this->mSys);
        yield();

        String json;
        serializeJson(this->wsJson, json);
        for (const auto& [type, clientId] : this->webSocket) {
            if (WebsocketType::Live == type)
                this->ws.text(clientId, json);
        }
    }

    xSemaphoreGive(this->wsMutex);

#if defined(ENABLE_PLUGIN_ZEROEXPORT)
    payloadEventZeroExport();
#endif
}

void WebServer::onDashboardUpdate(std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data) {
    // check if websocket is active
    if (this->webSocket.end() == std::find_if(this->webSocket.begin(), this->webSocket.end(),
                                              [](const auto& pair) { return pair.first == WebsocketType::Dashboard; }))
        return;

    if (data.size() == 0)
        return;

    xSemaphoreTake(this->wsMutex, portMAX_DELAY);

    this->wsJson.clear();
    for (auto& [topic, point] : data) {
        char key[16];
        char type = 'h'; // heartbeat, default
        if (topic.field == (uint8_t)AhoyLib::InverterField::Power)
            type = 'p';
        else if (topic.field == (uint8_t)AhoyLib::InverterField::YieldDay)
            type = 'y';
        else if (topic.field == (uint8_t)AhoyLib::InverterField::PowerState)
            type = 's';

        snprintf(key, sizeof(key), "%c%.d", type, topic.index);

        if (type != 'h')
            this->wsJson[key] = round(point.value * 1000) / 1000.0;
        else
            this->wsJson[key] = point.lastChangeTimestamp;
    }

    addRadioQuality(this->wsJson.as<JsonObject>(), this->mSys);

    String json;
    serializeJson(this->wsJson, json);
    for (const auto& [type, clientId] : this->webSocket) {
        if (WebsocketType::Dashboard == type)
            this->ws.text(clientId, json);
    }

    xSemaphoreGive(this->wsMutex);
}

#if defined(ENABLE_IV_FIRMWARE_UPDATE)
namespace {
const char* fwGenerationName(AhoyLib::Generation generation) {
    switch (generation) {
        case AhoyLib::Generation::MI:
            return "MI";
        case AhoyLib::Generation::HM:
            return "HM";
        case AhoyLib::Generation::HMS:
            return "HMS";
        case AhoyLib::Generation::HMT:
            return "HMT";
        case AhoyLib::Generation::MIT:
            return "MIT";
        default:
            return "UNKNOWN";
    }
}

const char* fwRadioName(Radio::Type radio) {
    switch (radio) {
        case Radio::Type::NRF:
            return "NRF24";
        case Radio::Type::CMT:
            return "CMT2300A";
        default:
            return "UNKNOWN";
    }
}

const esp_partition_t* inactiveInverterFirmwarePartition() {
    const esp_partition_t* running = esp_ota_get_running_partition();
    if (nullptr == running)
        return nullptr;
    const esp_partition_t* target = esp_ota_get_next_update_partition(running);
    if (nullptr == target || target == running || ESP_PARTITION_TYPE_APP != target->type)
        return nullptr;
    return target;
}
} // namespace

void WebServer::onInverterFirmwareStatus(AsyncWebServerRequest* request) {
    if (CHECK_MASK(mConfig->sys.protectionMask, SettingSystem::ProtectionMaskUpdate))
        if (checkProtection(request))
            return;

    JsonDocument json;
    json["state"]                           = AhoyLib::HmFirmware::Service::stateName(mInverterFirmwareService.state());
    json["error"]                           = AhoyLib::HmFirmware::Service::errorName(mInverterFirmwareService.error());
    json["active"]                          = mInverterFirmwareService.active();
    json["inverter"]                        = mInverterFirmwareService.inverterId();
    json["progress"]                        = mInverterFirmwareService.progressPercent();
    json["bytes"]                           = mInverterFirmwareService.bytesDone();
    json["total"]                           = mInverterFirmwareService.bytesTotal();
    json["rows"]                            = mInverterFirmwareService.rowsCompleted();
    json["attempt"]                         = mInverterFirmwareService.rowAttempt();
    json["duration_sec"]                    = mInverterFirmwareService.durationSec();
    json["uploaded"]                        = mInverterFirmwareUploadBytes;
    json["upload_name"]                     = mInverterFirmwareUploadName;
    const bool usingPsram                   = nullptr != mInverterFirmwareUploadPsram;
    const esp_partition_t* storagePartition = nullptr != mInverterFirmwareUploadPartition
                                                  ? mInverterFirmwareUploadPartition
                                                  : inactiveInverterFirmwarePartition();
    const size_t partitionCapacity = nullptr != storagePartition
                                         ? (storagePartition->size < AhoyLib::HmFirmware::Service::MaxFirmwareFileSize
                                                ? storagePartition->size
                                                : AhoyLib::HmFirmware::Service::MaxFirmwareFileSize)
                                         : 0;
    const size_t largestPsram =
        psramFound() ? heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) : 0;
    const size_t psramCapacity = largestPsram < AhoyLib::HmFirmware::Service::MaxFirmwareFileSize
                                     ? largestPsram
                                     : AhoyLib::HmFirmware::Service::MaxFirmwareFileSize;
    const bool preferPsram     = usingPsram || psramCapacity > 0;
    json["storage"]            = preferPsram ? "psram" : "inactive_app";
    json["storage_ready"]      = preferPsram || nullptr != storagePartition;
    json["storage_capacity"]   = static_cast<uint32_t>(usingPsram ? mInverterFirmwareUploadCapacity
                                                                  : (preferPsram ? psramCapacity : partitionCapacity));
    json["storage_partition"]  = preferPsram ? "PSRAM" : (nullptr != storagePartition ? storagePartition->label : "");
    json["recovery_pending"]   = mInverterFirmwareService.recoveryPending();
    const bool uploadAvailable = mInverterFirmwareUploadBytes > 0;
    const bool preflightAvailable   = uploadAvailable && mInverterFirmwareService.preflightOk();
    json["preflight_ok"]            = preflightAvailable;
    json["preflight_records"]       = preflightAvailable ? mInverterFirmwareService.preflightRecords() : 0;
    json["preflight_data_bytes"]    = preflightAvailable ? mInverterFirmwareService.preflightDataBytes() : 0;
    json["preflight_first_address"] = preflightAvailable ? mInverterFirmwareService.preflightFirstAddress() : 0;
    json["preflight_last_address"]  = preflightAvailable ? mInverterFirmwareService.preflightLastAddress() : 0;
    json["preflight_error_line"]    = uploadAvailable ? mInverterFirmwareService.preflightErrorLine() : 0;

    String out;
    serializeJson(json, out);
    // Keep a successfully uploaded image available after Error/Aborted so the
    // same firmware can be started again without another upload. Free staging
    // storage automatically only after a completed firmware update.
    const bool releaseFinishedUpload =
        mInverterFirmwareUploadStarted &&
        AhoyLib::HmFirmware::Service::State::Completed == mInverterFirmwareService.state();
    request->send(200, F("application/json; charset=UTF-8"), out);
    if (releaseFinishedUpload) {
        resetInverterFirmwareUpload();
        mInverterFirmwareUploadName = String();
    }
}

void WebServer::doInverterFirmwareUpload(AsyncWebServerRequest* request) {
    if (CHECK_MASK(mConfig->sys.protectionMask, SettingSystem::ProtectionMaskUpdate))
        if (checkProtection(request))
            return;

    JsonDocument json;
    json["ok"]    = !mInverterFirmwareUploadFail && mInverterFirmwareUploadBytes > 0;
    json["bytes"] = mInverterFirmwareUploadBytes;
    json["name"]  = mInverterFirmwareUploadName;
    if (mInverterFirmwareUploadFail)
        json["error"] = mInverterFirmwareUploadError.isEmpty() ? "upload_failed" : mInverterFirmwareUploadError;
    else if (0 == mInverterFirmwareUploadBytes)
        json["error"] = "empty_file";

    String out;
    serializeJson(json, out);
    request->send(mInverterFirmwareUploadFail ? 400 : 200, F("application/json; charset=UTF-8"), out);
}

bool WebServer::beginInverterFirmwareUpload(size_t expectedSize) {
    if (mInverterFirmwareUploadHandleActive) {
        esp_ota_abort(mInverterFirmwareUploadHandle);
        mInverterFirmwareUploadHandleActive = false;
        mInverterFirmwareUploadHandle       = 0;
    }

    if (nullptr != mInverterFirmwareUploadPsram) {
        heap_caps_free(mInverterFirmwareUploadPsram);
        mInverterFirmwareUploadPsram = nullptr;
    }

    mInverterFirmwareUploadPartition = nullptr;
    mInverterFirmwareUploadCapacity  = 0;
    mInverterFirmwareUploadBytes     = 0;

    // Prefer external PSRAM, but reserve only the actual HEX file size supplied
    // by the web UI. If the size is unknown or allocation fails, use the
    // inactive APP partition as the proven fallback.
    if (psramFound() && expectedSize > 0 && expectedSize <= AhoyLib::HmFirmware::Service::MaxFirmwareFileSize) {
        const size_t largestPsram = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (largestPsram >= expectedSize) {
            mInverterFirmwareUploadPsram =
                static_cast<uint8_t*>(heap_caps_malloc(expectedSize, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
            if (nullptr != mInverterFirmwareUploadPsram) {
                mInverterFirmwareUploadCapacity = expectedSize;
                Log.info(DebugPrint::Function::Inverter, "FW upload storage: PSRAM capacity=%lu free=%lu largest=%lu",
                         static_cast<unsigned long>(mInverterFirmwareUploadCapacity),
                         static_cast<unsigned long>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)),
                         static_cast<unsigned long>(largestPsram));
                return true;
            }
        }
        Log.warn(DebugPrint::Function::Inverter,
                 "FW upload: PSRAM unavailable for %lu bytes (free=%lu largest=%lu), using inactive APP fallback",
                 static_cast<unsigned long>(expectedSize),
                 static_cast<unsigned long>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)),
                 static_cast<unsigned long>(largestPsram));
    } else if (psramFound() && 0 == expectedSize) {
        Log.warn(DebugPrint::Function::Inverter, "FW upload: file size header missing, using inactive APP fallback");
    }

    const esp_partition_t* target = inactiveInverterFirmwarePartition();
    if (nullptr == target) {
        mInverterFirmwareUploadError = "inactive_app_unavailable";
        return false;
    }

    const size_t capacity = target->size < AhoyLib::HmFirmware::Service::MaxFirmwareFileSize
                                ? target->size
                                : AhoyLib::HmFirmware::Service::MaxFirmwareFileSize;
    if (0 == capacity) {
        mInverterFirmwareUploadError = "inactive_app_too_small";
        return false;
    }

    const esp_err_t err = esp_ota_begin(target, capacity, &mInverterFirmwareUploadHandle);
    if (ESP_OK != err) {
        Log.error(DebugPrint::Function::Inverter, "FW upload: esp_ota_begin partition=%s size=%lu failed err=%d",
                  target->label, static_cast<unsigned long>(capacity), static_cast<int>(err));
        mInverterFirmwareUploadError = "inactive_app_begin_failed";
        return false;
    }

    mInverterFirmwareUploadPartition    = target;
    mInverterFirmwareUploadCapacity     = capacity;
    mInverterFirmwareUploadHandleActive = true;
    Log.info(DebugPrint::Function::Inverter,
             "FW upload storage: inactive APP fallback partition=%s offset=0x%08lX capacity=%lu", target->label,
             static_cast<unsigned long>(target->address), static_cast<unsigned long>(capacity));
    return true;
}

void WebServer::resetInverterFirmwareUpload() {
    if (mInverterFirmwareUploadHandleActive) {
        esp_ota_abort(mInverterFirmwareUploadHandle);
        mInverterFirmwareUploadHandleActive = false;
        mInverterFirmwareUploadHandle       = 0;
    }
    if (nullptr != mInverterFirmwareUploadPsram) {
        heap_caps_free(mInverterFirmwareUploadPsram);
        mInverterFirmwareUploadPsram = nullptr;
    }
    mInverterFirmwareUploadPartition = nullptr;
    mInverterFirmwareUploadStarted   = false;
    mInverterFirmwareUploadCapacity  = 0;
    mInverterFirmwareUploadBytes     = 0;
}

void WebServer::doInverterFirmwareUploadBody(AsyncWebServerRequest* request, String filename, size_t index,
                                             uint8_t* data, size_t len, bool final) {
    if (0 == index) {
        mInverterFirmwareUploadFail  = false;
        mInverterFirmwareUploadError = String();
        resetInverterFirmwareUpload();
        mInverterFirmwareUploadName = filename;
        mInverterFirmwareService.invalidatePreflight();

        String lower = filename;
        lower.toLowerCase();
        if (filename.isEmpty() || !lower.endsWith(".hex") || mInverterFirmwareService.active() ||
            mInverterFirmwareService.recoveryPending()) {
            mInverterFirmwareUploadFail  = true;
            mInverterFirmwareUploadError = "upload_rejected";
            return;
        }
        size_t expectedSize = 0;
        if (request->hasHeader("X-Firmware-Size")) {
            const String value = request->getHeader("X-Firmware-Size")->value();
            expectedSize       = static_cast<size_t>(value.toInt());
        }
        if (expectedSize > AhoyLib::HmFirmware::Service::MaxFirmwareFileSize) {
            mInverterFirmwareUploadFail  = true;
            mInverterFirmwareUploadError = "firmware_too_large";
            return;
        }
        if (!beginInverterFirmwareUpload(expectedSize)) {
            mInverterFirmwareUploadFail = true;
            if (mInverterFirmwareUploadError.isEmpty())
                mInverterFirmwareUploadError = "inactive_app_unavailable";
            return;
        }
    }

    if (!mInverterFirmwareUploadFail) {
        const size_t requiredBytes = index + len;
        if (index != mInverterFirmwareUploadBytes) {
            mInverterFirmwareUploadFail  = true;
            mInverterFirmwareUploadError = "upload_offset_mismatch";
        } else if (requiredBytes > AhoyLib::HmFirmware::Service::MaxFirmwareFileSize ||
                   requiredBytes > mInverterFirmwareUploadCapacity) {
            mInverterFirmwareUploadFail  = true;
            mInverterFirmwareUploadError = "firmware_too_large";
        } else if (nullptr == mInverterFirmwareUploadPsram &&
                   (nullptr == mInverterFirmwareUploadPartition || !mInverterFirmwareUploadHandleActive)) {
            mInverterFirmwareUploadFail  = true;
            mInverterFirmwareUploadError = "inactive_app_unavailable";
        } else if (len > 0) {
            if (nullptr != mInverterFirmwareUploadPsram) {
                memcpy(mInverterFirmwareUploadPsram + index, data, len);
                mInverterFirmwareUploadBytes = requiredBytes;
            } else {
                const esp_err_t err = esp_ota_write_with_offset(mInverterFirmwareUploadHandle, data, len, index);
                if (ESP_OK != err) {
                    Log.error(DebugPrint::Function::Inverter,
                              "FW upload: partition write failed partition=%s offset=%lu len=%u err=%d",
                              mInverterFirmwareUploadPartition->label, static_cast<unsigned long>(index),
                              static_cast<unsigned>(len), static_cast<int>(err));
                    mInverterFirmwareUploadFail  = true;
                    mInverterFirmwareUploadError = "inactive_app_write_failed";
                } else {
                    mInverterFirmwareUploadBytes = requiredBytes;
                }
            }
        }
    }

    if (final) {
        if (mInverterFirmwareUploadFail) {
            resetInverterFirmwareUpload();
        } else {
            Log.info(DebugPrint::Function::Inverter, "FW upload complete: storage=%s bytes=%lu",
                     nullptr != mInverterFirmwareUploadPsram
                         ? "PSRAM"
                         : (mInverterFirmwareUploadPartition ? mInverterFirmwareUploadPartition->label : "?"),
                     static_cast<unsigned long>(mInverterFirmwareUploadBytes));
        }
    }
}

void WebServer::doInverterFirmwarePreflight(AsyncWebServerRequest* request) {
    if (CHECK_MASK(mConfig->sys.protectionMask, SettingSystem::ProtectionMaskUpdate))
        if (checkProtection(request))
            return;

    JsonDocument json;
    if (!request->hasParam("id")) {
        json["ok"]    = false;
        json["error"] = "inverter_required";
    } else if (0 == mInverterFirmwareUploadBytes ||
               (nullptr == mInverterFirmwareUploadPsram && nullptr == mInverterFirmwareUploadPartition)) {
        json["ok"]    = false;
        json["error"] = "firmware_not_uploaded";
    } else {
        const uint8_t id = static_cast<uint8_t>(request->getParam("id")->value().toInt());
        const bool ok =
            nullptr != mInverterFirmwareUploadPsram
                ? mInverterFirmwareService.preflight(id, mInverterFirmwareUploadPsram, mInverterFirmwareUploadBytes)
                : mInverterFirmwareService.preflight(id, mInverterFirmwareUploadPartition,
                                                     mInverterFirmwareUploadBytes);
        json["ok"]            = ok;
        json["error"]         = AhoyLib::HmFirmware::Service::errorName(mInverterFirmwareService.error());
        json["records"]       = mInverterFirmwareService.preflightRecords();
        json["data_bytes"]    = mInverterFirmwareService.preflightDataBytes();
        json["first_address"] = mInverterFirmwareService.preflightFirstAddress();
        json["last_address"]  = mInverterFirmwareService.preflightLastAddress();
        json["error_line"]    = mInverterFirmwareService.preflightErrorLine();
    }

    String out;
    serializeJson(json, out);
    request->send(json["ok"].as<bool>() ? 200 : 400, F("application/json; charset=UTF-8"), out);
}

void WebServer::doInverterFirmwareStart(AsyncWebServerRequest* request) {
    Log.info(DebugPrint::Function::Inverter, "FW API start request");

    if (CHECK_MASK(mConfig->sys.protectionMask, SettingSystem::ProtectionMaskUpdate)) {
        if (checkProtection(request)) {
            Log.warn(DebugPrint::Function::Inverter, "FW API start rejected: protection");
            return;
        }
    }

    JsonDocument json;
    if (!request->hasParam("id") || !request->hasParam("confirm") || request->getParam("confirm")->value() != "FLASH") {
        json["ok"]    = false;
        json["error"] = "confirmation_required";
        Log.warn(DebugPrint::Function::Inverter, "FW API start rejected: confirmation_required");
    } else if (0 == mInverterFirmwareUploadBytes ||
               (nullptr == mInverterFirmwareUploadPsram && nullptr == mInverterFirmwareUploadPartition)) {
        json["ok"]    = false;
        json["error"] = "firmware_not_uploaded";
        Log.warn(DebugPrint::Function::Inverter, "FW API start rejected: firmware_not_uploaded");
    } else {
        const uint8_t id = static_cast<uint8_t>(request->getParam("id")->value().toInt());
        Log.info(DebugPrint::Function::Inverter, "FW API start iv=%u bytes=%lu storage=%s", static_cast<unsigned>(id),
                 static_cast<unsigned long>(mInverterFirmwareUploadBytes),
                 nullptr != mInverterFirmwareUploadPsram ? "PSRAM" : "inactive_app");
        const bool ok =
            nullptr != mInverterFirmwareUploadPsram
                ? mInverterFirmwareService.start(id, mInverterFirmwareUploadPsram, mInverterFirmwareUploadBytes)
                : mInverterFirmwareService.start(id, mInverterFirmwareUploadPartition, mInverterFirmwareUploadBytes);
        json["ok"]    = ok;
        json["error"] = AhoyLib::HmFirmware::Service::errorName(mInverterFirmwareService.error());
        if (ok) {
            mInverterFirmwareUploadStarted = true;
            Log.info(DebugPrint::Function::Inverter, "FW API start accepted iv=%u", static_cast<unsigned>(id));
        } else
            Log.warn(DebugPrint::Function::Inverter, "FW API start rejected by service: %s",
                     AhoyLib::HmFirmware::Service::errorName(mInverterFirmwareService.error()));
    }

    String out;
    serializeJson(json, out);
    request->send(json["ok"].as<bool>() ? 200 : 400, F("application/json; charset=UTF-8"), out);
}

void WebServer::doInverterFirmwareAbort(AsyncWebServerRequest* request) {
    if (CHECK_MASK(mConfig->sys.protectionMask, SettingSystem::ProtectionMaskUpdate))
        if (checkProtection(request))
            return;

    mInverterFirmwareService.abort();
    resetInverterFirmwareUpload();
    request->send(200, F("application/json; charset=UTF-8"), "{\"ok\":true}");
}

void WebServer::doInverterFirmwareClearRecovery(AsyncWebServerRequest* request) {
    if (CHECK_MASK(mConfig->sys.protectionMask, SettingSystem::ProtectionMaskUpdate))
        if (checkProtection(request))
            return;

    const bool ok = mInverterFirmwareService.clearRecovery();
    request->send(ok ? 200 : 500, F("application/json; charset=UTF-8"),
                  ok ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"recovery_clear_failed\"}");
}
#endif
