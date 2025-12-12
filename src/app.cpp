// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed

#include <ArduinoJson.h>
#include "app.h"

app::app()
    : failsafe {}
    , mSys(this,
        [this](Inverter* iv) { onInverterAdded(iv); },
        [this](Inverter *iv) { this->payloadLoop.queue(iv, RealTimeRunData_Debug); }, &this->sunEvents)
    , mCommunication {}
    , payloadLoop {}
    , mNetwork {nullptr}
    , ntp {[this](uint32_t gotTime) { this->onNtpUpdate(gotTime); }}
    , web {this, &mSys}
    , api {this, &mSys, this->web.getWebSrvPtr()}
    , protection {nullptr}
    , mSettings(&mSys, [this](const SettingChanges& changes) { onSettingsChanged(changes); })
    , mConfig {nullptr}
    , savePending {false}
    , saveReboot {false}
    , showRebootRequest {false}
    , credentialsChanged {false}
    , mqttEnabled {false}
    #if defined(ENABLE_MQTT)
    , mMqtt {this, &mSys, [this](const std::string& topic, const std::string& payload, size_t index, size_t total) {
        mqttSubRxCb(topic, payload, index, total);
    }}
    #endif
    , led {this}
    #if defined(ENABLE_PLUGIN_DISPLAY)
    , display {this, &mSys}
    #endif
    #if defined(ENABLE_PLUGIN_HISTORY)
    , mHistory {this, &mSys, [this](HistoryData::StorageType type) { historyEventListener((uint8_t)type); }}
    #endif
    #if defined(ENABLE_PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)
    , zeroExport {this, &mSys}
    #endif
    #if defined(ENABLE_PLUGIN_POWERMETER)
    , powermeter {this, &mSys, &this->httpQueue, [this]() { this->web.payloadEventPowermeter(); }}
    #endif
    #if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
    , consumer {this, &mSys, &this->httpQueue, [this]() { this->web.payloadEventConsumer(); }}
    #endif
    #if defined(ENABLE_PLUGIN_BATTERY)
    , battery {this, &mSys, &this->httpQueue, [this]() { this->web.payloadEventBattery(); }}
    #endif
    #if defined(ENABLE_PLUGIN_FORECAST)
    , forecast {this, &mSys, &this->httpQueue, [this]() { this->web.payloadEventForecast(); }}
    #endif
    #if defined(ENABLE_PLUGIN_CASHFLOW)
    , cashflow {this, &mSys, &this->httpQueue, [this]() { this->web.payloadEventCashflow(); }}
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

    #if defined(ENABLE_PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)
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
}

