//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "app.h"

#include <cerrno>
#include <cmath>
#include <cstdlib>

app::app()
    : failsafe {}
    , mSys(this)
    , mCommunication {*this, mSys}
    , mNetwork {nullptr}
    , ntp {[this](uint32_t gotTime) { this->onNtpUpdate(gotTime); }}
    , web {this, &mSys, this->httpQueue}
    , api {this, &mSys, this->web.getWebSrvPtr(), this->httpQueue}
    , protection {nullptr}

    , idTimerNtp {Scheduler::InvalidTimerId}
    , idTimerDisableAp {Scheduler::InvalidTimerId}
    , idTimerHeartbeat {Scheduler::InvalidTimerId}
    , idTimerMidnight {Scheduler::InvalidTimerId}
    , idTimerMqttDiscovery {Scheduler::InvalidTimerId}
#if defined(ENABLE_UTIL_RTC)
    , idTimerExternalRtc {Scheduler::InvalidTimerId}
#endif

    , mSettings(&mSys, [this](const SettingChanges& changes) { onSettingsChanged(changes); })
    , mConfig {nullptr}
    , savePending {false}
    , saveReboot {false}
    , showRebootRequest {false}
    , credentialsChanged {false}
    , mqttEnabled {false}
#if defined(ENABLE_MQTT)
    , mMqtt {this, &mSys,
             [this](const std::string& topic, const std::string& payload, size_t index, size_t total) {
                 mqttSubRxCb(topic, payload, index, total);
             }}
#endif
    , led {*this, mSys}
#if defined(ENABLE_PLUGIN_DISPLAY)
    , display {this, &mSys}
#endif
#if defined(ENABLE_PLUGIN_HISTORY)
    , mHistory {this, &mSys,
                [this](HistoryData::StorageType type) { historyEventListener(static_cast<uint8_t>(type)); }}
#endif
#if defined(ENABLE_PLUGIN_ZEROEXPORT)
    , zeroExport {this, &mSys}
#endif
#if defined(ENABLE_PLUGIN_POWERMETER)
    , powermeter {this, &mSys, this->httpQueue, [this]() { this->web.payloadEventPowermeter(); }}
#endif
#if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
    , consumer {this, &mSys, this->httpQueue, [this]() { this->web.payloadEventConsumer(); }}
#endif
#if defined(ENABLE_PLUGIN_BATTERY)
    , battery {this, &mSys, this->httpQueue, [this]() { this->web.payloadEventBattery(); }}
#endif
#if defined(ENABLE_PLUGIN_FORECAST)
    , forecast {this, &mSys, this->httpQueue, [this]() { this->web.payloadEventForecast(); }}
#endif
#if defined(ENABLE_PLUGIN_CASHFLOW)
    , cashflow {this, &mSys, this->httpQueue, [this]() { this->web.payloadEventCashflow(); }}
#endif
#if defined(ENABLE_PLUGIN_WIREGUARD)
    , wireguard {this, &mSys}
#endif

#if defined(ENABLE_SIMULATOR)
    , simulator {&mSys}
#endif
{
#if defined(ENABLE_PLUGIN_POWERMETER)
    mSettings.cfg.powermeter.setPowermeter(&this->powermeter);
#endif

#if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
    mSettings.cfg.consumer.setConsumer(&this->consumer);
#endif

#if defined(ENABLE_PLUGIN_ZEROEXPORT)
    mSettings.cfg.zeroExport.setZeroExport(&this->zeroExport);
#endif

#if defined(ENABLE_PLUGIN_BATTERY)
    mSettings.cfg.battery.setBattery(&this->battery);
#endif

#if defined(ENABLE_PLUGIN_FORECAST)
    mSettings.cfg.forecast.setForecast(&this->forecast);
#endif

#if defined(ENABLE_PLUGIN_CASHFLOW)
    mSettings.cfg.cashflow.setCashflow(&this->cashflow);
#endif

#if defined(ENABLE_PLUGIN_WIREGUARD)
    mSettings.cfg.wireguard_client.setWireGuard(&this->wireguard);
#endif
}

