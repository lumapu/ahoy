//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __APP_HPP__
#define __APP_HPP__

#include <Arduino.h>
#include <ArduinoJson.h>

#if defined(ESP32)
#include <esp_task_wdt.h>
#warning "TempFix für Fehlersuche Watchdog"
#define WDT_TIMEOUT_SECONDS 60   // Watchdog Timeout 8s
#endif

#include "config/Settings.h"
#include "defines.h"
#include "core/HealthMonitor.hpp"
#include "utils/Failsafe.hpp"

#if defined(ENABLE_UTIL_RTCMEMORY)
    #include "utils/RTCmemory.h"
#endif /*ENABLE_UTIL_RTCMEMORY*/

#if defined(ENABLE_UTIL_PSRAM)
    #include "utils/psram.h"
#endif /*ENABLE_UTIL_PSRAM*/

#if defined(UTIL_LFS)
    #include "utils/LittleFs.hpp"
#endif /*UTIL_LFS*/

#if defined(ENABLE_UTIL_I2C)
    #include "utils/i2c.h"
    #if defined(ENABLE_UTIL_RTC)
        #include "utils/rtc.h"
    #endif /*ENABLE_UTIL_RTC*/
#endif /*ENABLE_UTIL_I2C*/

#if defined(UTIL_LFS) || defined(ENABLE_UTIL_I2C)
    #if defined(ENABLE_UTIL_STORE)
        #include "utils/store_defines.h"
        #include "utils/Nvs.hpp"
    #endif /*ENABLE_UTIL_STORE*/
#endif /*UTIL_LFS || ENABLE_UTIL_I2C*/

#include "appInterface.h"
#include "utils/Scheduler.hpp"
#include "hms/CmtRadio.hpp"
#include "hm/NrfRadio.hpp"
#include "hm/HmSystem.hpp"
#include "dataManager/DataStore.hpp"
#if defined(ENABLE_MQTT)
#include "publisher/mqtt/PubMqtt.hpp"
#include "utils/mqttHelper.h"
#endif /*ENABLE_MQTT*/
#include "utils/DebugPrint.hpp"
#if defined(ENABLE_PLUGIN_SYSLOG)
#include "plugins/syslog/Syslog.h"
#endif
#include "web/RestApi.h"
#include "web/Protection.h"
#include "plugins/SunEvents.hpp"
#if defined(ENABLE_PLUGIN_HISTORY)
#include "plugins/history/History.h"
#endif /*ENABLE_PLUGIN_HISTORY*/
#include "web/WebServer.hpp"
#include "hm/Communication.hpp"
#if defined(ETHERNET)
    #include "network/EthernetEsp32.h"
#else /* defined(ETHERNET) */
    #if defined(ESP32)
        #include "network/WifiEsp32.h"
    #else
        #include "network/WifiEsp8266.h"
    #endif
#endif /* defined(ETHERNET) */
#include "network/NtpUpdate.h"
#include "utils/improv.h"

#if defined(ENABLE_SIMULATOR)
    #include "hm/Simulator.hpp"
#endif /*ENABLE_SIMULATOR*/

#include <RF24.h> // position is relevant since version 1.4.7 of this library


#include "plugins/Led.hpp"

// PLUGINS
#if defined(ENABLE_PLUGIN_DISPLAY)
#include "plugins/display/Display.hpp"
#include "plugins/display/Display_data.h"
#endif

// Plugin ZeroExport
#if defined(ENABLE_PLUGIN_ZEROEXPORT)
#include "plugins/zeroExport/ZeroExport.h"
#endif
// Plugin ZeroExport - Ende

// Plugin Powermeter
#if defined(ENABLE_PLUGIN_POWERMETER)
#include "plugins/powermeter/Powermeter.hpp"
#endif
// Plugin Powermeter - Ende

// Plugin Consumer
#if defined(ENABLE_PLUGIN_CONSUMER)
#include "plugins/consumer/Consumer.hpp"
#endif
// Plugin Consumer - Ende

// Plugin Battery
#if defined(ENABLE_PLUGIN_BATTERY)
#include "plugins/battery/Battery.h"
#endif
// Plugin Battery - Ende

// Plugin Forecast
#if defined(ENABLE_PLUGIN_FORECAST)
#include "plugins/forecast/Forecast.hpp"
#endif
// Plugin Forecast - Ende