void app::setup() {
    failsafe.begin();
    registerComponent(&Timer, []() { Timer.setup(); });

    registerComponent(&Log);//, [this]() {
        Log.setup(this, [this](DebugPrint::Level level, uint64_t timestamp, const char* msg) {
            #if defined(ENABLE_SYSLOG)
            this->syslog.callback(level, timestamp, msg);
            #endif
            #if defined(FEATURE_WEBSERIAL)
            this->web.debugLogCallback(level, timestamp, msg);
            #endif
        });
    //});

    #if defined(ESP32)
        esp_task_wdt_init(WDT_TIMEOUT_SECONDS, true);
        esp_task_wdt_add(NULL);
    #endif

    #if defined(UTIL_LFS)
        LFS::instance().init();
    #endif /*UTIL_LFS*/

    mSettings.setup(mConfig, failsafe.shouldEnterFailsafe());

    esp_task_wdt_reset();

    #if defined(ENABLE_UTIL_RTCMEMORY)
        RTCmemory::instance().init();
        size_t RTCmemorySizeTotal = RTCmemory::instance().getTotalRTCmemory();
        size_t RTCmemorySizeUsed = RTCmemory::instance().getUsedRTCmemory();
        if (RTCmemorySizeTotal > 0)
            Log.info("RTCmemory: %u of %u Bytes available", (RTCmemorySizeTotal - RTCmemorySizeUsed), RTCmemorySizeTotal);
        else
            Log.error("RTCmemory: not found");

        esp_task_wdt_reset();
    #endif /*ENABLE_UTIL_RTCMEMORY*/

    #if defined(ENABLE_UTIL_PSRAM)
        PSRAM::instance().init();
        size_t sizeTotal = PSRAM::instance().getTotalPSRAM();
        size_t sizeUsed = PSRAM::instance().getUsedPSRAM();
        if (sizeTotal > 0)
            Log.info("PSRAM: %u of %u Bytes available", (sizeTotal - sizeUsed), sizeTotal);
        else
            Log.error("PSRAM: not found");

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
    #endif /*ENABLE_UTIL_STORE*/


    #if defined(ETHERNET)
        this->mNetwork = static_cast<Network*>(new EthernetEsp32());
    #else
        #if defined(ESP32)
        this->mNetwork = static_cast<Network*>(new WifiEsp32());
        #else
        this->mNetwork = static_cast<Network*>(new WifiEsp8266());
        #endif
    #endif


    registerComponent(this->mNetwork, [this]() {
        bool ethEnable = false;
        #if defined(ETHERNET)
        ethEnable = this->mConfig->eth.enabled;
        NetworkConfig::EthPinout ethPinout(
            this->mConfig->eth.pinCs,
            this->mConfig->eth.pinSclk,
            this->mConfig->eth.pinMiso,
            this->mConfig->eth.pinMosi,
            this->mConfig->eth.pinIrq,
            this->mConfig->eth.pinRst
        );
        #endif
        this->mNetwork->setup(NetworkConfig(
                this->mConfig->sys.deviceName,
                this->mConfig->wifi.apPwd,
                this->mConfig->wifi.stationSsid,
                this->mConfig->wifi.stationPwd,
                false, &this->mConfig->ip, ethEnable
                #if defined(ESP32)
                , &ethPinout
                #endif
            ), [this](bool gotIp) { this->onNetwork(gotIp); });
        this->mNetwork->begin();
    });


    registerComponent(&mSys, [this]() {
        mSys.setup(
            mConfig->dtu.sendInterval,
            mConfig->dtu.rstValsAtMidNight,
            mConfig->dtu.rstValsNotAvail,
            mConfig->dtu.rstValsCommStop,
            mConfig->dtu.rstValsCommStart,
            mConfig->dtu.rstIncludeMaxVals
        );
    });


    registerComponent(&ntp, [this]() {
        this->ntp.setup(mConfig->ntp.addr, mConfig->ntp.port);
        this->networkChangeListeners.push_back([this](bool connected) {
            if(connected)
                this->ntp.updateTime(this->mNetwork->isWiredConnection());
        });
        Timer.every([this]() { this->ntp.updateTime(this->mNetwork->isWiredConnection()); }, mConfig->ntp.interval * 60, Scheduler::Type::Ntp);
    });


    registerComponent(&mCommunication, [this]() {
        mCommunication.setup(mConfig->serial.debug, mConfig->serial.privacyLog, mConfig->serial.printWholeTrace, mConfig->dtu.showAlarm223);
        mCommunication.setPayloadListener([this] (uint8_t cmd, Inverter *iv) {
            this->payloadLoop.queue(iv, cmd);
        });
        #if defined(ENABLE_PLUGIN_ZEROEXPORT) || defined(ENABLE_MQTT)
        mCommunication.setPowerLimitAckListener([this] (Inverter *iv) {
            #if defined(ENABLE_PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)
                zeroExport.eventAckSetLimit(iv);
            #endif /*ENABLE_PLUGIN_ZEROEXPORT*/
            #if defined(ENABLE_MQTT)
                if(this->mqttEnabled)
                    mMqtt.setPowerLimitAck(iv);
            #endif
        });
        #endif /*defined(ENABLE_PLUGIN_ZEROEXPORT) || defined(ENABLE_MQTT)*/

        #if defined(ENABLE_PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)
        mCommunication.setPowerPowerAckListener([this] (Inverter *iv) {
            zeroExport.eventAckSetPower(iv);
        });
        mCommunication.setPowerRebootAckListener([this] (Inverter *iv) {
            zeroExport.eventAckSetReboot(iv);
        });
        #endif /*ENABLE_PLUGIN_ZEROEXPORT*/
    });


    registerComponent(&this->sunEvents, [this]() {
        this->sunEvents.setup(mConfig->sun.lat, mConfig->sun.lon, mConfig->sun.offsetSecMorning, mConfig->sun.offsetSecEvening);
    });
    this->sunEvents.setCallbacks(
        [this](uint32_t sunrise, uint32_t sunset, int16_t offsetMorning, int16_t offsetEvening) { // onUpdate
            mSys.checkInverterNightTime();
            #if defined(ENABLE_MQTT)
            mMqtt.tickerSun(sunrise, sunset, offsetMorning, offsetEvening);
            #endif
        },
        [this](uint32_t sunrise, uint32_t sunset, int16_t offsetMorning, int16_t offsetEvening) { // onSunrise
            #if defined(ENABLE_MQTT)
            mMqtt.tickerSun(sunrise, sunset, offsetMorning, offsetEvening, true);
            #endif
        }
    );


    #if defined(ENABLE_MQTT)
    registerComponent(&this->mMqtt, [this]() {
        mMqtt.setup(mConfig->mqtt, mConfig->sys.deviceName, mConfig->dtu.sendInterval);
        this->mqttEnabled = (mConfig->mqtt.enabled);

        if (this->mqttEnabled) {
            mCommunication.setAlarmListener([this](Inverter *iv) { mMqtt.alarmEvent(iv); });

            this->payloadLoop.addListener([this](uint8_t cmd, Inverter *iv) {
                this->mMqtt.onPayloadEvent(cmd, iv);
            });
        }

        this->networkChangeListeners.push_back([this](bool connected) {
            if(this->mqttEnabled)
                this->mMqtt.onNetworkConnectionChanged(connected);
        });
    });
    #endif


    registerComponent(&this->web,
        [this]() {
            this->web.setup(mConfig PLUGIN_ARGS);
            this->api.setup(&mSettings PLUGIN_ARGS);
            this->payloadLoop.addListener([this](uint8_t cmd, Inverter *iv) {
                this->web.payloadEvent(cmd, iv);
            });
        },
        [this]() { this->web.lastWill(); }
    );


    this->protection = Protection::getInstance(mConfig->sys.adminPwd);


    #ifdef ENABLE_SYSLOG
    registerComponent(&syslog, [this]() {
        this->syslog.setup(mConfig->sys.deviceName, mConfig->serial.syslogEnabled,
                     mConfig->serial.syslogIp, mConfig->serial.syslogPort);
    });
    #endif


    #if defined(ENABLE_PLUGIN_DISPLAY)
        registerComponent(&this->display, [this]() {
            if (DISP_TYPE_T0_NONE != mConfig->display.type)
                this->display.setup(&mConfig->display);
            this->payloadLoop.addListener([this](uint8_t cmd, Inverter *iv) {
                this->display.onPayloadEvent(cmd);
            });
        });
    #endif


    #if defined(ENABLE_PLUGIN_POWERMETER)
    registerComponent(&this->powermeter, [this]() {
        #if defined(ENABLE_MQTT)
            this->powermeter.setup(&mConfig->powermeter, mConfig->mqtt.topic, mConfig->mqtt.json, &mMqtt);
            this->mqttMessageListeners.push_back([this](const std::string& topic, const std::string& payload) {
                return this->powermeter.onMqttMessage(topic, payload);
            });
        #else
            this->powermeter.setup(&mConfig->powermeter);
        #endif
        this->networkChangeListeners.push_back([this](bool connected) {
            this->powermeter.onNetworkConnectionChanged(connected);
        });
    });
    #endif /* ENABLE_PLUGIN_POWERMETER */


    #if defined(ENABLE_PLUGIN_BATTERY)
    registerComponent(&this->battery, [this]() {
        #if defined(ENABLE_MQTT)
            this->battery.setup(&mConfig->battery, mConfig->mqtt.topic, &mMqtt);
            this->mqttMessageListeners.push_back([this](const std::string& topic, const std::string& payload) {
                return this->battery.onMqttMessage(topic, payload);
            });
        #else
            this->battery.setup(&mConfig->battery);
        #endif
        this->networkChangeListeners.push_back([this](bool connected) {
            this->battery.onNetworkConnectionChanged(connected);
        });
    });
    #endif /*ENABLE_PLUGIN_BATTERY*/


    #if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
    registerComponent(&this->consumer, [this]() {
        this->consumer.setup(&mConfig->consumer, &this->powermeter, mConfig->mqtt.topic, &mMqtt);
        this->mqttMessageListeners.push_back([this](const std::string& topic, const std::string& payload) {
            return this->consumer.onMqttMessage(topic, payload);
        });
        this->networkChangeListeners.push_back([this](bool connected) {
            this->consumer.onNetworkConnectionChanged(connected);
        });
    });
    #endif /*ENABLE_PLUGIN_CONSUMER*/


    #if defined(ENABLE_PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)
    registerComponent(&this->zeroExport, [this]() {
        zeroExport.setup(&mConfig->zeroExport, &this->powermeter, &this->battery, mConfig->mqtt.topic, &mMqtt);
        this->mqttMessageListeners.push_back([this](const std::string& topic, const std::string& payload) {
            return this->zeroExport.onMqttMessage(topic, payload);
        });

        this->payloadLoop.addListener([this](uint8_t cmd, Inverter *iv) {
            if(AlarmData != cmd)
                this->zeroExport.eventNewDataAvailable(iv);
        });

        if(mConfig->zeroExport.enabled)
            Timer.everySec(std::bind(&ZeroExport::tickSecond, &zeroExport), Scheduler::Type::ZeroExport);
    });
    #endif /*ENABLE_PLUGIN_ZEROEXPORT*/

    #if defined(ENABLE_PLUGIN_FORECAST)
    registerComponent(&this->forecast, [this]() {
        #if defined(ENABLE_MQTT)
            this->forecast.setup(&mConfig->forecast, mConfig->mqtt.topic, mConfig->mqtt.json, &mMqtt);
            this->mqttMessageListeners.push_back([this](const std::string& topic, const std::string& payload) {
                return this->forecast.onMqttMessage(topic, payload);
            });
        #else
            this->forecast.setup(&mConfig->forecast);
        #endif
        this->networkChangeListeners.push_back([this](bool connected) {
            this->forecast.onNetworkConnectionChanged(connected);
        });
    });
    #endif /*ENABLE_PLUGIN_FORECAST*/

    #if defined(ENABLE_PLUGIN_CASHFLOW)
    registerComponent(&this->cashflow, [this]() {
        #if defined(ENABLE_MQTT)
            this->cashflow.setup(&mConfig->cashflow, mConfig->mqtt.topic, mConfig->mqtt.json, &mMqtt);
            this->mqttMessageListeners.push_back([this](const std::string& topic, const std::string& payload) {
                return this->cashflow.onMqttMessage(topic, payload);
            });
        #else
            this->cashflow.setup(&mConfig->cashflow);
        #endif
        this->networkChangeListeners.push_back([this](bool connected) {
            this->cashflow.onNetworkConnectionChanged(connected);
        });
    });
    #endif /*ENABLE_PLUGIN_CASHFLOW*/

    #if defined(ENABLE_PLUGIN_POWERMETER) || defined(ENABLE_PLUGIN_CONSUMER) || defined(ENABLE_PLUGIN_ZEROEXPORT) || defined(ENABLE_PLUGIN_BATTERY) || defined(ENABLE_PLUGIN_FORECAST) || defined(ENABLE_PLUGIN_CASHFLOW)
        #if defined(ENABLE_MQTT)
        registerComponent(&this->httpQueue, [this]() {
            this->httpQueue.setup();
        });
        this->networkChangeListeners.push_back([this](bool connected) {
            this->httpQueue.onNetworkConnectionChanged(connected);
        });
        #endif
    #endif


    registerComponent(&this->led, [this]() {
        this->led.setup(mConfig->led);
    });
    this->payloadLoop.addListener([this](uint8_t cmd, Inverter *iv) {
        this->led.updateLed(iv);
    });


    // call all registered component setups
    componentSetup();


    #if defined(ENABLE_PLUGIN_HISTORY)
    mHistory.setup(&mConfig->dtu);
    #endif /*ENABLE_PLUGIN_HISTORY*/

    mPubSerial.setup(&mConfig->serial, &mSys);

    //mImprov.setup(this, mConfig->sys.deviceName, mVersion);

    #if defined(ENABLE_SIMULATOR)
    this->simulator.setup(0); // overrides payload of 1st configured inverter! Inverter does not need to be enabled
    this->simulator.addPayloadListener([this](uint8_t cmd, Inverter *iv) {
        this->payloadLoop.queue(iv, cmd);
    });
    #endif /*ENABLE_SIMULATOR*/

    esp_task_wdt_reset();
    regularTickers();

    registerComponent(&this->payloadLoop);
}

