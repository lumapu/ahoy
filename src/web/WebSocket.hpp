//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __WEBSOCKET_HPP__
    #define __WEBSOCKET_HPP__

    #include "appInterface.h"
    #include <ESPAsyncWebServer.h>
    #include "web/WebDependencies.hpp"
    #include "web/WebSerial.hpp"

    #include "dataManager/Subscriber/WebSubscriber.hpp"
    #include "dataManager/Subscriber/DashboardSubscriber.hpp"

    #if defined(ENABLE_PLUGIN_HISTORY)
        #include "plugins/history/History.h"
    #endif /*ENABLE_PLUGIN_HISTORY*/

class SettingSystem;

class WebSocket {
    private: /* types */
        enum class WebsocketType {
            Console,
            Update,
            Live,
            Dashboard,
            History,
            ZeroExport,
            Powermeter,
            Consumer,
            Battery,
            Forecast,
            Cashflow
        };

    public: /* types */
    public:
        WebSocket(IApp* app, HmSystem* sys, AsyncWebSocket& ws, std::shared_ptr<HttpClientQueue> httpQueue);

        void setup(WebDependencies dependencies, const SettingSystem& systemConfig);
        void loop();
        void setNetworkState(bool connected);
        void onEvent(AsyncWebSocket* server, AsyncWebSocketClient* client, AwsEventType type, void* arg, uint8_t* data,
                     size_t len);
        void debugLogCallback(const DebugPrint::Level& level, const uint64_t& timestamp,
                              const DebugPrint::Function& function, const char* msg);

        void onInverterUpdate(std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data);
        void onDashboardUpdate(std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data);

    #if defined(ENABLE_PLUGIN_ZEROEXPORT)
        void payloadEventZeroExport();
    #endif

    #if defined(ENABLE_PLUGIN_POWERMETER)
        void payloadEventPowermeter();
    #endif

    #if defined(ENABLE_PLUGIN_CONSUMER)
        void payloadEventConsumer();
    #endif

    #if defined(ENABLE_PLUGIN_BATTERY)
        void payloadEventBattery();
    #endif

    #if defined(ENABLE_PLUGIN_FORECAST)
        void payloadEventForecast();
    #endif

    #if defined(ENABLE_PLUGIN_CASHFLOW)
        void payloadEventCashflow();
    #endif

    #if defined(ENABLE_PLUGIN_HISTORY)
        void historyEvent(HistoryData::StorageType type);
    #endif

    private:
        bool addSubscriber(WebsocketType type, uint32_t clientId);
        void removeSubscriber(uint32_t clientId);
        bool hasSubscriber(WebsocketType type) const;
        void sendSubscriber(WebsocketType sendType, const JsonDocument& doc);

    private:
        IApp* app;
        HmSystem* sys;
        AsyncWebSocket& ws;
        std::shared_ptr<HttpClientQueue> httpQueue;

        std::vector<std::pair<WebsocketType, uint32_t>> subscribers;
        SemaphoreHandle_t mutex;
        StaticSemaphore_t mutexBuffer;
        SemaphoreHandle_t subscriberMutex;
        StaticSemaphore_t subscriberMutexBuffer;
        JsonDocument wsJson;
        uint32_t wsLastCleanup;
        size_t otaDiff;

    #if defined(FEATURE_WEBSERIAL)
        WebSerial webSerial;
    #endif

        DataManagement::WebSubscriber liveSubscriber;
        DataManagement::DashboardSubscriber dashboardSubscriber;

        WebDependencies dependencies;
        const SettingSystem* systemConfig = nullptr;
};

#endif /* __WEBSOCKET_HPP__ */