// Plugin Cashflow
#if defined(ENABLE_PLUGIN_CASHFLOW)
#include "plugins/cashflow/Cashflow.h"
#endif
// Plugin Cashflow - Ende

// Plugin WireGuard
#if defined(ENABLE_PLUGIN_WIREGUARD)
#include "plugins/wireguard/WireGuard.h"
#endif
// Plugin WireGuard - Ende

#define IFDEF_PLUGIN(PLUGIN, ...) \
    IF_##PLUGIN(__VA_ARGS__)

#define PLUGIN_ARGS \
    /* optionales Komma beachten */ \
    IFDEF_PLUGIN(ENABLE_PLUGIN_ZEROEXPORT, , &this->zeroExport) \
    IFDEF_PLUGIN(ENABLE_PLUGIN_POWERMETER, , &this->powermeter) \
    IFDEF_PLUGIN(ENABLE_PLUGIN_CONSUMER, , &this->consumer) \
    IFDEF_PLUGIN(ENABLE_PLUGIN_BATTERY, , &this->battery) \
    IFDEF_PLUGIN(ENABLE_PLUGIN_FORECAST, , &this->forecast) \
    IFDEF_PLUGIN(ENABLE_PLUGIN_CASHFLOW, , &this->cashflow)
    // IFDEF_PLUGIN(ENABLE_PLUGIN_WIREGUARD, , &this->wireguard)

#if defined(ENABLE_PLUGIN_ZEROEXPORT)  && defined(ENABLE_MQTT)
#define IF_ENABLE_PLUGIN_ZEROEXPORT(...) __VA_ARGS__
#else
#define IF_ENABLE_PLUGIN_ZEROEXPORT(...)
#endif

#if defined(ENABLE_PLUGIN_POWERMETER)
#define IF_ENABLE_PLUGIN_POWERMETER(...) __VA_ARGS__
#else
#define IF_ENABLE_PLUGIN_POWERMETER(...)
#endif

#if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
#define IF_ENABLE_PLUGIN_CONSUMER(...) __VA_ARGS__
#else
#define IF_ENABLE_PLUGIN_CONSUMER(...)
#endif

#if defined(ENABLE_PLUGIN_BATTERY)
#define IF_ENABLE_PLUGIN_BATTERY(...) __VA_ARGS__
#else
#define IF_ENABLE_PLUGIN_BATTERY(...)
#endif

#ifdef ENABLE_PLUGIN_FORECAST
#define IF_ENABLE_PLUGIN_FORECAST(...) __VA_ARGS__
#else
#define IF_ENABLE_PLUGIN_FORECAST(...)
#endif

#ifdef ENABLE_PLUGIN_CASHFLOW
#define IF_ENABLE_PLUGIN_CASHFLOW(...) __VA_ARGS__
#else
#define IF_ENABLE_PLUGIN_CASHFLOW(...)
#endif

// #ifdef ENABLE_PLUGIN_WIREGUARD
// #define IF_ENABLE_PLUGIN_WIREGUARD(...) __VA_ARGS__
// #else
// #define IF_ENABLE_PLUGIN_WIREGUARD(...)
// #endif

#if defined(ENABLE_MQTT)
using namespace mqttHelper;
#endif

class app : public IApp, ComponentControl {
    public: /* types */
        using InverterStatus = Inverter::InverterStatus;
        using SettingChange = SettingChanges::SettingChange;
        using OnMqttMessage = std::function<bool(const std::string& topic, const std::string& payload)>;
        using OnNetworkChange = std::function<void(bool connected)>;

    public:
        app();
        ~app() {}

        void setup(void);
        void loop(void);
        void onNetwork(bool connected);
        void regularTickers(void);

        void handleIntr(void) {
            mSys.handleRadioIntr(Radio::Type::NRF);
        }

        std::shared_ptr<Radio> getRadioObj(bool useNrf) override {
            if(useNrf) {
                return mSys.getRadio(Radio::Type::NRF);
            }

        #ifdef ESP32
            return mSys.getRadio(Radio::Type::CMT);
        #else
            return nullptr;
        #endif
        }

        #ifdef ESP32
        void handleHmsIntr(void) {
            mSys.handleRadioIntr(Radio::Type::CMT);
        }
        #endif

        void registerComponent(Component *comp, std::function<void()> setupCb = nullptr, std::function<void()> lastWillCb = nullptr) override {
            this->ComponentControl::registerComponent(comp, setupCb, lastWillCb);
        }