void app::loop(void) {
    healthMonitor.onLoopStart();
    componentLoop();
    healthMonitor.onLoopEnd();
}

void app::onNetwork(bool connected) {
    for (const auto& listener : this->networkChangeListeners) {
        listener(connected);
    }

    if(connected) {
        Timer.every([this]() { tickSend(); }, mConfig->dtu.sendInterval, Scheduler::Type::InverterInterval);

        if(this->credentialsChanged) {
            this->credentialsChanged = false;
            mSettings.saveSettings();
        }
    }

    #if defined(ENABLE_SYSLOG)
    this->syslog.setNetworkState(connected);
    #endif
    #if defined(FEATURE_WEBSERIAL)
    this->web.setNetworkState(connected);
    #endif
}

void app::regularTickers(void) {
    Log.debug(DebugPrint::Function::System, "regularTickers");

    Timer.every([this]() { tickSend(); }, mConfig->dtu.sendInterval, Scheduler::Type::InverterInterval);

    #if defined(UTIL_RTC)
        if(RTC::instance().isAvailable())
            Timer.every([this]() { tickRtc(); }, 900, Scheduler::Type::Rtc);
    #endif /*UTIL_RTC*/

    if(mConfig->serial.showIv)
        Timer.every([this]() { mPubSerial.tick(); }, 5, Scheduler::Type::Uart);
    //everySec([this]() { mImprov.tickSerial(); }, "impro");

    #if defined(ENABLE_PLUGIN_HISTORY)
    Timer.everySec([this]() { mHistory.tickerSecond(); }, Scheduler::Type::History);
    #endif

    #if defined(ENABLE_SIMULATOR)
    Timer.every([this]() {this->simulator.tick(); }, 2, Scheduler::Type::Simulator);
    #endif
}

