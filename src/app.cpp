// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed

#include <ArduinoJson.h>
#include "app.h"
#include "utils/sun.h"

app::app()
    : failsafe {}
    , mSys(this, [this](Inverter* iv) { onInverterAdded(iv); })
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
    , mCalculatedTimezoneOffset {0}
    , mSunrise {0}
    , mSunset  {0}
    , mqttEnabled {false}
    #if defined(ENABLE_MQTT)
    , mMqtt {this, &mSys, [this](const std::string& topic, const std::string& payload, size_t index, size_t total) {
        mqttSubRxCb(topic, payload, index, total);
    }}
    #endif
    #if defined(PLUGIN_DISPLAY)
    , display {this, &mSys}
    #endif
    #if defined(ENABLE_HISTORY)
    , mHistory {this, &mSys, [this](HistoryData::StorageType type) { historyEventListener((uint8_t)type); }}
    #endif
    #if defined(PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)
    , zeroExport {this, &mSys}
    #endif
    #if defined(PLUGIN_POWERMETER) && defined(ENABLE_MQTT)
    , powermeter {this, &mSys, &this->httpHelper, [this]() { this->web.payloadEventPowermeter(); }}
    #endif
    #if defined(PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
    , consumer {this, &mSys, &this->httpHelper, [this]() { this->web.payloadEventConsumer(); }}
    #endif
    #if defined(PLUGIN_BATTERY) && defined(ENABLE_MQTT)
    , battery {this, &mSys, &this->httpHelper, [this]() { this->web.payloadEventBattery(); }}
    #endif
    #if defined(ENABLE_SIMULATOR)
    , simulator {&mSys}
    #endif
{
    #if defined(PLUGIN_POWERMETER) && defined(ENABLE_MQTT)
    mSettings.cfg.powermeter.setPowermeter(&this->powermeter);
    #endif

    #if defined(PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
    mSettings.cfg.consumer.setConsumer(&this->consumer);
    #endif

    #if defined(PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)
    mSettings.cfg.zeroExport.setZeroExport(&this->zeroExport);
    #endif

    #if defined(PLUGIN_BATTERY) && defined(ENABLE_MQTT)
    mSettings.cfg.battery.setBattery(&this->battery);
    #endif

    mutexSendIv = xSemaphoreCreateBinaryStatic(&mutexSendIvBuffer);
    xSemaphoreGive(mutexSendIv);
}