void app::setup() {
    failsafe.begin();
    registerComponent(&Timer, []() { Timer.setup(); });

    registerComponent(&Log, nullptr, [this]() { Log.loop(); });
    Log.setup(this, [this](const DebugPrint::Level& level, const uint64_t& timestamp,
                           const DebugPrint::Function& function, const char* msg) {
#if defined(ENABLE_PLUGIN_SYSLOG)
        this->syslog.callback(level, timestamp, function, msg);
#endif
#if defined(FEATURE_WEBSERIAL)
        this->web.debugLogCallback(level, timestamp, function, msg);
#endif
    });

    componentSetup(); // only initialize Timer and Log

#if defined(ESP32)
    esp_task_wdt_init(WDT_TIMEOUT_SECONDS, true);
    esp_task_wdt_add(NULL);
#endif

#if defined(UTIL_LFS)
    LittleFs::instance().init();
#endif /*UTIL_LFS*/

    mSettings.setup(mConfig, failsafe.shouldEnterFailsafe());

    esp_task_wdt_reset();

#if defined(ENABLE_UTIL_RTCMEMORY)
    RTCmemory::instance().init();
    size_t RTCmemorySizeTotal = RTCmemory::instance().getTotalRTCmemory();
    size_t RTCmemorySizeUsed  = RTCmemory::instance().getUsedRTCmemory();
    if (RTCmemorySizeTotal > 0)
        Log.info(DebugPrint::Function::System, "RTCmemory: %u of %u Bytes available",
                 (RTCmemorySizeTotal - RTCmemorySizeUsed), RTCmemorySizeTotal);
    else
        Log.error(DebugPrint::Function::System, "RTCmemory: not found");

    RTCmemory::instance().read([this](const RTCstorage& data) {
        mSys.loopThroughInverters([&data](Inverter* iv) {
            if ((iv->getIndex() < MaxRtcStorageInverter) && (iv->info.powerCapacity == 0))
                iv->info.powerCapacity = data.ivMaxCapacity[iv->getIndex()];
        });
    });

    esp_task_wdt_reset();
#endif /*ENABLE_UTIL_RTCMEMORY*/

#if defined(ENABLE_UTIL_PSRAM)
    PSRAM::instance().init();
    size_t sizeTotal = PSRAM::instance().getTotalPSRAM();
    size_t sizeUsed  = PSRAM::instance().getUsedPSRAM();
    if (sizeTotal > 0)
        Log.info(DebugPrint::Function::System, "PSRAM: %u of %u Bytes available", (sizeTotal - sizeUsed), sizeTotal);
    else
        Log.error(DebugPrint::Function::System, "PSRAM: not found");

    esp_task_wdt_reset();
#endif /*ENABLE_UTIL_PSRAM*/

#if defined(ENABLE_UTIL_I2C)
    if (this->mConfig->i2c.enabled) {
        I2C::instance().init(this->mConfig->i2c.pinSDA, this->mConfig->i2c.pinSCL, this->mConfig->i2c.freq);

    #if defined(ENABLE_UTIL_RTC)
        RTC::instance().init();
        if (Timer.getTimestamp() == 0)
            Timer.setTimestamp(RTC::instance().getTimestamp());
    #endif /*ENABLE_UTIL_RTC*/

        esp_task_wdt_reset();
    }
#endif /*ENABLE_UTIL_I2C*/

#if defined(ENABLE_UTIL_STORE)
    #if defined(UTIL_LFS) || defined(ENABLE_UTIL_I2C)
    if (this->mConfig->nvs.enabled) {
        Nvs::instance().init(this->mConfig->nvs.mode, this->mConfig->nvs.size, this->mConfig->nvs.i2cAddress);

        esp_task_wdt_reset();
    }
    #endif /*UTIL_LFS || ENABLE_UTIL_I2C*/
#endif     /*ENABLE_UTIL_STORE*/

#if defined(ETHERNET)
    this->mNetwork = static_cast<AhoyNetwork*>(new EthernetEsp32());
#else
    #if defined(ESP32)
    this->mNetwork = static_cast<AhoyNetwork*>(new WifiEsp32());
    #else
    this->mNetwork = static_cast<AhoyNetwork*>(new WifiEsp8266());
    #endif
#endif

    registerComponent(this->mNetwork, [this]() {
        bool ethEnable = false;
#if defined(ETHERNET)
        ethEnable = this->mConfig->eth.enabled;
        NetworkConfig::EthPinout ethPinout(this->mConfig->eth.pinCs, this->mConfig->eth.pinSclk,
                                           this->mConfig->eth.pinMiso, this->mConfig->eth.pinMosi,
                                           this->mConfig->eth.pinIrq, this->mConfig->eth.pinRst);
#endif
        this->mNetwork->setup(NetworkConfig(this->mConfig->sys.deviceName, this->mConfig->wifi.apPwd,
                                            this->mConfig->wifi.stationSsid, this->mConfig->wifi.stationPwd, false,
                                            &this->mConfig->ip, ethEnable
#if defined(ESP32)
                                            ,
                                            &ethPinout
#endif
                                            ),
                              [this](bool gotIp) { this->onNetwork(gotIp); });
        this->mNetwork->begin();
    });

    registerComponent(&mSys, [this]() {
        mSys.setup(mConfig->dtu.sendInterval, mConfig->dtu.resetTimeHour, mConfig->dtu.resetTimeMinute);
    });

    registerComponent(&ntp, [this]() {
        this->ntp.setup(mConfig->ntp.addr, mConfig->ntp.port);
        this->addListenerIfMissing(this->networkChangeListeners, [this](bool connected) {
            if (connected)
                this->ntp.updateTime(this->mNetwork->isWiredConnection());
        });
        Timer.cancelTimer(this->idTimerNtp);
        this->idTimerNtp = Timer.every([this]() { this->ntp.updateTime(this->mNetwork->isWiredConnection()); },
                                       mConfig->ntp.interval * 60, "NTP");
    });

    registerComponent(&mCommunication, [this]() {
        mCommunication.setup(
            mConfig->dtu.sendInterval, mConfig->serial.debug, mConfig->serial.privacyLog,
            mConfig->serial.printWholeTrace, mConfig->dtu.alarmFilterEnabled, mConfig->dtu.alarmFilterCodes,
            mConfig->dtu.alarmFilterCount,
#if defined(ENABLE_PLUGIN_ZEROEXPORT) || defined(ENABLE_MQTT)
            [this](Inverter* iv) {
    #if defined(ENABLE_PLUGIN_ZEROEXPORT)
                zeroExport.eventAckSetLimit(iv);
    #endif /*ENABLE_PLUGIN_ZEROEXPORT*/
    #if defined(ENABLE_MQTT)
                if (this->mqttEnabled)
                    mMqtt.setPowerLimitAck(iv);
    #endif
            },
#else
            nullptr,
#endif /*ENABLE_PLUGIN_ZEROEXPORT || ENABLE_MQTT*/
#if defined(ENABLE_PLUGIN_ZEROEXPORT)
            [this](Inverter* iv) { zeroExport.eventAckSetPower(iv); },
#else
            nullptr,
#endif /*ENABLE_PLUGIN_ZEROEXPORT*/
#if defined(ENABLE_PLUGIN_ZEROEXPORT)
            [this](Inverter* iv) { zeroExport.eventAckSetReboot(iv); }
#else
            nullptr
#endif /*ENABLE_PLUGIN_ZEROEXPORT*/
        );
    });

    registerComponent(&this->sunEvents, [this]() {
        this->sunEvents.setup(mConfig->sun.lat, mConfig->sun.lon, mConfig->sun.offsetSecMorning,
                              mConfig->sun.offsetSecEvening);
    });
    this->sunEvents.setCallbacks(
        [this](uint32_t sunrise, uint32_t sunset, int16_t offsetMorning, int16_t offsetEvening) { // onUpdate
#if defined(ENABLE_MQTT)
            mMqtt.tickerSun(sunrise, sunset, offsetMorning, offsetEvening);
#endif
        },
        [this](uint32_t sunrise, uint32_t sunset, int16_t offsetMorning, int16_t offsetEvening) { // onSunrise
#if defined(ENABLE_MQTT)
            mMqtt.tickerSun(sunrise, sunset, offsetMorning, offsetEvening, true);
#endif
        });

#if defined(ENABLE_MQTT)
    registerComponent(&this->mMqtt, [this]() {
        mMqtt.setup(mConfig->mqtt, mConfig->sys.deviceName, mConfig->dtu.sendInterval);
        this->mqttEnabled = (mConfig->mqtt.enabled);

        this->addListenerIfMissing(this->networkChangeListeners, [this](bool connected) {
            if (this->mqttEnabled)
                this->mMqtt.onNetworkConnectionChanged(connected);
        });
        // ETH maybe has already a IP before listener can trigger
        if (this->mqttEnabled)
            this->mMqtt.onNetworkConnectionChanged(mNetwork->isConnected());

        std::string topic = "+/ctrl/#";
        mMqtt.subscribe(topic, PubMqtt::QOS_2);
    });
#endif

    registerComponent(
        &this->web,
        [this]() {
            const WebDependencies dependencies = createWebDependencies();

            this->web.setup(mConfig, dependencies);
            this->api.setup(&mSettings, dependencies);
        },
        [this]() { this->web.lastWill(); });

    this->protection = Protection::getInstance(mConfig->sys.adminPwd);

#ifdef ENABLE_PLUGIN_SYSLOG
    registerComponent(&syslog, [this]() {
        this->syslog.setup(mConfig->syslog.hostname.empty() ? mConfig->sys.deviceName : mConfig->syslog.hostname,
                           mConfig->syslog.enabled, mConfig->syslog.ip, mConfig->syslog.port);
    });
#endif

#if defined(ENABLE_PLUGIN_DISPLAY)
    registerComponent(&this->display, [this]() {
        if (DISP_TYPE_T0_NONE != mConfig->display.type) {
            this->display.setup(&mConfig->display
    #if defined(AHOY_MULTILINGUAL) && defined(DISPLAY_OLED_USED)
                                ,
                                mConfig->sys.language
    #endif
            );
            this->addListenerIfMissing(this->networkChangeListeners,
                                       [this](bool connected) { this->display.onNetworkConnectionChanged(connected); });
        }
    });
#endif

#if defined(ENABLE_PLUGIN_POWERMETER)
    registerComponent(&this->powermeter, [this]() {
    #if defined(ENABLE_MQTT)
        this->powermeter.setup(&mConfig->powermeter, mConfig->mqtt.topic, mConfig->mqtt.json, &mMqtt);
        this->addListenerIfMissing(this->mqttMessageListeners,
                                   [this](const std::string& topic, const std::string& payload) {
                                       return this->powermeter.onMqttMessage(topic, payload);
                                   });
    #else
            this->powermeter.setup(&mConfig->powermeter);
    #endif
        this->addListenerIfMissing(this->networkChangeListeners,
                                   [this](bool connected) { this->powermeter.onNetworkConnectionChanged(connected); });
    });
#endif /* ENABLE_PLUGIN_POWERMETER */

#if defined(ENABLE_PLUGIN_BATTERY)
    registerComponent(&this->battery, [this]() {
    #if defined(ENABLE_MQTT)
        this->battery.setup(&mConfig->battery, mConfig->mqtt.topic, &mMqtt);
        this->addListenerIfMissing(this->mqttMessageListeners,
                                   [this](const std::string& topic, const std::string& payload) {
                                       return this->battery.onMqttMessage(topic, payload);
                                   });
    #else
            this->battery.setup(&mConfig->battery);
    #endif
        this->addListenerIfMissing(this->networkChangeListeners,
                                   [this](bool connected) { this->battery.onNetworkConnectionChanged(connected); });
    });
#endif /*ENABLE_PLUGIN_BATTERY*/

#if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
    registerComponent(&this->consumer, [this]() {
        this->consumer.setup(&mConfig->consumer, &this->powermeter, mConfig->mqtt.topic, &mMqtt);
        this->addListenerIfMissing(this->mqttMessageListeners,
                                   [this](const std::string& topic, const std::string& payload) {
                                       return this->consumer.onMqttMessage(topic, payload);
                                   });
        this->addListenerIfMissing(this->networkChangeListeners,
                                   [this](bool connected) { this->consumer.onNetworkConnectionChanged(connected); });
    });
#endif /*ENABLE_PLUGIN_CONSUMER*/

#if defined(ENABLE_PLUGIN_ZEROEXPORT)
    registerComponent(&this->zeroExport, [this]() {
    #if defined(ENABLE_MQTT)
        this->zeroExport.setup(&mConfig->zeroExport, mConfig->mqtt.topic, &mMqtt);
        this->addListenerIfMissing(this->mqttMessageListeners,
                                   [this](const std::string& topic, const std::string& payload) {
                                       return this->zeroExport.onMqttMessage(topic, payload);
                                   });
    #else
        this->zeroExport.setup(&mConfig->zeroExport);
    #endif
    });
#endif /*ENABLE_PLUGIN_ZEROEXPORT*/

#if defined(ENABLE_PLUGIN_FORECAST)
    registerComponent(&this->forecast, [this]() {
    #if defined(ENABLE_MQTT)
        this->forecast.setup(&mConfig->forecast, mConfig->mqtt.topic, mConfig->mqtt.json, &mMqtt);
        this->addListenerIfMissing(this->mqttMessageListeners,
                                   [this](const std::string& topic, const std::string& payload) {
                                       return this->forecast.onMqttMessage(topic, payload);
                                   });
    #else
            this->forecast.setup(&mConfig->forecast);
    #endif
        this->addListenerIfMissing(this->networkChangeListeners,
                                   [this](bool connected) { this->forecast.onNetworkConnectionChanged(connected); });
    });
#endif /*ENABLE_PLUGIN_FORECAST*/

#if defined(ENABLE_PLUGIN_CASHFLOW)
    registerComponent(&this->cashflow, [this]() {
    #if defined(ENABLE_MQTT)
        this->cashflow.setup(&mConfig->cashflow, mConfig->mqtt.topic, mConfig->mqtt.json, &mMqtt);
        this->addListenerIfMissing(this->mqttMessageListeners,
                                   [this](const std::string& topic, const std::string& payload) {
                                       return this->cashflow.onMqttMessage(topic, payload);
                                   });
    #else
            this->cashflow.setup(&mConfig->cashflow);
    #endif
        this->addListenerIfMissing(this->networkChangeListeners,
                                   [this](bool connected) { this->cashflow.onNetworkConnectionChanged(connected); });
    });
#endif /*ENABLE_PLUGIN_CASHFLOW*/

    registerComponent(&this->led, [this]() { this->led.setup(mConfig->led, mConfig->dtu.sendInterval); });

    registerComponent(&Data, nullptr, [this]() { Data.loop(); });

#if defined(ENABLE_PLUGIN_WIREGUARD)
    registerComponent(&this->wireguard, [this]() {
        this->wireguard.setup(&mConfig->wireguard_client, mNetwork->isConnected());
        this->addListenerIfMissing(this->networkChangeListeners, [this](bool connected) {
            if (connected)
                this->wireguard.connect();
        });
    });
#endif /*ENABLE_PLUGIN_WIREGUARD*/

#if defined(ENABLE_PLUGIN_HISTORY)
    registerComponent(&this->mHistory, [this]() { this->mHistory.setup(&mConfig->dtu); });
#endif /*ENABLE_PLUGIN_HISTORY*/

    this->httpQueue->setup();
    this->networkChangeListeners.push_back(
        [this](bool connected) { this->httpQueue->onNetworkConnectionChanged(connected); });

    // call all registered component setups
    componentSetup();

    // mImprov.setup(this, mConfig->sys.deviceName, mVersion);

#if defined(ENABLE_SIMULATOR)
    this->simulator.setup(0); // overrides payload of 1st configured inverter! Inverter does not need to be enabled
#endif                        /*ENABLE_SIMULATOR*/

    esp_task_wdt_reset();
    regularTickers();

    // change from unfiltered to default to show setup messages during boot up
    Log.setFunctionFilter(mConfig->serial.module_mask);
    // Log.setLogLevel(DebugPrint::Level::Debug);
}

