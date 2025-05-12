//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __APP_H__
#define __APP_H__

#include <Arduino.h>
#include <ArduinoJson.h>
#if defined(ESP32)
#include <esp_task_wdt.h>
#define WDT_TIMEOUT_SECONDS 8   // Watchdog Timeout 8s
#endif

#include "config/Settings.h"
#include "defines.h"

#if defined(UTIL_PSRAM)
    #include "utils/psram.h"
#endif /*UTIL_PSRAM*/

#if defined(UTIL_LFS)
    #include "utils/lfs.h"
#endif /*UTIL_LFS*/

#if defined(UTIL_I2C)
    #include "utils/i2c.h"
    #if defined(UTIL_RTC)
        #include "utils/rtc.h"
    #endif /*UTIL_RTC*/
#endif /*UTIL_I2C*/

#if defined(UTIL_LFS) || defined(UTIL_I2C)
    #if defined(UTIL_STORE)
        #include "utils/store_defines.h"
        #include "utils/store.h"
    #endif /*UTIL_STORE*/
#endif /*UTIL_LFS || UTIL_I2C*/

#include "appInterface.h"
#include "hm/HmSystem.hpp"
#if defined(ENABLE_MQTT)
#include "publisher/mqtt/PubMqtt.hpp"
#endif /*ENABLE_MQTT*/
#include "publisher/pubSerial.h"
#include "utils/crc.h"
#include "utils/DebugPrint.hpp"
#include "utils/scheduler.h"
#include "utils/syslog.h"
#include "web/RestApi.h"
#include "web/Protection.h"
#include "plugins/MaxPower.h"
#if defined(ENABLE_HISTORY)
#include "plugins/History.hpp"
#endif /*ENABLE_HISTORY*/
#include "web/web.h"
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
    #include "hm/simulator.h"
#endif /*ENABLE_SIMULATOR*/

#include <RF24.h> // position is relevant since version 1.4.7 of this library

#if (ARDUINO_USB_CDC_ON_BOOT == 1)
#warning ESP32-S3 USB debug enabled
#endif

// convert degrees and radians for sun calculation
#define SIN(x) (sin(radians(x)))
#define COS(x) (cos(radians(x)))
#define ASIN(x) (degrees(asin(x)))
#define ACOS(x) (degrees(acos(x)))

typedef PubSerial<HmSystem> PubSerialType;

// PLUGINS
#if defined(PLUGIN_DISPLAY)
#include "plugins/Display/Display.hpp"
#include "plugins/Display/Display_data.h"
#endif

// Plugin ZeroExport
#if defined(PLUGIN_ZEROEXPORT)
#include "plugins/zeroExport/ZeroExport.hpp"
#endif
// Plugin ZeroExport - Ende

// Plugin Powermeter
#if defined(PLUGIN_POWERMETER)
#include "plugins/powermeter/Powermeter.hpp"
#endif
// Plugin Powermeter - Ende

// Plugin Consumer
#if defined(PLUGIN_CONSUMER)
#include "plugins/consumer/Consumer.hpp"
#endif
// Plugin Consumer - Ende

// Plugin Battery
#if defined(PLUGIN_BATTERY)
#include "plugins/battery/Battery.hpp"
#endif
// Plugin Battery - Ende

class app : public IApp, public ah::Scheduler {
    public: /* types */
        using InverterStatus = Inverter::InverterStatus;

    public:
        app();
        ~app() {}

        void setup(void);
        void loop(void) override;
        void onNetwork(bool connected);
        void regularTickers(void);

        void handleIntr(void) {
            mSys.handleRadioIntr(Radio::Type::NRF);
        }

        void* getRadioObj(bool nrf) override {
            if(nrf)
                return (void*)mSys.getRadio(Radio::Type::NRF);
            else {
                #ifdef ESP32
                return (void*)mSys.getRadio(Radio::Type::CMT);
                #else
                return NULL;
                #endif
            }
        }

        #ifdef ESP32
        void handleHmsIntr(void) {
            mSys.handleRadioIntr(Radio::Type::CMT);
        }
        #endif