void app::setup() {
    failsafe.begin();
    registerComponent(&Timer, []() { Timer.setup(); });

    registerComponent(&Log, [this]() {
        Log.setup(this, [this](DebugPrint::Level level, uint64_t timestamp, const char* msg) {
            #if defined(FEATURE_WEBSERIAL)
            this->web.debugLogCallback(level, timestamp, msg);
            #endif
            #if defined(ENABLE_SYSLOG)
            syslog.callback(level, timestamp, msg);
            #endif
        });
    });

    #if defined(ESP32)
        esp_task_wdt_init(WDT_TIMEOUT_SECONDS, true);
        esp_task_wdt_add(NULL);
    #endif

    #if defined(UTIL_LFS)
        LFS::instance().init();
    #endif /*UTIL_LFS*/

    mSettings.setup(mConfig, failsafe.shouldEnterFailsafe());

    esp_task_wdt_reset();

    #if defined(UTIL_PSRAM)
        PSRAM::instance().init();
        size_t sizeTotal = PSRAM::instance().getTotalPSRAM();
        size_t sizeUsed = PSRAM::instance().getUsedPSRAM();
        if (sizeTotal > 0)
            Log.info("PSRAM: %u of %u Bytes available", (sizeTotal - sizeUsed), sizeTotal);
        else
            Log.info("PSRAM: not found");

        esp_task_wdt_reset();
    #endif /*UTIL_PSRAM*/

    #if defined(UTIL_I2C)
        if (this->mConfig->i2c.enabled) {
            I2C::instance().init(this->mConfig->i2c.pinSDA, this->mConfig->i2c.pinSCL, this->mConfig->i2c.freq);

            #if defined(UTIL_RTC)
                RTC::instance().init();
                if (Timer.getTimestamp() == 0)
                    Timer.setTimestamp(RTC::instance().getTimestamp());
            #endif /*UTIL_RTC*/

            esp_task_wdt_reset();
        }
    #endif /*UTIL_I2C*/

    #if defined(UTIL_STORE)
        #if defined(UTIL_LFS) || defined(UTIL_I2C)
            if (this->mConfig->nvs.enabled) {
                Nvs::instance().init(this->mConfig->nvs.mode, this->mConfig->nvs.size, this->mConfig->nvs.i2cAddress);

                esp_task_wdt_reset();
            }
        #endif /*UTIL_LFS || UTIL_I2C*/
    #endif /*UTIL_STORE*/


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


    registerComponent(&ntp, [this]() {
        this->ntp.setup(mConfig->ntp.addr, mConfig->ntp.port);
        this->networkChangeListeners.push_back([this](bool connected) {
            if(connected)
                this->ntp.updateTime(this->mNetwork->isWiredConnection());
        });
        Timer.every([this]() { this->ntp.updateTime(this->mNetwork->isWiredConnection()); }, mConfig->ntp.interval * 60, "ntp");
    });


    registerComponent(&mCommunication, [this]() {
        mCommunication.setup(mConfig->serial.debug, mConfig->serial.privacyLog, mConfig->serial.printWholeTrace, &mConfig->dtu.showAlarm223);
        mCommunication.setPayloadListener([this] (uint8_t cmd, Inverter *iv) {
            this->payloadLoop.queue(iv, cmd);
        });
        #if defined(PLUGIN_ZEROEXPORT) || defined(ENABLE_MQTT)
        mCommunication.setPowerLimitAckListener([this] (Inverter *iv) {
            #if defined(PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)
                zeroExport.eventAckSetLimit(iv);
            #endif /*PLUGIN_ZEROEXPORT*/
            #if defined(ENABLE_MQTT)
                if(this->mqttEnabled)
                    mMqtt.setPowerLimitAck(iv);
            #endif
        });
        #endif /*defined(PLUGIN_ZEROEXPORT) || defined(ENABLE_MQTT)*/

        #if defined(PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)
        mCommunication.setPowerPowerAckListener([this] (Inverter *iv) {
            zeroExport.eventAckSetPower(iv);
        });
        mCommunication.setPowerRebootAckListener([this] (Inverter *iv) {
            zeroExport.eventAckSetReboot(iv);
        });
        #endif /*PLUGIN_ZEROEXPORT*/
    });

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


    registerComponent(&this->web, [this]() {
        this->web.setup(mConfig PLUGIN_ARGS);
        this->api.setup(&mSettings PLUGIN_ARGS);
        this->payloadLoop.addListener([this](uint8_t cmd, Inverter *iv) {
            this->web.payloadEvent(cmd, iv);
        });
    });


    this->protection = Protection::getInstance(mConfig->sys.adminPwd);


    #ifdef ENABLE_SYSLOG
    registerComponent(&syslog, [this]() {
        syslog.setup(mConfig->sys.deviceName, mConfig->serial.syslogEnabled,
                     mConfig->serial.syslogIp, mConfig->serial.syslogPort);
    });
    #endif


    #if defined(PLUGIN_DISPLAY)
        registerComponent(&this->display, [this]() {
            if (DISP_TYPE_T0_NONE != mConfig->display.type)
                this->display.setup(&mConfig->display);
            this->payloadLoop.addListener([this](uint8_t cmd, Inverter *iv) {
                this->display.onPayloadEvent(cmd);
            });
        });
    #endif


    #if defined(PLUGIN_POWERMETER) && defined(ENABLE_MQTT)
    registerComponent(&this->powermeter, [this]() {
        this->powermeter.setup(&mConfig->powermeter, mConfig->mqtt.topic, mConfig->mqtt.json, &mMqtt);
        this->mqttMessageListeners.push_back([this](const std::string& topic, const std::string& payload) {
            return this->powermeter.onMqttMessage(topic, payload);
        });
        this->networkChangeListeners.push_back([this](bool connected) {
            this->powermeter.onNetworkConnectionChanged(connected);
        });
    });
    #endif /*PLUGIN_POWERMETER*/


    #if defined(PLUGIN_BATTERY) && defined(ENABLE_MQTT)
    registerComponent(&this->battery, [this]() {
        this->battery.setup(&mConfig->battery, mConfig->mqtt.topic, &mMqtt);
        this->mqttMessageListeners.push_back([this](const std::string& topic, const std::string& payload) {
            return this->battery.onMqttMessage(topic, payload);
        });
        this->networkChangeListeners.push_back([this](bool connected) {
            this->battery.onNetworkConnectionChanged(connected);
        });
    });
    #endif /*PLUGIN_BATTERY*/


    #if defined(PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
    registerComponent(&this->consumer, [this]() {
        this->consumer.setup(&mConfig->consumer, &this->powermeter, mConfig->mqtt.topic, &mMqtt);
        this->mqttMessageListeners.push_back([this](const std::string& topic, const std::string& payload) {
            return this->consumer.onMqttMessage(topic, payload);
        });
        this->networkChangeListeners.push_back([this](bool connected) {
            this->consumer.onNetworkConnectionChanged(connected);
        });
    });
    #endif /*PLUGIN_CONSUMER*/


    #if defined(PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)
    registerComponent(&this->zeroExport, [this](){
        zeroExport.setup(&mConfig->zeroExport, &this->powermeter, &this->battery, mConfig->mqtt.topic, &mMqtt);
        this->mqttMessageListeners.push_back([this](const std::string& topic, const std::string& payload) {
            return this->zeroExport.onMqttMessage(topic, payload);
        });

        this->payloadLoop.addListener([this](uint8_t cmd, Inverter *iv) {
            if(AlarmData != cmd)
                this->zeroExport.eventNewDataAvailable(iv);
        });
    });
    #endif /*PLUGIN_ZEROEXPORT*/


    #if defined(PLUGIN_POWERMETER) || defined(PLUGIN_CONSUMER) || defined(PLUGIN_ZEROEXPORT) || defined(PLUGIN_BATTERY)
        #if defined(ENABLE_MQTT)
        registerComponent(&this->httpHelper, [this]() {
            this->httpHelper.setup();
        });
        this->networkChangeListeners.push_back([this](bool connected) {
            this->httpHelper.onNetworkConnectionChanged(connected);
        });
        #endif
    #endif


    // call all registered component setups
    componentSetup();

    setupLed();
    mMaxPower.setup(&mSys, mConfig->dtu.sendInterval);


    #if defined(ENABLE_HISTORY)
    mHistory.setup(&mConfig->dtu);
    #endif /*ENABLE_HISTORY*/

    mPubSerial.setup(&mConfig->serial, &mSys);

    //mImprov.setup(this, mConfig->sys.deviceName, mVersion);

    #if defined(ENABLE_SIMULATOR)
    this->simulator.setup(0);
    this->simulator.addPayloadListener([this](uint8_t cmd, Inverter *iv) { payloadEventListener(cmd, iv); });
    #endif /*ENABLE_SIMULATOR*/

    esp_task_wdt_reset();
    regularTickers();

    this->payloadLoop.addListener([this](uint8_t cmd, Inverter *iv) {
        updateLed();
    });

    registerComponent(&mSys);
    registerComponent(&this->payloadLoop);
}