void app::loop(void) {
    healthMonitor.onLoopStart();
    componentLoop();
    if (this->rebootDue)
        rebootNow();
    this->httpQueue->loop();
    healthMonitor.onLoopEnd();
}

void app::rebootNow() {
    this->rebootDue = false;
    Log.warn(DebugPrint::Function::System, "Rebooting...");
    componentLastWill();
    mNetwork->prepareReboot();
    Timer.resetTicker();
    LittleFS.end();
    LittleFs::instance().stop();
    WiFi.setAutoReconnect(false);
    WiFi.disconnect(false, false);
    delay(200);
    WiFi.mode(WIFI_OFF);
    delay(800);
    ESP.restart();
}

void app::onNetwork(bool connected) {
    for (const auto& listener : this->networkChangeListeners) {
        listener(connected);
    }

    if (connected) {
        if (this->credentialsChanged) {
            this->credentialsChanged = false;
            mSettings.saveSettings();
        }
    }

#if defined(ENABLE_PLUGIN_SYSLOG)
    this->syslog.setNetworkState(connected);
#endif
#if defined(FEATURE_WEBSERIAL)
    this->web.setNetworkState(connected);
#endif
}

void app::regularTickers(void) {
    Log.debug(DebugPrint::Function::System, "regularTickers");

#if defined(ENABLE_UTIL_RTC)
    if (RTC::instance().isAvailable()) {
        Timer.cancelTimer(this->idTimerExternalRtc);
        this->idTimerExternalRtc = Timer.every([this]() { tickRtc(); }, 900, "ext. RTC");
    }
#endif /*ENABLE_UTIL_RTC*/

    // everySec([this]() { mImprov.tickSerial(); }, "impro");

#if defined(ENABLE_SIMULATOR)
    Timer.every([this]() { this->simulator.tick(mCommunication); }, 2, "Simulator");
#endif

    Timer.cancelTimer(this->idTimerHeartbeat);
    this->idTimerHeartbeat = Timer.everyMin(
        [this]() {
            uint32_t uptime = Timer.getUptime();
            Log.info(DebugPrint::Function::System, "uptime: %02d:%02d:%02d", (uptime / 3600), ((uptime / 60) % 60),
                     uptime % 60);
        },
        "Heartbeat");
}