void app::onNtpUpdate(uint32_t utcTimestamp) {
    if(0 == utcTimestamp) {
        // try again in 5s
        Timer.once([this]() { this->ntp.updateTime(this->mNetwork->isWiredConnection()); }, 5, Scheduler::Type::Ntp);
    } else {
        Timer.setTimestamp(utcTimestamp);
        Log.info("[NTP]: %s UTC", ah::getDateTimeStr(utcTimestamp).c_str());

        #if defined(ENABLE_UTIL_RTC)
            RTC::instance().setTimestamp(utcTimestamp);
        #endif /*ENABLE_UTIL_RTC*/

        uint32_t localTime = gTimezone.toLocal(utcTimestamp);
        uint32_t midTrig = gTimezone.toUTC(localTime - (localTime % 86400) + 86400);  // next midnight local time
        Timer.onceAt([this]() { tickMidnight(); }, midTrig, Scheduler::Type::Midnight);

        if (mConfig->sys.schedReboot) {
            uint32_t rebootTrig = gTimezone.toUTC(localTime - (localTime % 86400) + 86410);  // reboot 10 secs after midnght
            Timer.onceAt([this]() { setRebootFlag(); }, rebootTrig, Scheduler::Type::Reboot);
        }

        this->sunEvents.onTimeUpdate(utcTimestamp);
    }
}