        uint32_t getUptime() override {
            return Scheduler::getUptime();
        }

        uint32_t getTimestamp() override {
            return Scheduler::mTimestamp;
        }

        uint64_t getTimestampMs() override {
            return ((uint64_t)Scheduler::mTimestamp * 1000) + ((uint64_t)millis() - (uint64_t)Scheduler::mTsMillis) % 1000;
        }

        bool saveSettings(bool reboot) override {
            mShowRebootRequest = true; // only message on index, no reboot
            mSavePending = true;
            mSaveReboot = reboot;
            if(reboot) {
                ah::Scheduler::resetTicker();
            }
            once(std::bind(&app::tickSave, this), 3, "save");
            return true;
        }

        bool getSavePending() override {
            return mSavePending;
        }

        bool getShouldReboot() override {
            return mSaveReboot;
        }

        void scanNetworks() override {
            this->mNetwork->scan();
        }

        void disableAP(uint8_t delaySeconds) override {
            if(0 == delaySeconds)
                delaySeconds = 1;
            once([this]() { mNetwork->disableAP(true); }, delaySeconds, "disAp");
        }

        bool getAvailNetworks(JsonObject obj) override {
            return mNetwork->getAvailNetworks(obj);
        }

        bool isNetworkConnected(std::function<void(String ip)> cb) {
            cb(mNetwork->getIp());
            return mNetwork->isConnected();
        }