void app::onNtpUpdate(uint32_t utcTimestamp) {
    if (0 == utcTimestamp) {
        Log.info(DebugPrint::Function::System, "ntp try again");
        // try again in 5s
        Timer.cancelTimer(this->idTimerNtp);
        this->idTimerNtp =
            Timer.once([this]() { this->ntp.updateTime(this->mNetwork->isWiredConnection()); }, 5, "NTP");
    } else {
        Timer.setTimestamp(utcTimestamp);
        Log.info(DebugPrint::Function::System, "[NTP]: %s UTC", ah::getDateTimeStr(utcTimestamp).c_str());

        struct timeval tv;
        tv.tv_sec  = utcTimestamp;
        tv.tv_usec = 0;
        settimeofday(&tv, NULL); // set time in ESP32 core

        setenv("TZ", mConfig->sys.timezone.substr(4).c_str(), 1);
        tzset();

#if defined(ENABLE_UTIL_RTC)
        RTC::instance().setTimestamp(utcTimestamp);
#endif /*ENABLE_UTIL_RTC*/

        uint32_t midnightToday = utcTimestamp + ah::getTimeOffset(utcTimestamp);
        midnightToday -= (midnightToday % 86400);
        uint32_t nextMidnight = midnightToday + 86400 - ah::getTimeOffset(utcTimestamp);
        Timer.cancelTimer(this->idTimerMidnight);
        this->idTimerMidnight = Timer.onceAt([this]() { tickMidnight(); }, nextMidnight, "Midnight");

        if (mConfig->sys.schedReboot) {
            uint32_t rebootTrig = nextMidnight + 10; // reboot 10 secs after midnght
            Timer.onceAt([this]() { setRebootFlag(); }, rebootTrig, "Reboot");
        }

        this->sunEvents.onTimeUpdate(utcTimestamp);
    }
}