#if defined(UTIL_RTC)
void app::tickRtc(void) {
    Log.debug(DebugPrint::Function::System, "tickRtc");
    uint32_t rtcTime = RTC::instance().getTimestamp();
    uint32_t espTime = Timer.getTimestamp();

    if (rtcTime == 0)
    {
        Log.debug(DebugPrint::Function::System, "tickRtc: ununable to get time from RTC");
        return;
    }

    if (rtcTime != espTime) {
        uint32_t div = rtcTime - espTime;
        Log.error("tickRtc: time differs rtc; %d timer: %d div: %d", rtcTime, espTime, div);
//            Log.info("RTC tick: updated time to %s UTC", ah::getDateTimeStr(rtcTime).c_str());
//            Timer.setTimestamp(rtcTime);
    }
}
#endif /*UTIL_RTC*/

void app::tickMidnight(void) {
    uint32_t localTime = gTimezone.toLocal(Timer.getTimestamp());
    uint32_t nxtTrig = gTimezone.toUTC(localTime - (localTime % 86400) + 86400);  // next midnight local time
    Timer.onceAt([this]() { tickMidnight(); }, nxtTrig, Scheduler::Type::Midnight);

    mSys.tickMidnight();

    if (mConfig->dtu.rstValsAtMidNight) {
        #if defined(ENABLE_MQTT)
        if (this->mqttEnabled)
            mMqtt.tickMidnightReset();
        #endif
    }

    #if defined(ENABLE_PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)
        zeroExport.tickMidnight();
    #endif /*defined(ENABLE_PLUGIN_ZEROEXPORT)*/
}