void app::loop(void) {
    componentLoop();
}

void app::onNetwork(bool connected) {
    for (const auto& listener : this->networkChangeListeners) {
        listener(connected);
    }

    if(connected) {
        Timer.resetTickerByName("tSend");
        Timer.every([this]() { tickSend(); }, mConfig->dtu.sendInterval, "tSend");

        if(this->credentialsChanged) {
            this->credentialsChanged = false;
            mSettings.saveSettings();
        }
    }

    #if defined(ENABLE_SYSLOG)
    syslog.setNetworkState(connected);
    #endif
}

void app::regularTickers(void) {
    Log.debug(DebugPrint::Function::System, "regularTickers");

    Timer.every([this]() { tickSend(); }, mConfig->dtu.sendInterval, "tSend");

    if (mConfig->dtu.rstValsNotAvail)
        Timer.everyMin([this]() { tickMinute(); }, "tMin");

    #if defined(PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)
    Timer.everySec(std::bind(&ZeroExport::tickSecond, &zeroExport), "ZeroExport");
    #endif

    Timer.every([this]() { mPubSerial.tick(); }, 5, "uart");
    //everySec([this]() { mImprov.tickSerial(); }, "impro");

    #if defined(ENABLE_HISTORY)
    Timer.everySec([this]() { mHistory.tickerSecond(); }, "hist");
    #endif

    #if defined(ENABLE_SIMULATOR)
    every([this]() {this->simulator.tick(); }, 5, "sim");
    #endif
}