#if defined(ENABLE_UTIL_RTC)
void app::tickRtc(void) {
    Log.debug(DebugPrint::Function::System, "tickRtc");
    uint32_t rtcTime = RTC::instance().getTimestamp();
    uint32_t espTime = Timer.getTimestamp();

    if (rtcTime == 0) {
        Log.debug(DebugPrint::Function::System, "tickRtc: ununable to get time from RTC");
        return;
    }

    if (rtcTime != espTime) {
        uint32_t div = rtcTime - espTime;
        Log.info(DebugPrint::Function::System, "tickRtc: time differs rtc; %d timer: %d div: %d", rtcTime, espTime,
                 div);
        //            Log.info(DebugPrint::Function::System, "RTC tick: updated time to %s UTC",
        //            ah::getDateTimeStr(rtcTime).c_str()); Timer.setTimestamp(rtcTime);
    }
}
#endif /*ENABLE_UTIL_RTC*/

void app::tickMidnight(void) {
    uint32_t utcTimestamp = Timer.getTimestamp();
    int32_t midnightToday = utcTimestamp + ah::getTimeOffset(utcTimestamp);
    midnightToday -= (midnightToday % 86400);
    uint32_t nextMidnight = midnightToday + 86400 - ah::getTimeOffset(utcTimestamp);

    Timer.cancelTimer(this->idTimerMidnight);
    this->idTimerMidnight = Timer.onceAt([this]() { tickMidnight(); }, nextMidnight, "Midnight");

    mSys.loopThroughInverters([this](Inverter* iv) {
        if (iv->restartAtMidnight) {
            // mark reset (triggered on midnight), after ack of restart the values are reset
            iv->midnightRestartPending = true;
            if (!iv->setDevControlRequest(HmSubControlCmd::Restart))
                iv->midnightRestartPending = false;
        }
    });
}