void app::tickSend(void) {
    uint8_t fill = mCommunication.getFillState();
    uint8_t max = mCommunication.getMaxFill();
    if((max-mSys.getNumInverters()) <= fill) {
        Log.warn("send queue almost full, consider to increase interval, %d of %d entries used", fill, max);
    }

    mSys.loopThroughInverters([this](Inverter* iv) {
        sendIv(iv);
        this->led.updateLed(iv);
    });
}

void app::sendIv(Inverter *iv) {
    if(iv->enable) {
        if(!iv->commEnabled) {
            Log.info("(#%d) no communication to the inverter (night time)", iv->getIndex());
            if(InverterStatus::OFF != iv->getStatus())
                iv->checkProducing(); // update status
        } else {
            iv->checkProducing(); // update status

            iv->tickSend([this, iv](uint8_t cmd, bool isDevControl) {
                if(isDevControl)
                    mCommunication.addImportant(iv, cmd);
                else
                    mCommunication.add(iv, cmd);
            });
        }
    }
}


#if defined(ENABLE_MQTT)
void app::mqttSubRxCb(const std::string& topic, const std::string& payload, size_t index, size_t total) {
    if (mConfig->serial.debug)
        Log.info("got topic: %s", topic.c_str());

    for(auto& listener : this->mqttMessageListeners) {
        if(listener(topic, payload))
            return;
    }

    std::string baseTopic = mConfig->mqtt.topic + "/ctrl";

    if (topic.compare(0, baseTopic.length(), baseTopic) == 0){
        // tmpTopic ist der Rest nach baseTopic
        std::string tmpTopic = topic.substr(baseTopic.length());

        auto msgTopicParts = splitTopic(tmpTopic, '/');

        if (msgTopicParts.size() == 2) {
            // /cmd/id
            uint8_t IvID = 0xff;
            try {
                IvID = static_cast<uint8_t>(std::stoi(msgTopicParts[1]));
            } catch (...) {
                return;
            }

            Inverter *iv = mSys.findInverterById(IvID);
            if (iv == nullptr) {
                // TODO: Log
                return;
            }

            // /limit/id
            if (msgTopicParts[0] == "limit") {
                Log.info("mqtt: limit #%d to %s", IvID, payload.c_str());
                if (!payload.empty()) {
                    iv->powerLimit[0] = static_cast<uint16_t>(std::stoi(payload) * 10.0);
                    if (payload.back() == 'W') iv->powerLimit[1] = AbsolutNonPersistent;
                    else if (payload.back() == '%') iv->powerLimit[1] = RelativNonPersistent;
                    if (iv->setDevControlRequest(ActivePowerContr)) triggerTickSend(iv->getIndex());
                }
            }

            // /power/id
            if (msgTopicParts[0] == "power") {
                Log.info("mqtt: power #%d to %s", IvID, payload.c_str());
                if (payload == "1" || payload == "true") {
                    if (iv->setDevControlRequest(TurnOn)) triggerTickSend(iv->getIndex());
                }
                else if (payload == "0" || payload == "false") {
                    if (iv->setDevControlRequest(TurnOff)) triggerTickSend(iv->getIndex());
                }
                return;
            }


            // /restart/id
            if (msgTopicParts[0] == "restart") {
                Log.info("mqtt: restart #%d", IvID);
                if (payload == "1" || payload == "true") {
                    if (iv->setDevControlRequest(Restart)) triggerTickSend(iv->getIndex());
                    mMqtt.publish(topic.c_str(), "received", false, PubMqtt::QOS_2);
                }
            }

        }

        if (msgTopicParts.size() == 1) { // restart Ahoy
            // /restart
            if (msgTopicParts[0] == "restart") {
                Log.info("mqtt: restart Ahoy");
                if (payload == "1" || payload == "true") {
                    mMqtt.publish(topic.c_str(), "received", false, PubMqtt::QOS_2);
                    setRebootFlag();
                }
            }
        }
    }
}
#endif // ENABLE_MQTT


#if defined(ENABLE_MQTT)
void app::subscribeExtern(const char *subTopic, uint8_t qos) {
    mMqtt.subscribeExtern(subTopic, qos);
}

void app::unsubscribeExtern(const char *subTopic) {
    mMqtt.unsubscribeExtern(subTopic);
}

void app::getSubscriptionList(JsonObject obj) {
    mMqtt.getSubscriptionList(obj);
}
#endif