        bool setWifiCredentials(JsonObject obj) {
            bool retval;
            mConfig->wifi.fromJson(obj);

            if((retval = mSettings.saveSettings())) {
                this->mNetwork->updateWifiCredentials(this->mConfig->wifi.stationSsid, this->mConfig->wifi.stationPwd);
                once([this]() {
                    mNetwork->begin();
                }, 1, "net");
            }
            return retval;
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

        bool isApActive(void) override {
            return mNetwork->isApActive();
        }

        bool readSettings(const char* path) override {
            return mSettings.readSettings(path);
        }

        bool eraseSettings() {
//            return mSettings.eraseSettings();
            return LFS::instance().format();
        }

        void getConfiguration(JsonObject obj) {
            mSettings.toJson(obj);
        }

        bool setConfiguration(JsonObject obj) {
            bool retval = mSettings.fromJson(obj);
            if(retval)
                retval = mSettings.saveSettings();

            return retval;
        }

        void setRebootFlag() override {
            #if defined(ENABLE_HISTORY)
            mHistory.backupToFile();
            #endif
            once(std::bind(&app::tickReboot, this), 3, "rboot");
        }

        const char *getVersion() override {
            return mVersion;
        }

        const char *getVersionModules() override {
            return mVersionModules;
        }

        void addOnce(ah::scdCb c, uint32_t timeout, const char *name) override {
            once(c, timeout, name);
        }

        uint32_t getSunrise() override {
            return mSunrise;
        }

        uint32_t getSunset() override {
            return mSunset;
        }

        bool getRebootRequestState() override {
            return mShowRebootRequest;
        }

        #if defined(ENABLE_MQTT)
        void setMqttDiscoveryFlag() override {
            once(std::bind(&PubMqtt::sendDiscoveryConfig, &mMqtt), 1, "disCf");
        }
        bool getMqttIsConnected() override {
            return mMqtt.isConnected();
        }

        uint32_t getMqttTxCnt() override {
            return mMqtt.getTxCnt();
        }

        uint32_t getMqttRxCnt() override {
            return mMqtt.getRxCnt();
        }

        uint32_t getMqttNotConnectedCnt() override {
            return mMqtt.getNotConnectedCnt();
        }

        uint8_t getMqttDisconnectReason() override {
            return static_cast<uint8_t>(mMqtt.getDisconnectReason());
        }
        #endif

        #if defined(ETHERNET)
        bool isWiredConnection() override {
            return mNetwork->isWiredConnection();
        }
        #endif

        void lock(bool fromWeb) override {
            mProtection->lock(fromWeb);
        }

        char *unlock(const char *clientIp, bool loginFromWeb) override {
            return mProtection->unlock(clientIp, loginFromWeb);
        }

        void resetLockTimeout(void) override {
            mProtection->resetLockTimeout();
        }

        bool isProtected(const char *clientIp, const char *token, bool askedFromWeb) const override {
            return mProtection->isProtected(clientIp, token, askedFromWeb);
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
                    Radio* radio = mSys.getRadio(Radio::Type::CMT);
                    radio->catchInverter(iv, toCh);
                    retval = true;
                }
            });
            #endif

            return retval;
        }

        void cmtCatchFromCh(uint8_t index, uint8_t fromCh) override {
            #if defined(ESP32)
            mSys.loopThroughInverters([this, index, fromCh](Inverter* iv) {
                if(iv->getIndex() == index) {
                    Radio* radio = mSys.getRadio(Radio::Type::CMT);
                    radio->catchInverterFromCh(iv, fromCh, iv->getCmtFrequencyIndex());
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

        void getSchedulerInfo(uint8_t *max) override {
            getStat(max);
        }

        void getSchedulerNames(void) override {
            printSchedulers();
        }

        void setTimestamp(uint32_t newTime) override {
            Log.debug("setTimestamp: %s", newTime);
            if(0 == newTime)
                this->ntp->updateTime(this->mNetwork->isWiredConnection());
            else {
                Scheduler::setTimestamp(newTime);
                onNtpUpdate(false);
            }
        }

        std::pair<uint32_t, float> getTotalMaxPower(void) override {
            return mMaxPower.getTotalMaxPower();
        }

        #if defined(ENABLE_HISTORY)
        void historyEventListener(uint8_t type) override {
            this->web.historyEvent((HistoryData::StorageType) type);
        }

        uint16_t getHistoryValue(uint8_t type, uint16_t i) override {
            return mHistory.valueAt((HistoryData::StorageType) type, i);
        }

        void getValues(uint8_t type, JsonArray obj) override {
            mHistory.getValues((HistoryData::StorageType) type, obj);
        }

        //String getEncodedValues(uint8_t type) override {
        //    return mHistory.getEncodedValues((HistoryData::StorageType) type);
        //}

        uint32_t getHistoryPeriod(uint8_t type) override {
            return mHistory.getPeriod((HistoryData::StorageType)type);
        }

        uint16_t getHistoryMaxDay() override {
            return mHistory.getMaximumDay();
        }

        uint32_t getHistoryLastValueTs(uint8_t type) override {
            return mHistory.getLastValueTs((HistoryData::StorageType)type);
        }

        #if defined(ENABLE_HISTORY_LOAD_DATA)
        void addValueToHistory(uint8_t historyType, uint8_t valueType, uint32_t value) override {
            return mHistory.addValue((HistoryStorageType)historyType, valueType, value);
        }
        #endif
        #endif

        void subscribeExtern(const char *subTopic, uint8_t qos = PubMqtt::QOS_0);
        void unsubscribeExtern(const char *subTopic);

	void onInverterAdded(Inverter *iv) {
            iv->setOnStateChangeListener([this](Inverter *iv, InverterStatus oldState, InverterStatus newState) {
                #if defined(ENABLE_MQTT)
                if(mMqttEnabled)
                    mMqtt.onInveterStateChange(iv, oldState, newState);
                #endif
                if(InverterStatus::OFF == newState)
                    payloadEventListener(RealTimeRunData_Debug, iv);
            });
        }

    private:
        #define CHECK_AVAIL     true
        #define SKIP_YIELD_DAY  true

        void resetSystem(void);
        void zeroIvValues(bool checkAvail = false, bool skipYieldDay = true);

        void payloadEventListener(uint8_t cmd, Inverter *iv) {
            #if defined(PLUGIN_ZEROEXPORT)
            if(AlarmData != cmd)
                zeroExport.eventNewDataAvailable(iv);
            #endif
            this->web.payloadEvent(cmd, iv);
            #if defined(ENABLE_MQTT)
                if (mMqttEnabled)
                    mMqtt.payloadEventListener(cmd, iv);
            #endif
            #if defined(PLUGIN_DISPLAY)
                if(DISP_TYPE_T0_NONE != mConfig->display.type)
                   this->display.payloadEventListener(cmd);
            #endif
           updateLed();
        }

        void mqttConnectCb(void);
        void mqttSubRxCb(const char* topic, const uint8_t* payload, size_t len, size_t index, size_t total);

        void setupLed();
        void updateLed();

        void tickReboot(void) {
            Log.info("Rebooting...");
            ah::Scheduler::resetTicker();
            WiFi.disconnect();
            delay(200);
            ESP.restart();
        }

        void tickSave(void) {
            if(!mSettings.saveSettings())
                mSaveReboot = false;
            mSavePending = false;

            if(mSaveReboot)
                setRebootFlag();
        }

        void onNtpUpdate(uint32_t utcTimestamp);

        void triggerTickSend(uint8_t id) override {
            once([this, id]() {
                sendIv(mSys.findInverterById(id));
            }, 0, "devct");
        }

        void tickCalcSunrise(void);
        void tickIVCommunication(void);
        void tickSun(void);
        void tickSunrise(void);
        void tickSend(void);
        void sendIv(Inverter *iv);
        void tickMinute(void);
        void tickZeroValues(void);
        void tickMidnight(void);

        HmSystem mSys;
        Communication mCommunication;

        bool mShowRebootRequest = false;

        Network *mNetwork = nullptr;
        NtpUpdate *ntp;
        Web web;
        RestApi api;
        Protection *mProtection = nullptr;
        #ifdef ENABLE_SYSLOG
        DbgSyslog mDbgSyslog;
        #endif

        PubSerialType mPubSerial;
        //Improv mImprov;

        char mVersion[20];
        char mVersionModules[12];
        Settings mSettings;
        Settings::Config *mConfig = nullptr;
        bool mSavePending = false;
        bool mSaveReboot = false;

        uint8_t mSendLastIvId = 0;
        SemaphoreHandle_t mutexSendIv;
        StaticSemaphore_t mutexSendIvBuffer;

        bool mNetworkConnected = false;

        // sun
        int32_t mCalculatedTimezoneOffset = 0;
        uint32_t mSunrise;
        uint32_t mSunset;

        #if defined(ENABLE_MQTT)
        PubMqtt mMqtt;
        #endif
        bool mMqttEnabled = false;

        // plugins
        MaxPower mMaxPower;
        #if defined(PLUGIN_DISPLAY)
        Display display;
        DisplayData mDispData;
        #endif
        #if defined(ENABLE_HISTORY)
        HistoryData mHistory;
        #endif /*ENABLE_HISTORY*/

        #if defined(ENABLE_SIMULATOR)
        Simulator simulator;
        #endif /*ENABLE_SIMULATOR*/

        // Plugin ZeroExport
        #if defined(PLUGIN_ZEROEXPORT)
        ZeroExport zeroExport;
        #endif
        // Plugin ZeroExport - Ende

        // Plugin Powermeter
        #if defined(PLUGIN_POWERMETER)
        Powermeter powermeter;
        #endif
        // Plugin Powermeter - Ende

        // Plugin Consumer
        #if defined(PLUGIN_CONSUMER)
        Consumer consumer;
        #endif
        // Plugin Consumer - Ende

        // Plugin Battery
        #if defined(PLUGIN_BATTERY)
        Battery battery;
        #endif
        // Plugin Battery - Ende

        // Plugin Powermeter || Consumer || ZeroExport || Battery
        #if defined(PLUGIN_POWERMETER) || defined(PLUGIN_CONSUMER) || defined(PLUGIN_ZEROEXPORT) || defined(PLUGIN_BATTERY)
        HttpClientHelper httpHelper;
        #endif
        // Plugin Powermeter || Consumer || ZeroExport || Battery - Ende
    };

#endif /*__APP_H__*/
