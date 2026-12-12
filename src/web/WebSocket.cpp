//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "WebSocket.hpp"
#include "config/SettingSystem.h"

#include <freertos/semphr.h>

#include "utils/DebugPrint.hpp"
#include "utils/Scheduler.hpp"
#include "hm/HmInverter.hpp"
#include "web/RadioQuality.hpp"

#include "utils/SemaphoreLock.hpp"

#include "plugins/zeroExport/ZeroExport.h"
#include "plugins/powermeter/Powermeter.hpp"
#include "plugins/consumer/Consumer.hpp"
#include "plugins/battery/Battery.h"
#include "plugins/forecast/Forecast.hpp"
#include "plugins/cashflow/Cashflow.h"

WebSocket::WebSocket(IApp* app, HmSystem* sys, AsyncWebSocket& ws, std::shared_ptr<HttpClientQueue> httpQueue)
    : app {app}
    , sys {sys}
    , ws {ws}
    , httpQueue {httpQueue}
    , wsLastCleanup {0}
    , otaDiff {0}

#if defined(FEATURE_WEBSERIAL)
    , webSerial {[this](const String& json) {
        std::vector<uint32_t> clientIds;

        {
            SemaphoreLock lock(this->subscriberMutex);
            if (!lock)
                return;

            for (const auto& [type, clientId] : this->subscribers) {
                if (type == WebsocketType::Console)
                    clientIds.push_back(clientId);
            }
        }

        for (const auto clientId : clientIds)
            this->ws.text(clientId, json);
    }}
#endif
    , liveSubscriber {[this](std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data) {
        onInverterUpdate(std::move(data));
    }}
    , dashboardSubscriber {[this](std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data) {
        onDashboardUpdate(std::move(data));
    }} {
    this->mutex = xSemaphoreCreateBinaryStatic(&mutexBuffer);
    xSemaphoreGive(this->mutex);
    this->subscriberMutex = xSemaphoreCreateBinaryStatic(&subscriberMutexBuffer);
    xSemaphoreGive(this->subscriberMutex);

#if defined(FEATURE_WEBSERIAL)
    this->app->registerComponent(&this->webSerial, nullptr, [this]() { this->webSerial.loop(); });
#endif
}

void WebSocket::setup(WebDependencies dependencies, const SettingSystem& systemConfig) {
    this->dependencies = dependencies;
    this->systemConfig = &systemConfig;

#if defined(FEATURE_WEBSERIAL)
    this->webSerial.setup();
#endif

    Data.subscribe(&this->liveSubscriber);
    Data.subscribe(&this->dashboardSubscriber);
}

void WebSocket::loop() {
    uint32_t now = millis();
    if (now - this->wsLastCleanup >= 5000) {
        this->wsLastCleanup = now;
        ws.cleanupClients();
    }
}

void WebSocket::setNetworkState(bool connected) {
#if defined(FEATURE_WEBSERIAL)
    this->webSerial.setNetworkState(connected);
#endif
}