        void unregisterComponent(Component::Type type) override {
            this->ComponentControl::unregisterComponent(type);
        }

        #if defined(ENABLE_COMPONENT_TIMER)
        void getComponentTimings(JsonObject obj) override {
            this->ComponentControl::getComponentTimings(obj);
        }
        #endif

        void componentLastWill() override {
            this->ComponentControl::componentLastWill();
        }

        void getLoadAverages(JsonObject obj) {
            this->healthMonitor.toJson(obj);
        }

        void getTimerList(JsonObject obj) override {
            Timer.getTimerList(obj);
        }

        bool saveSettings(bool reboot) override {
            this->showRebootRequest = true; // only message on index, no reboot
            this->savePending = true;
            this->saveReboot = reboot;
            if(reboot) {
                Timer.resetTicker();
            }

            Timer.once(std::bind(&app::tickSave, this), 3, "save");
            return true;
        }

        bool getSavePending() override {
            return this->savePending;
        }

        bool getShouldReboot() override {
            return this->saveReboot;
        }

        void scanNetworks() override {
            this->mNetwork->scan();
        }

        void disableAP(uint8_t delaySeconds) override {
            if(0 == delaySeconds)
                delaySeconds = 1;
            Timer.cancelTimer(this->idTimerDisableAp);
            this->idTimerDisableAp = Timer.once([this]() { mNetwork->disableAP(true); }, delaySeconds, "Disable AP");
        }

        bool getAvailNetworks(JsonObject obj) override {
            return mNetwork->getAvailNetworks(obj);
        }

        bool isNetworkConnected(std::function<void(String ip)> cb) {
            cb(mNetwork->getIp());
            return mNetwork->isConnected();
        }

        void setWifiCredentials(JsonObject obj) override {
            mConfig->wifi.fromJson(obj, false);
            this->credentialsChanged = true;
            this->mNetwork->updateWifiCredentials(this->mConfig->wifi.stationSsid, this->mConfig->wifi.stationPwd);
        }

        bool setDtuPassword(const std::string pwd) override {
            if(pwd.length() >= 8) {
                mConfig->sys.adminPwd = pwd;
                return mSettings.saveSettings();
            } else
                return false;
        }

        bool getWasInCh12to14(void) const override {
            #if defined(ESP8266)
            return mNetwork->getWasInCh12to14();
            #else
            return false;
            #endif
        }

        String getIp(void) override {
            return mNetwork->getIp();
        }

        String getMac(void) override {
            return mNetwork->getMac();
        }

        String getDeviceName(void) override {
            return String(mConfig->sys.deviceName.c_str());
        }

        uint32_t getWifiConnectCount() override {
            return mNetwork->getWifiConnectCount();
        }

        bool isApActive(void) override {
            return mNetwork->isApActive();
        }

        bool readSettings(const char* path) override {
            return mSettings.readSettings(path);
        }

        bool eraseSettings() {
            return LittleFs::instance().format();
        }

        void getConfiguration(JsonObject obj) {
            mSettings.toJson(obj);
        }

        #if defined(ENABLE_PLUGIN_SYSLOG)
        void getSyslogInfos(JsonObject obj) override {
            this->syslog.getInfos(obj);
        }
        #endif

        bool setConfiguration(JsonObject obj) {
            bool retval = mSettings.fromJson(obj, false);
            if(retval)
                retval = mSettings.saveSettings();

            return retval;
        }

        void setRebootFlag() override {
            Timer.once([this]() {
                Log.warn(DebugPrint::Function::System, "Rebooting...");
                componentLastWill();
                Timer.resetTicker();
                LittleFS.end();
                LittleFs::instance().stop();
                WiFi.disconnect();
                delay(200);
                ESP.restart();
            }, 2, "Reboot");
        }

        void setUpdateState() override {
            Timer.resetTicker();
            componentSetUpdateState();
        }

        void resetRtcMemory() override {
            #if defined(ENABLE_PLUGIN_HISTORY)
                unregisterComponent(Component::Type::History);
            #endif
            #if defined(ENABLE_PLUGIN_BATTERY)
                unregisterComponent(Component::Type::Battery);
            #endif
            #if defined(ENABLE_PLUGIN_ZEROEXPORT)
                unregisterComponent(Component::Type::ZeroExport);
            #endif
            #if defined(ENABLE_UTIL_RTCMEMORY)
            RTCmemory::instance().reset();
            #endif /*ENABLE_UTIL_RTCMEMORY*/
        }