void app::onNtpUpdate(uint32_t utcTimestamp) {
    if(0 == utcTimestamp) {
        // try again in 5s
        Timer.once([this]() { this->ntp.updateTime(this->mNetwork->isWiredConnection()); }, 5, "ntp");
    } else {
        Timer.setTimestamp(utcTimestamp);
        Log.info("[NTP]: %s UTC", ah::getDateTimeStr(utcTimestamp).c_str());

        #if defined(UTIL_RTC)
            RTC::instance().setTimestamp(utcTimestamp);
        #endif /*UTIL_RTC*/

        uint32_t localTime = gTimezone.toLocal(utcTimestamp);
        uint32_t midTrig = gTimezone.toUTC(localTime - (localTime % 86400) + 86400);  // next midnight local time
        Timer.resetTickerByName("midNi");
        Timer.onceAt([this]() { tickMidnight(); }, midTrig, "midNi");

        if (mConfig->sys.schedReboot) {
            uint32_t rebootTrig = gTimezone.toUTC(localTime - (localTime % 86400) + 86410);  // reboot 10 secs after midnght
            Timer.resetTickerByName("midRe");
            Timer.onceAt([this]() { tickReboot(); }, rebootTrig, "midRe");
        }

        if ((0 == mSunrise) && (0.0 != mConfig->sun.lat) && (0.0 != mConfig->sun.lon)) {
            mCalculatedTimezoneOffset = (int8_t)((mConfig->sun.lon >= 0 ? mConfig->sun.lon + 7.5 : mConfig->sun.lon - 7.5) / 15) * 3600;
            tickCalcSunrise();
        }
    }
}

void app::tickCalcSunrise(void) {
    uint32_t timestamp = Timer.getTimestamp();
    if (mSunrise == 0)                                          // on boot/reboot calc sun values for current time
        ah::calculateSunriseSunset(timestamp, mCalculatedTimezoneOffset, mConfig->sun.lat, mConfig->sun.lon, &mSunrise, &mSunset);

    if (timestamp > (mSunset + mConfig->sun.offsetSecEvening))        // current time is past communication stop, calc sun values for next day
        ah::calculateSunriseSunset(timestamp + 86400, mCalculatedTimezoneOffset, mConfig->sun.lat, mConfig->sun.lon, &mSunrise, &mSunset);

    tickIVCommunication();

    uint32_t nxtTrig = mSunset + mConfig->sun.offsetSecEvening + 60;    // set next trigger to communication stop, +60 for safety that it is certain past communication stop
    Timer.onceAt([this]() { tickCalcSunrise(); }, nxtTrig, "Sunri");
    if (this->mqttEnabled) {
        tickSun();
        nxtTrig = mSunrise + mConfig->sun.offsetSecMorning + 1;         // one second safety to trigger correctly
        Timer.onceAt([this]() { tickSunrise(); }, nxtTrig, "mqSr");    // trigger on sunrise to update 'dis_night_comm'
    }
}

void app::tickIVCommunication(void) {
    bool restartTick = false;
    uint32_t zeroValues = 0;
    uint32_t nxtTrig = 0;

    mSys.loopThroughInverters([this, &nxtTrig, &zeroValues, &restartTick](Inverter* iv) {
        uint32_t timestamp = Timer.getTimestamp();

        iv->commEnabled = !iv->disableNightCommunication; // if sun.disNightCom is false, communication is always on
        if (!iv->commEnabled) {  // inverter communication only during the day
            if (timestamp < (mSunrise + mConfig->sun.offsetSecMorning)) { // current time is before communication start, set next trigger to communication start
                nxtTrig = mSunrise + mConfig->sun.offsetSecMorning;
                if(mConfig->dtu.rstValsCommStart)
                    zeroValues = nxtTrig;
            } else {
                if (timestamp >= (mSunset + mConfig->sun.offsetSecEvening)) { // current time is past communication stop, nothing to do. Next update will be done at midnight by tickCalcSunrise
                    nxtTrig = 0;
                } else { // current time lies within communication start/stop time, set next trigger to communication stop
                    iv->commEnabled = true;
                    nxtTrig = mSunset + mConfig->sun.offsetSecEvening;
                }
            }
            if (nxtTrig != 0)
                restartTick = true;
        }

        if ((!iv->commEnabled) && (mConfig->dtu.rstValsCommStop))
            zeroValues = timestamp + mConfig->dtu.sendInterval;
    });

    if(restartTick) // at least one inverter
        Timer.onceAt([this]() { tickIVCommunication(); }, nxtTrig, "ivCom");

    if (0 != zeroValues) // at least one inverter
        Timer.onceAt([this]() { tickZeroValues(); }, zeroValues, "tZero");
}

void app::tickSun(void) {
    // only used and enabled by MQTT (see setup())
    #if defined(ENABLE_MQTT)
    mMqtt.tickerSun(mSunrise, mSunset, mConfig->sun.offsetSecMorning, mConfig->sun.offsetSecEvening);
    #endif
}