void WebSocket::onEvent(AsyncWebSocket* server, AsyncWebSocketClient* client, AwsEventType type, void* arg,
                        uint8_t* data, size_t len) {
    if (type == WS_EVT_DISCONNECT) {
        Log.verbose(DebugPrint::Function::Web, "Client disconnected");

        removeSubscriber(client->id());
    } else if (type == WS_EVT_DATA) {
        JsonDocument json;
        DeserializationError error = deserializeJson(json, data, len);
        if (!error) {
            uint32_t clientId       = client->id();
            std::string_view wsType = json["type"].as<std::string_view>();
            if (wsType == "ws_status") {
                JsonDocument status;
                JsonArray clients = status["ws_clients"].to<JsonArray>();
                uint16_t total    = 0;
                for (const auto& wsClient : this->ws.getClients()) {
                    if (wsClient.status() != WS_CONNECTED)
                        continue;
                    ++total;
                    if (total <= 16)
                        clients.add(wsClient.remoteIP().toString());
                }
                status["ws_count"] = total;
                String reply;
                serializeJson(status, reply);
                this->ws.text(clientId, reply);
            } else if (wsType == "console") {
#if defined(FEATURE_WEBSERIAL)
                if (addSubscriber(WebsocketType::Console, clientId)) {
                    this->ws.text(clientId, "[{\"level\":\"I\",\"ts\":0,\"func\":\"System\",\"msg\":\"connected\"}]");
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
                        if (!this->app->isProtected(client->remoteIP().toString().c_str(), "", true)) {
                            uint32_t closeId = client->id();
                            Timer.once([this, closeId]() { this->ws.close(closeId); }, 0, "ws close");
                            this->app->setRebootFlag();
                        }
                    } else if (cmd.substr(0, 5) == "catch") {
                        uint8_t id   = cmd[5] - '0';
                        Inverter* iv = this->sys->findInverterById(id);
                        if (iv && !iv->cmtSearch.active)
                            iv->cmtSearch.start(iv->getRadio()->getChannelRange());
                    }
                }
#endif

            } else if (wsType == "live") {
                if (addSubscriber(WebsocketType::Live, clientId))
                    Timer.once([this]() { this->liveSubscriber.getAllData(); }, 0, "web live"); // asynchronous trigger
            } else if (wsType == "dashboard") {
                if (addSubscriber(WebsocketType::Dashboard, clientId))
                    Timer.once([this]() { this->dashboardSubscriber.getAllData(); }, 0,
                               "web dash"); // asynchronous trigger
            } else if (wsType == "reboot") {
                if (!this->app->isProtected(client->remoteIP().toString().c_str(), "", true)) {
                    uint32_t closeId = client->id();
                    Timer.once([this, closeId]() { this->ws.close(closeId); }, 0, "ws close");
                    this->app->setRebootFlag();
                }
            } else if (wsType == "update") {
                if (!systemConfig || !systemConfig->onlineUpdate ||
                    ((systemConfig->protectionMask & SettingSystem::ProtectionMaskUpdate) &&
                     this->app->isProtected(client->remoteIP().toString().c_str(), "", true))) {
                    client->text("{\"failed\":true}");
                    return;
                }
                if (addSubscriber(WebsocketType::Update, clientId)) {
                    std::string updateUrl = json["url"].as<std::string>();
                    this->app->setUpdateState();
                    this->httpQueue->prepareForOta();

                    this->httpQueue->addOta("http://bin.ahoydtu.de/firmware/" + updateUrl,
                                            [this](uint32_t queueId, int total, const std::string& payload) {
                                                if (payload.empty())
                                                    return;

                                                char* endPtr      = nullptr;
                                                errno             = 0;
                                                const long parsed = std::strtol(payload.c_str(), &endPtr, 10);
                                                if (endPtr == payload.c_str() || errno == ERANGE || parsed < INT_MIN ||
                                                    parsed > INT_MAX)
                                                    return;
                                                int prog = static_cast<int>(parsed);
                                                if ((this->otaDiff + 30000) < prog) {
                                                    JsonDocument jsonDoc;
                                                    jsonDoc["total"] = total;
                                                    jsonDoc["prog"]  = prog;
                                                    sendSubscriber(WebsocketType::Update, jsonDoc);
                                                    this->otaDiff = prog;
                                                }
                                            });
                }
            }

#if defined(ENABLE_PLUGIN_HISTORY)
            else if (wsType == "history") {
                if (addSubscriber(WebsocketType::History, clientId)) {
                    Timer.once(
                        [this]() {
                            historyEvent(HistoryData::StorageType::graphPower);
                            historyEvent(HistoryData::StorageType::graphYield);
                        },
                        0, "ws hist");
                }
            }
#endif
#if defined(ENABLE_PLUGIN_ZEROEXPORT)
            else if (wsType == "ze") {
                if (addSubscriber(WebsocketType::ZeroExport, clientId))
                    Timer.once([this]() { payloadEventZeroExport(); }, 0, "ws ze");
            }
#endif
#if defined(ENABLE_PLUGIN_POWERMETER)
            else if (wsType == "pm") {
                if (addSubscriber(WebsocketType::Powermeter, clientId))
                    Timer.once([this]() { payloadEventPowermeter(); }, 0, "ws pm");
            }
#endif
#if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
            else if (wsType == "con") {
                if (addSubscriber(WebsocketType::Consumer, clientId))
                    Timer.once([this]() { payloadEventConsumer(); }, 0, "ws con");
            } else if (wsType == "con_act") {
                ConsumerCfg* cfg = this->dependencies.consumer->findCfgById(json[F("id")].as<uint8_t>());
                if (nullptr != cfg) {
                    cfg->sollwertTsp   = millis();
                    cfg->sollwertValue = json[F("val")].as<uint8_t>();
                }
            }
#endif
#if defined(ENABLE_PLUGIN_BATTERY)
            else if (wsType == "bat") {
                if (addSubscriber(WebsocketType::Battery, clientId))
                    Timer.once([this]() { payloadEventBattery(); }, 0, "ws bat");
            }
#endif
#if defined(ENABLE_PLUGIN_FORECAST)
            else if (wsType == "fo") {
                if (addSubscriber(WebsocketType::Forecast, clientId))
                    Timer.once([this]() { payloadEventForecast(); }, 0, "ws fc");
            }
#endif
#if defined(ENABLE_PLUGIN_CASHFLOW)
            else if (wsType == "cf") {
                if (addSubscriber(WebsocketType::Cashflow, clientId))
                    Timer.once([this]() { payloadEventCashflow(); }, 0, "ws cf");
            }
#endif
        }
    }
}