        /*uint32_t getSunrise() override {
            return this->sunEvents.getSunrise();
        }

        uint32_t getSunset() override {
            return this->sunEvents.getSunset();
        }*/

        std::pair<uint32_t,uint32_t> getSunriseSunSet() const {
            return this->sunEvents.getSunriseSunSet();
        }

        std::pair<uint32_t, uint32_t> getSunriseSunSetWithOffset() const {
            return this->sunEvents.getSunriseSunSetWithOffset();
            return {this->sunEvents.getSunriseWithOffset(), this->sunEvents.getSunsetWithOffset()};
        }

        bool getRebootRequestState() override {
            return this->showRebootRequest;
        }

        #if defined(ENABLE_MQTT)
        void setMqttDiscoveryFlag() override {
            Timer.cancelTimer(this->idTimerMqttDiscovery);
            this->idTimerMqttDiscovery = Timer.once(std::bind(&PubMqtt::sendDiscoveryConfig, &mMqtt), 1, "Mqtt Discovery");
        }

        bool getMqttIsConnected() override {
            return mMqtt.isConnected();
        }

        void getMqttInfos(std::function<void(const bool connected, const uint8_t reason, const uint32_t rx, const uint32_t tx, const uint32_t notConnected, const uint32_t publishDelay[])> cb) const override {
            mMqtt.getInfos(cb);
        }
        #endif

        #if defined(ETHERNET)
        bool isWiredConnection() override {
            return mNetwork->isWiredConnection();
        }
        #endif

        #if defined(ENABLE_PLUGIN_WIREGUARD)
        virtual void getWireGuardInfos(JsonObject obj) override {
            this->wireguard.getInfos(obj);
        }
        #endif

        void lock(bool fromWeb) override {
            this->protection->lock(fromWeb);
        }

        char *unlock(const char *clientIp, bool loginFromWeb) override {
            return this->protection->unlock(clientIp, loginFromWeb);
        }

        void resetLockTimeout(void) override {
            this->protection->resetLockTimeout();
        }

        bool isProtected(const char *clientIp, const char *token, bool askedFromWeb) const override {
            return this->protection->isProtected(clientIp, token, askedFromWeb);
        }

        bool getNrfEnabled(void) override {
            return mConfig->nrf.enabled;
        }

        bool getCmtEnabled(void) override {
            #if defined(ESP32)
            return mConfig->cmt.enabled;
            #else
            return false;
            #endif
        }

        bool cmtSearch(uint8_t index, uint8_t toCh) override {
            bool retval = false;
            #if defined(ESP32)
            mSys.loopThroughInverters([this, index, toCh, &retval](Inverter* iv) {
                if(iv->getIndex() == index) {
                    auto cmt = mSys.getRadio(Radio::Type::CMT);
                    if(cmt) {
                        cmt->catchInverter(iv, toCh);
                        retval = true;
                    }
                }
            });
            #endif

            return retval;
        }

        void cmtCatchFromCh(uint8_t index, uint8_t fromCh) override {
            #if defined(ESP32)
            mSys.loopThroughInverters([this, index, fromCh](Inverter* iv) {
                if(iv->getIndex() == index) {
                    auto cmt = mSys.getRadio(Radio::Type::CMT);
                    if(cmt)
                        cmt->catchInverterFromCh(iv, fromCh, iv->getCmtFrequencyIndex());
                }
            });
            #endif
        }

        uint8_t getNrfIrqPin(void) {
            return mConfig->nrf.pinIrq;
        }

        uint8_t getCmtIrqPin(void) {
            #if defined(ESP32)
            return mConfig->cmt.pinIrq;
            #else
            return 255;
            #endif
        }

        uint32_t getTimezoneOffset() override {
            return this->api.getTimezoneOffset();
        }

        void setTimestamp(uint32_t newTime) override {
            Log.debug(DebugPrint::Function::System, "setTimestamp: %d", newTime);
            if(0 == newTime)
                this->ntp.updateTime(this->mNetwork->isWiredConnection());
            else {
                Timer.setTimestamp(newTime);
                onNtpUpdate(false);
            }
        }

        #if defined(ENABLE_PLUGIN_HISTORY)
        void historyEventListener(uint8_t type) override {
            this->web.historyEvent((HistoryData::StorageType) type);
        }

        void getHistoryValues(uint8_t type, JsonObject obj) override {
            return mHistory.getHistoryValues(static_cast<HistoryData::StorageType>(type), obj);
        }