void app::tickSunrise(void) {
    // only used and enabled by MQTT (see setup())
    #if defined(ENABLE_MQTT)
    mMqtt.tickerSun(mSunrise, mSunset, mConfig->sun.offsetSecMorning, mConfig->sun.offsetSecEvening, true);
    #endif
}

void app::tickZeroValues(void) {
    zeroIvValues(!CHECK_AVAIL, SKIP_YIELD_DAY);
}

void app::tickMinute(void) {
    // only triggered if 'reset values on no avail is enabled'

    zeroIvValues(CHECK_AVAIL, SKIP_YIELD_DAY);
}

void app::tickMidnight(void) {
    uint32_t localTime = gTimezone.toLocal(Timer.getTimestamp());
    uint32_t nxtTrig = gTimezone.toUTC(localTime - (localTime % 86400) + 86400);  // next midnight local time
    Timer.resetTickerByName("midNi");
    Timer.onceAt([this]() { tickMidnight(); }, nxtTrig, "midNi");

    mSys.loopThroughInverters([this](Inverter* iv) {
        // reset alarms
        if(InverterStatus::OFF == iv->getStatus())
            iv->reset();
    });

    if (mConfig->dtu.rstValsAtMidNight) {
        zeroIvValues(!CHECK_AVAIL, !SKIP_YIELD_DAY);

        #if defined(ENABLE_MQTT)
        if (this->mqttEnabled)
            mMqtt.tickerMidnight();
        #endif
    }

    #if defined(PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)
        zeroExport.tickMidnight();
    #endif /*defined(PLUGIN_ZEROEXPORT)*/
}

void app::tickSend(void) {
    uint8_t fill = mCommunication.getFillState();
    uint8_t max = mCommunication.getMaxFill();
    if((max-mSys.getNumInverters()) <= fill) {
        Log.warn("send queue almost full, consider to increase interval, %d of %d entries used", fill, max);
    }

    mSys.loopThroughInverters([this](Inverter* iv) { sendIv(iv); });
    updateLed();
}

void app::sendIv(Inverter *iv) {
    xSemaphoreTake(mutexSendIv, portMAX_DELAY);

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

    xSemaphoreGive(mutexSendIv);
}

void app::zeroIvValues(bool checkAvail, bool skipYieldDay) {
    mMaxPower.reset();

    // set values to zero, except yields
    mSys.loopThroughInverters([this, checkAvail, skipYieldDay](Inverter* iv) {
        if (!iv->enable)
            return;  // skip to next inverter

        if (checkAvail) {
            if (InverterStatus::OFF != iv->getStatus())
                return;
        }

        record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
        for(uint8_t ch = 0; ch <= iv->info.numCh; ch++) {
            uint8_t pos = 0;
            for(uint8_t fld = 0; fld < FLD_EVT; fld++) {
                switch(fld) {
                    case FLD_YD:
                        if(skipYieldDay)
                            continue;
                        else
                            break;
                    case FLD_YT:
                        continue;
                }
                pos = iv->getPosByChFld(ch, fld, rec);
                iv->setValue(pos, rec, 0.0f);
            }
            // zero max power and max temperature
            if(mConfig->dtu.rstIncludeMaxVals) {
                pos = iv->getPosByChFld(ch, FLD_MP, rec);
                iv->setValue(pos, rec, 0.0f);
                pos = iv->getPosByChFld(ch, FLD_MT, rec);
                iv->setValue(pos, rec, 0.0f);
                iv->reset(true);
            } else
                iv->reset();
            iv->doCalculations();
        }

        this->payloadLoop.queue(iv, RealTimeRunData_Debug);
    });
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
            // /?/*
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

            // /?/limit
            if (msgTopicParts[0] == "limit") {
                Log.info("mqtt: limit #%d to %s", IvID, payload.c_str());
                if (!payload.empty()) {
                    iv->powerLimit[0] = static_cast<uint16_t>(std::stoi(payload) * 10.0);
                    if (payload.back() == 'W') iv->powerLimit[1] = AbsolutNonPersistent;
                    else if (payload.back() == '%') iv->powerLimit[1] = RelativNonPersistent;
                    if (iv->setDevControlRequest(ActivePowerContr)) triggerTickSend(iv->getIndex());
                }
            }

            // /?/power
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


            // /?/restart
            if (msgTopicParts[0] == "restart") {
                Log.info("mqtt: restart #%d", IvID);
                if (payload == "1" || payload == "true") {
                    if (iv->setDevControlRequest(Restart)) triggerTickSend(iv->getIndex());
                    mMqtt.publish(topic.c_str(), "received", false, PubMqtt::QOS_2);
                }
            }

        }

        if (msgTopicParts.size() == 1) { // restart Ahoy
            // /?/restart
            if (msgTopicParts[0] == "restart") {
                Log.info("mqtt: restart Ahoy");
                if (payload == "1" || payload == "true") {
                    mMqtt.publish(topic.c_str(), "received", false, PubMqtt::QOS_2);
                    yield();
                    Timer.once(std::bind(&app::tickReboot, this), 1, "rboot");
                }
            }
        }
    }
}
#endif // ENABLE_MQTT