#if defined(ENABLE_PLUGIN_ZEROEXPORT)
void WebSocket::payloadEventZeroExport() {
    if (!hasSubscriber(WebsocketType::ZeroExport))
        return;

    SemaphoreLock lock(this->mutex);
    if (!lock)
        return;

    this->wsJson.clear();

    JsonArray grpArr = (this->wsJson)["groups"].to<JsonArray>();

    this->dependencies.zeroExport->forEachCfg([grpArr](ZeroExport_Cfg& grp) {
        JsonObject grpObj     = grpArr.add<JsonObject>();
        grpObj["id"]          = grp.id;
        grpObj["sleep"]       = grp.sleep;
        grpObj["E_Sum"]       = grp.pid[static_cast<uint8_t>(Powermeter_DataField::PowerSum)].getE();
        grpObj["E_L1"]        = grp.pid[static_cast<uint8_t>(Powermeter_DataField::PowerL1)].getE();
        grpObj["E_L2"]        = grp.pid[static_cast<uint8_t>(Powermeter_DataField::PowerL2)].getE();
        grpObj["E_L3"]        = grp.pid[static_cast<uint8_t>(Powermeter_DataField::PowerL3)].getE();
        grpObj["P_Sum"]       = grp.pid[static_cast<uint8_t>(Powermeter_DataField::PowerSum)].getX();
        grpObj["P_L1"]        = grp.pid[static_cast<uint8_t>(Powermeter_DataField::PowerL1)].getX();
        grpObj["P_L2"]        = grp.pid[static_cast<uint8_t>(Powermeter_DataField::PowerL2)].getX();
        grpObj["P_L3"]        = grp.pid[static_cast<uint8_t>(Powermeter_DataField::PowerL3)].getX();
        grpObj["Temp_Sum"]    = grp.getTemp(Powermeter_DataField::PowerSum);
        grpObj["Temp_L1"]     = grp.getTemp(Powermeter_DataField::PowerL1);
        grpObj["Temp_L2"]     = grp.getTemp(Powermeter_DataField::PowerL2);
        grpObj["Temp_L3"]     = grp.getTemp(Powermeter_DataField::PowerL3);
        grpObj["redTemp_Sum"] = grp.getRedTemp(Powermeter_DataField::PowerSum);
        grpObj["redTemp_L1"]  = grp.getRedTemp(Powermeter_DataField::PowerL1);
        grpObj["redTemp_L2"]  = grp.getRedTemp(Powermeter_DataField::PowerL2);
        grpObj["redTemp_L3"]  = grp.getRedTemp(Powermeter_DataField::PowerL3);
        grpObj["U_Sum"]       = grp.getU(Powermeter_DataField::PowerSum);
        grpObj["U_L1"]        = grp.getU(Powermeter_DataField::PowerL1);
        grpObj["U_L2"]        = grp.getU(Powermeter_DataField::PowerL2);
        grpObj["U_L3"]        = grp.getU(Powermeter_DataField::PowerL3);
        grpObj["redU_Sum"]    = grp.getRedU(Powermeter_DataField::PowerSum);
        grpObj["redU_L1"]     = grp.getRedU(Powermeter_DataField::PowerL1);
        grpObj["redU_L2"]     = grp.getRedU(Powermeter_DataField::PowerL2);
        grpObj["redU_L3"]     = grp.getRedU(Powermeter_DataField::PowerL3);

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

    sendSubscriber(WebsocketType::ZeroExport, this->wsJson);
}
#endif

#if defined(ENABLE_PLUGIN_POWERMETER)
void WebSocket::payloadEventPowermeter() {
    if (!hasSubscriber(WebsocketType::Powermeter))
        return;

    SemaphoreLock lock(this->mutex);
    if (!lock)
        return;

    this->wsJson.clear();

    JsonArray cfgArr = (this->wsJson)[F("cfgs")].to<JsonArray>();

    this->dependencies.powermeter->forEachCfg([cfgArr](PowermeterCfg& cfg) {
        JsonObject cfgObj  = cfgArr.add<JsonObject>();
        cfgObj["id"]       = cfg.id;
        cfgObj["powerSum"] = cfg.powerSum;
        cfgObj["powerL1"]  = cfg.powerL1;
        cfgObj["powerL2"]  = cfg.powerL2;
        cfgObj["powerL3"]  = cfg.powerL3;
        cfgObj["consum"]   = cfg.consum;
        cfgObj["deliver"]  = cfg.deliver;
        cfgObj["hasError"] = (cfg.errorState >= Powermeter::MaxErrorNum);

        return true;
    });

    sendSubscriber(WebsocketType::Powermeter, this->wsJson);
}
#endif

#if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
void WebSocket::payloadEventConsumer() {
    if (!hasSubscriber(WebSocketType::Consumer))
        return;

    SemaphoreLock lock(this->mutex);
    if (!lock)
        return;

    this->wsJson.clear();

    JsonArray cfgArr = (this->wsJson)["cfgs"].to<JsonArray>();

    this->dependencies.consumer->forEachCfg([cfgArr](ConsumerCfg& cfg) {
        JsonObject cfgObj       = cfgArr.add<JsonObject>();
        cfgObj["id"]            = cfg.id;
        cfgObj["sollwertValue"] = cfg.sollwertValue;
        cfgObj["istwertValue"]  = cfg.istwertValue;
        cfgObj["power"]         = cfg.power;

        return true;
    });

    sendSubscriber(WebsocketType::Consumer);
}
#endif

#if defined(ENABLE_PLUGIN_BATTERY)
void WebSocket::payloadEventBattery() {
    if (!hasSubscriber(WebsocketType::Battery))
        return;

    SemaphoreLock lock(this->mutex);
    if (!lock)
        return;

    this->wsJson.clear();

    JsonArray cfgArr = (this->wsJson)[F("cfgs")].to<JsonArray>();

    this->dependencies.battery->forEachCfg([cfgArr](BatteryCfg& cfg) {
        JsonObject cfgObj      = cfgArr.add<JsonObject>();
        cfgObj["id"]           = cfg.id;
        cfgObj["valueIsValid"] = cfg.valueIsValid;
        cfgObj["state"]        = toBool(cfg.state);
        Log.info(DebugPrint::Function::Battery, "isValid: %d, State: %d", (uint8_t)cfg.valueIsValid,
                 (uint8_t)cfg.state);
        cfgObj["SoC"] = cfg.SoC;
        cfgObj["U"]   = cfg.U;
        cfgObj["P"]   = cfg.P;

        return true;
    });

    sendSubscriber(WebsocketType::Battery, this->wsJson);
}
#endif

#if defined(ENABLE_PLUGIN_FORECAST)
void WebSocket::payloadEventForecast() {
    if (!hasSubscriber(WebsocketType::Forecast))
        return;

    SemaphoreLock lock(this->mutex);
    if (!lock)
        return;

    this->wsJson.clear();

    JsonArray cfgArr = (this->wsJson)[F("cfgs")].to<JsonArray>();

    this->dependencies.forecast->forEachCfg([cfgArr](Forecast_Cfg& cfg) {
        JsonObject cfgObj = cfgArr.add<JsonObject>();
        cfgObj["id"]      = cfg.id;
        cfgObj["from"]    = cfg.from;
        cfgObj["to"]      = cfg.to;
        cfgObj["toEarn"]  = cfg.toEarn;
        cfgObj["sum"]     = cfg.sum;
        return true;
    });

    sendSubscriber(WebsocketType::Forecast, this->wsJson);
}
#endif

#if defined(ENABLE_PLUGIN_CASHFLOW)
void WebSocket::payloadEventCashflow() {
    if (!hasSubscriber(WebSocketType::Cashflow))
        return;

    SemaphoreLock lock(this->mutex);
    if (!lock)
        return;

    this->wsJson.clear();

    JsonArray cfgArr = (this->wsJson)[F("cfgs")].to<JsonArray>();

    this->dependencies.cashflow->forEachCfg([cfgArr](CashflowCfg& cfg) {
        JsonObject cfgObj = cfgArr.add<JsonObject>();
        cfgObj["id"]      = cfg.id;
    //        cfgObj["state"] = cfg.state;
    //        cfgObj["mainSwitch"] = cfg.mainSwitch;
    //        cfgObj["SoC"] = cfg.SoC;
    //        cfgObj["U"] = cfg.U;
    //        cfgObj["P"] = cfg.P;
    #warning ("@trick Cashflow WebSocket payloadEventCashflow not implemented yet")

        return true;
    });

    sendSubscriber(WebsocketType::Cashflow);
}
#endif

void WebSocket::debugLogCallback(const DebugPrint::Level& level, const uint64_t& timestamp,
                                 const DebugPrint::Function& function, const char* msg) {
#if defined(FEATURE_WEBSERIAL)
    if (hasSubscriber(WebsocketType::Console))
        this->webSerial.add(WebSerial::LogMessage(timestamp, level, function, msg));
#endif
}

void WebSocket::onInverterUpdate(std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data) {
    // check if websocket is active
    if (hasSubscriber(WebsocketType::Live) || hasSubscriber(WebsocketType::ZeroExport)) {
        SemaphoreLock lock(this->mutex);
        if (!lock)
            return;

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
            addRadioQuality(this->wsJson.as<JsonObject>(), this->sys);
            yield();

            sendSubscriber(WebsocketType::Live, this->wsJson);
        }
    }

#if defined(ENABLE_PLUGIN_ZEROEXPORT)
    payloadEventZeroExport();
#endif
}

void WebSocket::onDashboardUpdate(std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data) {
    // check if websocket is active
    if (!hasSubscriber(WebsocketType::Dashboard))
        return;

    if (data.empty())
        return;

    SemaphoreLock lock(this->mutex);
    if (!lock)
        return;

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

    addRadioQuality(this->wsJson.as<JsonObject>(), this->sys);

    sendSubscriber(WebsocketType::Dashboard, this->wsJson);
}

#if defined(ENABLE_PLUGIN_HISTORY)
void WebSocket::historyEvent(HistoryData::StorageType type) {
    if (!hasSubscriber(WebsocketType::History))
        return;

    SemaphoreLock lock(this->mutex);
    if (!lock)
        return;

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

    this->app->getHistoryValues(static_cast<uint8_t>(type), obj);

    sendSubscriber(WebsocketType::History, this->wsJson);
}
#endif

bool WebSocket::addSubscriber(WebsocketType type, uint32_t clientId) {
    {
        SemaphoreLock lock(this->subscriberMutex);
        if (!lock)
            return false;

        const auto exists =
            std::any_of(subscribers.begin(), subscribers.end(), [type, clientId](const auto& subscriber) {
                return subscriber.first == type && subscriber.second == clientId;
            });

        if (exists)
            return false;

        subscribers.emplace_back(type, clientId);
#if defined(FEATURE_WEBSERIAL)
        if (type == WebsocketType::Console)
            this->webSerial.activate();
#endif
    }

    this->ws.text(clientId, "{}");
    return true;
}

void WebSocket::removeSubscriber(uint32_t clientId) {
    SemaphoreLock lock(this->subscriberMutex);
    if (!lock)
        return;

    subscribers.erase(std::remove_if(subscribers.begin(), subscribers.end(),
                                     [clientId](const auto& pair) { return pair.second == clientId; }),
                      subscribers.end());

#if defined(FEATURE_WEBSERIAL)
    const bool consoleActive = std::any_of(subscribers.begin(), subscribers.end(), [](const auto& subscriber) {
        return subscriber.first == WebsocketType::Console;
    });
    if (!consoleActive)
        this->webSerial.deactivate();
#endif
}

bool WebSocket::hasSubscriber(WebsocketType type) const {
    SemaphoreLock lock(this->subscriberMutex);
    if (!lock)
        return false;

    return std::any_of(subscribers.begin(), subscribers.end(), [type](const auto& pair) { return pair.first == type; });
}

void WebSocket::sendSubscriber(WebsocketType sendType, const JsonDocument& doc) {
    String payload;
    serializeJson(doc, payload);

    std::vector<uint32_t> clientIds;

    {
        SemaphoreLock lock(this->subscriberMutex);
        if (!lock)
            return;

        for (const auto& [type, clientId] : this->subscribers) {
            if (sendType == type)
                clientIds.push_back(clientId);
        }
    }

    for (const auto clientId : clientIds)
        this->ws.text(clientId, payload);

    return;
}