WebDependencies app::createWebDependencies() {
    WebDependencies dependencies;

#if defined(ENABLE_PLUGIN_ZEROEXPORT)
    dependencies.zeroExport = &this->zeroExport;
#endif

#if defined(ENABLE_PLUGIN_POWERMETER)
    dependencies.powermeter = &this->powermeter;
#endif

#if defined(ENABLE_PLUGIN_CONSUMER)
    dependencies.consumer = &this->consumer;
#endif

#if defined(ENABLE_PLUGIN_BATTERY)
    dependencies.battery = &this->battery;
#endif

#if defined(ENABLE_PLUGIN_FORECAST)
    dependencies.forecast = &this->forecast;
#endif

#if defined(ENABLE_PLUGIN_CASHFLOW)
    dependencies.cashflow = &this->cashflow;
#endif

    return dependencies;
}

#if defined(ENABLE_MQTT)
void app::mqttSubRxCb(const std::string& topic, const std::string& payload, size_t index, size_t total) {
    if (mConfig->serial.debug)
        Log.info(DebugPrint::Function::Mqtt, "got topic: %s", topic.c_str());

    for (auto& listener : this->mqttMessageListeners) {
        if (listener(topic, payload))
            return;
    }

    std::string baseTopic = mConfig->mqtt.topic + "/";

    if (topic.compare(0, baseTopic.length(), baseTopic) != 0)
        return; // not Ahoy

    auto part = splitTopic(topic, '/');

    if (part.size() >= 4) {
        if (part[2] != "ctrl")
            return;

        if (part[1].compare(mConfig->sys.deviceName) == 0) {
            // restart Ahoy
            if (part[3] == "restart") {
                if ((payload == "1") || (payload == "true")) {
                    mMqtt.publish(topic.c_str(), "received", false, false, PubMqtt::QOS_2);
                    setRebootFlag();
                }
            }
        } else {
            mSys.loopThroughInverters([this, part, payload, topic](Inverter* iv) {
                if (part[1].compare(iv->name) == 0) {
                    Log.info(DebugPrint::Function::Mqtt, "%s #%d to %s", part[3].c_str(), iv->getIndex(),
                             payload.c_str());
                    if (part[3] == "limit") {
                        if (!payload.empty()) {
                            char* endPtr            = nullptr;
                            errno                   = 0;
                            const float limit       = std::strtof(payload.c_str(), &endPtr);
                            const bool parsedNumber = (endPtr != payload.c_str());
                            while (*endPtr == ' ' || *endPtr == '\t')
                                ++endPtr;
                            const bool absolute = (*endPtr == 'W');
                            if (*endPtr == 'W' || *endPtr == '%')
                                ++endPtr;
                            while (*endPtr == ' ' || *endPtr == '\t')
                                ++endPtr;
                            if (!parsedNumber || *endPtr != '\0' || errno == ERANGE || !std::isfinite(limit) ||
                                limit < 1.0f || limit > (absolute ? 6553.5f : 100.0f)) {
                                Log.error(DebugPrint::Function::Mqtt, "limit #%d: invalid payload %s ignored",
                                          iv->getIndex(), payload.c_str());
                            } else {
                                iv->powerLimitSetPoint = {static_cast<uint16_t>(std::round(limit * 10.0f)),
                                                          absolute ? AbsolutNonPersistent : RelativNonPersistent};
                                setControlRequest(iv, HmSubControlCmd::ActivePowerContr);
                            }
                        }
                    } else if (part[3] == "power") {
                        if ((payload == "1") || (payload == "true") || (payload == "on"))
                            setControlRequest(iv, HmSubControlCmd::TurnOn);
                        else if ((payload == "0") || (payload == "false") || (payload == "off"))
                            setControlRequest(iv, HmSubControlCmd::TurnOff);
                    } else if (part[3] == "restart") {
                        if ((payload == "1") || (payload == "true")) {
                            if (setControlRequest(iv, HmSubControlCmd::Restart))
                                mMqtt.publish(topic.c_str(), "received", false, false, PubMqtt::QOS_2);
                        }
                    }
                }
            });
        }
    }
}
#endif // ENABLE_MQTT