        #if defined(ENABLE_PLUGIN_HISTORY_LOAD_DATA)
        void addValueToHistory(uint8_t historyType, uint8_t valueType, uint32_t value) override {
            return mHistory.addValue((HistoryStorageType)historyType, valueType, value);
        }
        #endif
        #endif

        #if defined(ENABLE_MQTT)
        void subscribeExtern(const char *subTopic, uint8_t qos = PubMqtt::QOS_0) override;
        void unsubscribeExtern(const char *subTopic) override;
        void getSubscriptionList(JsonObject obj) override;
        #endif

        void onSettingsChanged(const SettingChanges& changes);

    private:
        #if defined(ENABLE_MQTT)
        void mqttSubRxCb(const std::string& topic, const std::string& payload, size_t index, size_t total);
        #endif

        void tickSave(void) {
            if(!mSettings.saveSettings())
                this->saveReboot = false;
            this->savePending = false;

            if(this->saveReboot)
                setRebootFlag();
        }

        void onNtpUpdate(uint32_t utcTimestamp);


        bool setControlRequest(Inverter* iv, HmSubControlCmd cmd) {
            return mCommunication.setControlRequest(iv, cmd);
        }

        bool setControlRequest(Inverter* iv, uint8_t cmd) override {
            return mCommunication.setControlRequest(iv, static_cast<HmSubControlCmd>(cmd));
        }

        void tickRtc(void);
        void tickMidnight(void);

    private:
        Failsafe failsafe;
        HealthMonitor healthMonitor;
        HmSystem mSys;
        Communication mCommunication;

        std::shared_ptr<HttpClientQueue> httpQueue = HttpClientQueue::create();

        Network *mNetwork;
        NtpUpdate ntp;
        WebServer web;
        RestApi api;
        Protection *protection;
        #ifdef ENABLE_PLUGIN_SYSLOG
        DbgSyslog syslog;
        #endif
        std::vector<OnNetworkChange> networkChangeListeners;

        SunEvents sunEvents;

        //Improv mImprov;

        uint8_t idTimerNtp;
        uint8_t idTimerDisableAp;
        uint8_t idTimerHeartbeat;
        uint8_t idTimerMidnight;
        uint8_t idTimerMqttDiscovery;
        #if defined(ENABLE_UTIL_RTC)
        uint8_t idTimerExternalRtc;
        #endif

        Settings mSettings;
        Settings::Config *mConfig;
        bool savePending;
        bool saveReboot;
        bool showRebootRequest;
        bool credentialsChanged;

        bool mqttEnabled;
        #if defined(ENABLE_MQTT)
            PubMqtt mMqtt;
        #endif
        std::vector<OnMqttMessage> mqttMessageListeners;

        Led led;

        // plugins
        #if defined(ENABLE_PLUGIN_DISPLAY)
        Display display;
        DisplayData mDispData;
        #endif
        #if defined(ENABLE_PLUGIN_HISTORY)
        HistoryData mHistory;
        #endif /*ENABLE_PLUGIN_HISTORY*/

        // Plugin ZeroExport
        #if defined(ENABLE_PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)
        ZeroExport zeroExport;
        #endif
        // Plugin ZeroExport - Ende

        // Plugin Powermeter
        #if defined(ENABLE_PLUGIN_POWERMETER)
        Powermeter powermeter;
        #endif
        // Plugin Powermeter - Ende

        // Plugin Consumer
        #if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
        Consumer consumer;
        #endif
        // Plugin Consumer - Ende

        // Plugin Battery
        #if defined(ENABLE_PLUGIN_BATTERY)
        Battery battery;
        #endif
        // Plugin Battery - Ende

        // Plugin Forecast
        #if defined(ENABLE_PLUGIN_FORECAST)
        Forecast forecast;
        #endif
        // Plugin Forecast - Ende

        // Plugin Cashflow
        #if defined(ENABLE_PLUGIN_CASHFLOW)
        Cashflow cashflow;
        #endif
        // Plugin Cashflow - Ende

        // Plugin WireGuard
        #if defined(ENABLE_PLUGIN_WIREGUARD)
        WireGuardWrapper wireguard;
        #endif
        // Plugin Cashflow - Ende


        #if defined(ENABLE_SIMULATOR)
        Simulator simulator;
        #endif /*ENABLE_SIMULATOR*/
};

#endif /*__APP_HPP__*/