void app::onInverterAdded(Inverter *iv) {
    iv->setOnStateChangeListener([this](Inverter *iv, InverterStatus oldState, InverterStatus newState) {
        #if defined(ENABLE_MQTT)
        if(this->mqttEnabled)
            mMqtt.onInveterStateChange(iv, oldState, newState);
        #endif
        if(InverterStatus::OFF == newState) {
            this->payloadLoop.queue(iv, RealTimeRunData_Debug);
            mSys.checkZeroValues();
        }
    });
}

void app::onSettingsChanged(const SettingChanges& changes) {
    if(changes.isSet(SettingChange::Dtu)) {
        Timer.resetTickerByType(Scheduler::Type::InverterInterval);
        Timer.every([this]() { tickSend(); }, mConfig->dtu.sendInterval, Scheduler::Type::InverterInterval);

        reconfigureComponent(Component::Type::Communication);
        reconfigureComponent(Component::Type::Dtu);
    }

    if(changes.isSet(SettingChange::Nrf)) {
        if(mConfig->nrf.enabled) {
            std::unique_ptr<Radio> radio {new NrfRadio()};
            NrfRadio* nrfRadio = static_cast<NrfRadio*>(radio.get());

            #if defined(SPI_HAL)
            nrfRadio->setup(
                mConfig->nrf.pinMosi,
                mConfig->nrf.pinMiso,
                mConfig->nrf.pinSclk,
                mConfig->nrf.pinCe,
                mConfig->nrf.pinCs,
                mConfig->nrf.pinIrq
            );
            nrfRadio->setDebugOptions(mConfig->serial.debug, mConfig->serial.privacyLog, mConfig->serial.printWholeTrace);
            #else
                #if defined(ESP32)
                    #if CONFIG_IDF_TARGET_ESP32C3 || CONFIG_IDF_TARGET_ESP32S2 || CONFIG_IDF_TARGET_ESP32S3
                        #define SPI_CLASS SPIClass(HSPI)
                    #else
                        #define SPI_CLASS SPIClass(VSPI)
                    #endif
                    nrfRadio->setup(new SPI_CLASS,
                    mConfig->nrf.pinCe,
                    mConfig->nrf.pinCs,
                    mConfig->nrf.pinIrq);
                nrfRadio->setDebugOptions(mConfig->serial.debug, mConfig->serial.privacyLog, mConfig->serial.printWholeTrace);
                #endif
            #endif

            mSys.addRadio(std::move(radio));
        } else {
            mSys.removeRadio(Radio::Type::NRF);
        }
    }

    if(changes.isSet(SettingChange::Cmt)) {
        if(mConfig->cmt.enabled) {
            std::unique_ptr<Radio> radio {new CmtRadio(&mConfig->cmt)};
            static_cast<CmtRadio*>(radio.get())->setup();
            radio->setDebugOptions(mConfig->serial.debug, mConfig->serial.privacyLog, mConfig->serial.printWholeTrace);

            mSys.addRadio(std::move(radio));
        } else {
            mSys.removeRadio(Radio::Type::CMT);
        }
    }

    if(changes.isSet(SettingChange::Serial)) {
        mSys.loopThroughRadios([this](Radio* radio) {
            radio->setDebugOptions(mConfig->serial.debug, mConfig->serial.privacyLog, mConfig->serial.printWholeTrace);
        });

        reconfigureComponent(Component::Type::Communication);

        #if defined(ENABLE_SYSLOG)
        this->syslog.setup(mConfig->sys.deviceName, mConfig->serial.syslogEnabled,
                     mConfig->serial.syslogIp, mConfig->serial.syslogPort);
        #endif
    }

    #if defined(ENABLE_MQTT)
    if(changes.isSet(SettingChange::Mqtt)) {
        reconfigureComponent(Component::Type::Mqtt);
        mMqtt.onNetworkConnectionChanged(mNetwork->isConnected());

        #if defined(ENABLE_PLUGIN_ZEROEXPORT)
        reconfigureComponent(Component::Type::ZeroExport);
        if(mConfig->zeroExport.enabled)
            Timer.everySec(std::bind(&ZeroExport::tickSecond, &zeroExport), Scheduler::Type::ZeroExport);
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

    if(changes.isSet(SettingChange::Sun)) {
        reconfigureComponent(Component::Type::SunEvents);
    }
}