#if defined(ENABLE_MQTT)
void app::subscribeExtern(const char* subTopic, uint8_t qos) { mMqtt.subscribeExtern(subTopic, qos); }

void app::unsubscribeExtern(const char* subTopic) { mMqtt.unsubscribeExtern(subTopic); }

void app::getSubscriptionList(JsonObject obj) { mMqtt.getSubscriptionList(obj); }
#endif

void app::onSettingsChanged(const SettingChanges& changes) {
    if (changes.isSet(SettingChange::System)) {
        mSys.loopThroughRadios([this](Radio* radio) { radio->setRegion(mConfig->sys.region); });
    }

    if (changes.isSet(SettingChange::Dtu)) {
        reconfigureComponent(Component::Type::Communication);
        reconfigureComponent(Component::Type::Dtu);
        reconfigureComponent(Component::Type::Led);
    }

#if defined(ENABLE_PLUGIN_WIREGUARD)
    if (changes.isSet(SettingChange::WireGuard)) {
        reconfigureComponent(Component::Type::WireGuard);
    }
#endif

    if (changes.isSet(SettingChange::Nrf)) {
        if (mConfig->nrf.enabled) {
            auto nrfRadio = std::make_unique<NrfRadio>();

#if defined(SPI_HAL)
            nrfRadio->setup(mConfig->nrf.pinMosi, mConfig->nrf.pinMiso, mConfig->nrf.pinSclk, mConfig->nrf.pinCe,
                            mConfig->nrf.pinCs, mConfig->nrf.pinIrq);
            nrfRadio->setDebugOptions(mConfig->serial.debug, mConfig->serial.privacyLog,
                                      mConfig->serial.printWholeTrace);
#else
    #if defined(ESP32)
        #if CONFIG_IDF_TARGET_ESP32C3 || CONFIG_IDF_TARGET_ESP32S2 || CONFIG_IDF_TARGET_ESP32S3
            #define SPI_CLASS SPIClass(HSPI)
        #else
            #define SPI_CLASS SPIClass(VSPI)
        #endif
            nrfRadio->setup(new SPI_CLASS, mConfig->nrf.pinCe, mConfig->nrf.pinCs, mConfig->nrf.pinIrq);
            nrfRadio->setDebugOptions(mConfig->serial.debug, mConfig->serial.privacyLog,
                                      mConfig->serial.printWholeTrace);
    #endif
#endif

            mSys.addRadio(std::move(nrfRadio));
        } else {
            mSys.removeRadio(Radio::Type::NRF);
        }
    }

    if (changes.isSet(SettingChange::Cmt)) {
        if (mConfig->cmt.enabled) {
            auto cmtRadio = std::make_unique<CmtRadio>(&mConfig->cmt);
            cmtRadio->setDebugOptions(mConfig->serial.debug, mConfig->serial.privacyLog,
                                      mConfig->serial.printWholeTrace);
            cmtRadio->setup(mConfig->sys.region);

            mSys.addRadio(std::move(cmtRadio));
        } else {
            mSys.removeRadio(Radio::Type::CMT);
        }
    }

    if (changes.isSet(SettingChange::Serial)) {
        mSys.loopThroughRadios([this](Radio* radio) {
            radio->setDebugOptions(mConfig->serial.debug, mConfig->serial.privacyLog, mConfig->serial.printWholeTrace);
        });

        reconfigureComponent(Component::Type::Communication);
    }

#if defined(ENABLE_PLUGIN_SYSLOG)
    if (changes.isSet(SettingChange::Syslog)) {
        this->syslog.setup(mConfig->syslog.hostname.empty() ? mConfig->sys.deviceName : mConfig->syslog.hostname,
                           mConfig->syslog.enabled, mConfig->syslog.ip, mConfig->syslog.port);
    }
#endif

    bool mqttChanged = false; // prevent double reconfigure if Mqtt is changed along with other module e.g. ZeroExport
#if defined(ENABLE_MQTT)
    if (changes.isSet(SettingChange::Mqtt)) {
        mqttChanged = true;

        reconfigureComponent(Component::Type::Mqtt);
        mMqtt.onNetworkConnectionChanged(mNetwork->isConnected());

    #if defined(ENABLE_PLUGIN_ZEROEXPORT)
        reconfigureComponent(Component::Type::ZeroExport);
    #endif

    #if defined(ENABLE_PLUGIN_POWERMETER)
        reconfigureComponent(Component::Type::Powermeter);
    #endif

    #if defined(ENABLE_PLUGIN_CONSUMER)
        reconfigureComponent(Component::Type::Consumer);
    #endif

    #if defined(ENABLE_PLUGIN_BATTERY)
        reconfigureComponent(Component::Type::Battery);
    #endif
    }
#endif

#if defined(ENABLE_PLUGIN_ZEROEXPORT)
    if (changes.isSet(SettingChange::ZeroExport) && !mqttChanged) {
        reconfigureComponent(Component::Type::ZeroExport);
    }
#endif

#if defined(ENABLE_PLUGIN_POWERMETER)
    if (changes.isSet(SettingChange::Powermeter) && !mqttChanged) {
        reconfigureComponent(Component::Type::Powermeter);
    }
#endif

#if defined(ENABLE_PLUGIN_CONSUMER)
    if (changes.isSet(SettingChange::Consumer) && !mqttChanged) {
        reconfigureComponent(Component::Type::Consumer);
    }
#endif

#if defined(ENABLE_PLUGIN_BATTERY)
    if (changes.isSet(SettingChange::Battery) && !mqttChanged) {
        reconfigureComponent(Component::Type::Battery);
    }
#endif

    if (changes.isSet(SettingChange::Sun)) {
        reconfigureComponent(Component::Type::SunEvents);
    }
}