void app::setupLed(void) {
    uint8_t led_off = (mConfig->led.highActive) ? 0 : 255;
    for(uint8_t i = 0; i < 3; i ++) {
        if (mConfig->led.led[i] != DEF_PIN_OFF) {
            pinMode(mConfig->led.led[i], OUTPUT);
            analogWrite(mConfig->led.led[i], led_off);
        }
    }
}

void app::updateLed(void) {
    uint8_t led_off = (mConfig->led.highActive) ? 0 : 255;
    uint8_t led_on = (mConfig->led.highActive) ? (mConfig->led.luminance) : (255-mConfig->led.luminance);

    bool found = false;
    if (mConfig->led.led[0] != DEF_PIN_OFF) {
        mSys.loopThroughInverters([this, led_on, led_off, &found](Inverter* iv) {
            if(found)
                return;

            if (InverterStatus::PRODUCING == iv->getStatus()) {
                // turn on when at least one inverter is producing
                analogWrite(mConfig->led.led[0], led_on);
                found = true;
            } else if(iv->enable)
                analogWrite(mConfig->led.led[0], led_off);
        });
    }

    if (mConfig->led.led[1] != DEF_PIN_OFF) {
        #if defined(ENABLE_MQTT)
        getMqttInfos([this, &led_on, &led_off](bool connected, uint8_t reason, uint32_t rx, uint32_t tx, uint32_t notConnected, uint32_t outdated) {
            if(connected && (reason == static_cast<uint8_t>(PubMqtt::DisconnectReason::USER_OK))) {
                analogWrite(mConfig->led.led[1], led_on);
            } else {
                analogWrite(mConfig->led.led[1], led_off);
            }
        });
        #endif
    }

    uint32_t timestamp = Timer.getTimestamp();
    if (mConfig->led.led[2] != DEF_PIN_OFF) {
        if((timestamp > (mSunset + mConfig->sun.offsetSecEvening)) || (timestamp < (mSunrise + mConfig->sun.offsetSecMorning)))
            analogWrite(mConfig->led.led[2], led_on);
        else
            analogWrite(mConfig->led.led[2], led_off);
    }
}

#if defined(ENABLE_MQTT)
void app::subscribeExtern(const char *subTopic, uint8_t qos) {
    mMqtt.subscribeExtern(subTopic, qos);
}

void app::unsubscribeExtern(const char *subTopic) {
    mMqtt.unsubscribeExtern(subTopic);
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
        }
    });
}

void app::onSettingsChanged(const SettingChanges& changes) {
    if(changes.isSet(SettingChange::Dtu)) {
        Timer.resetTickerByName("tSend");
        Timer.every([this]() { tickSend(); }, mConfig->dtu.sendInterval, "tSend");

        reconfigureComponent(Component::Type::Communication);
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
        syslog.setup(mConfig->sys.deviceName, mConfig->serial.syslogEnabled,
                     mConfig->serial.syslogIp, mConfig->serial.syslogPort);
        #endif
    }

    #if defined(ENABLE_MQTT)
    if(changes.isSet(SettingChange::Mqtt)) {
        reconfigureComponent(Component::Type::Mqtt);
        mMqtt.onNetworkConnectionChanged(mNetwork->isConnected());

        #if defined(PLUGIN_ZEROEXPORT)
        reconfigureComponent(Component::Type::ZeroExport);
        #endif

        #if defined(PLUGIN_POWERMETER)
        reconfigureComponent(Component::Type::Powermeter);
        #endif

        #if defined(PLUGIN_CONSUMER)
        reconfigureComponent(Component::Type::Consumer);
        #endif

        #if defined(PLUGIN_BATTERY)
        reconfigureComponent(Component::Type::Battery);
        #endif
    }
    #endif
}
