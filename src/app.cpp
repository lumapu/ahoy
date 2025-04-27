//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <ArduinoJson.h>
#include "app.h"
#include "utils/sun.h"

#if !defined(ESP32)
    void esp_task_wdt_reset() {}
#endif


//-----------------------------------------------------------------------------
app::app()
    : ah::Scheduler {}
    , mSys(this, &this->mTimestamp, [this](Inverter* iv) { onInverterAdded(iv); })
    , mCommunication {&this->mTimestamp}
    , ntp {nullptr}
    , mSettings(&mSys)
    , mSunrise {0}
    , mSunset  {0}
    , web {this, &mSys}
    , api {this, &mSys, this->web.getWebSrvPtr()}
    #if defined(ENABLE_MQTT)
    , mMqtt {this, &mSys, &this->mTimestamp, &this->mUptime, [this](const char* topic, const uint8_t* payload, size_t len, size_t index, size_t total) {
        mqttSubRxCb(topic, payload, len, index, total);
    }, [this]() {
        mqttConnectCb();
    }}
    #endif
    #if defined(ENABLE_HISTORY)
    , mHistory {this, &mSys, &this->mTimestamp, [this](HistoryData::StorageType type) { historyEventListener((uint8_t)type); }}
    #endif
    #if defined(PLUGIN_DISPLAY)
    , display {this, &mSys, &this->mTimestamp}
    #endif
    #if defined(PLUGIN_POWERMETER)
    , powermeter {this, &mSys, &this->mTimestamp, &this->httpHelper, [this]() { this->web.payloadEventPowermeter(); }}
    #endif
    #if defined(PLUGIN_CONSUMER)
    , consumer {this, &mSys, &this->mTimestamp, &this->httpHelper, [this]() { this->web.payloadEventConsumer(); }}
    #endif
    #if defined(PLUGIN_ZEROEXPORT)
    , zeroExport {this, &mSys, &this->mTimestamp}
    #endif
    #if defined(PLUGIN_BATTERY)
    , battery {this, &mSys, &this->mTimestamp, &this->httpHelper, [this]() { this->web.payloadEventBattery(); }}
    #endif
    #if defined(ENABLE_SIMULATOR)
    , simulator {&mSys, &this->mTimestamp}
    #endif
{
    Log.setup(this, [this](DebugPrint::Level level, uint64_t timestamp, const char* msg) {
        this->web.debugLogCallback(level, timestamp, msg);
    });

    memset(mVersion, 0, sizeof(char) * 20);
    memset(mVersionModules, 0, sizeof(char) * 12);

    #if defined(PLUGIN_POWERMETER)
    mSettings.cfg.powermeter.setPowermeter(&this->powermeter);
    #endif

    #if defined(PLUGIN_CONSUMER)
    mSettings.cfg.consumer.setConsumer(&this->consumer);
    #endif

    #if defined(PLUGIN_ZEROEXPORT)
    mSettings.cfg.zeroExport.setZeroExport(&this->zeroExport);
    #endif

    #if defined(PLUGIN_BATTERY)
    mSettings.cfg.battery.setBattery(&this->battery);
    #endif

    mutexSendIv = xSemaphoreCreateBinaryStatic(&mutexSendIvBuffer);
    xSemaphoreGive(mutexSendIv);
}


//-----------------------------------------------------------------------------
void app::setup() {
    #if defined(ESP32)
        esp_task_wdt_init(WDT_TIMEOUT_SECONDS, true);
        esp_task_wdt_add(NULL);
    #endif

    resetSystem();
    esp_task_wdt_reset();

    mSettings.setup(mConfig);
    ah::Scheduler::setup();


    esp_task_wdt_reset();

    // #if defined(UTIL_PSRAM)
    //     PSRAM::instance().init();
    //     size_t sizeTotal = PSRAM::instance().getTotalPSRAM();
    //     size_t sizeUsed = PSRAM::instance().getUsedPSRAM();
    //     if (sizeTotal > 0) {
    //         Log.info("✅ Es sind %d von %d Bytes PSRAM verfügbar.", (sizeTotal - sizeUsed), sizeTotal);
    //     } else {
    //         Log.info("❌ Es wurde Kein PSRAM gefunden.");
    //     }
    // #endif /*UTIL_PSRAM*/

    #if defined(UTIL_I2C)
#warning("Im nächsten Schritt muss die I2C Konfiguration mit den Erweiterungen auf eine eigene Seite gelegt werden.");
    if ((this->mConfig->display.type > 0) && (this->mConfig->display.type < 10)) {
        I2C::instance().init(this->mConfig->display.disp_data, this->mConfig->display.disp_clk);

        #if defined(UTIL_RTC)
            RTC::instance().init();
            if (this->mTimestamp == 0)
            this->mTimestamp = RTC::instance().getTimestamp();
        #endif /*UTIL_RTC*/

        // #if defined(UTIL_STORE)
        //     STORE::instance().setConfigI2C(256, 0x57);
        //     STORE::instance().setConfigFILE(256, "/store.bin");
        //     STORE::instance().setMode(store_mode_t::STORE_MODE_I2C);
        //     STORE::instance().init();
        // #endif /*UTIL_STORE*/

    }
    #endif /*UTIL_I2C*/

    esp_task_wdt_reset();

    #if defined(UTIL_I2C)
#warning("Im nächsten Schritt muss die I2C Konfiguration mit den Erweiterungen auf eine eigene Seite gelegt werden.");
    if ((this->mConfig->display.type > 0) && (this->mConfig->display.type < 10)) {
        I2C::instance().init(this->mConfig->display.disp_clk, this->mConfig->display.disp_data);
    }
    #endif /*UTIL_I2C*/

    esp_task_wdt_reset();

    bool ethEnable = false;
    #if defined(ETHERNET)
    this->mNetwork = static_cast<Network*>(new EthernetEsp32());
    ethEnable = this->mConfig->eth.enabled;
    NetworkConfig::EthPinout ethPinout(
        this->mConfig->eth.pinCs,
        this->mConfig->eth.pinSclk,
        this->mConfig->eth.pinMiso,
        this->mConfig->eth.pinMosi,
        this->mConfig->eth.pinIrq,
        this->mConfig->eth.pinRst
    );
    #else
        #if defined(ESP32)
        this->mNetwork = static_cast<Network*>(new WifiEsp32());
        #else
        this->mNetwork = static_cast<Network*>(new WifiEsp8266());
        #endif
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

    this->ntp = new NtpUpdate([this](uint32_t gotTime) { this->onNtpUpdate(gotTime); });
    this->ntp->setup(mConfig->ntp.addr, mConfig->ntp.port);

    esp_task_wdt_reset();

    mCommunication.setup(&mConfig->serial.debug, &mConfig->serial.privacyLog, &mConfig->serial.printWholeTrace);
    mCommunication.addPayloadListener([this] (uint8_t cmd, Inverter *iv) { payloadEventListener(cmd, iv); });
    #if defined(PLUGIN_ZEROEXPORT) || defined(ENABLE_MQTT)
    mCommunication.addPowerLimitAckListener([this] (Inverter *iv) {
        #if defined(PLUGIN_ZEROEXPORT)
            zeroExport.eventAckSetLimit(iv);
        #endif /*PLUGIN_ZEROEXPORT*/
        #if defined(ENABLE_MQTT)
            if(mMqttEnabled)
                mMqtt.setPowerLimitAck(iv);
        #endif
    });
    #endif /*defined(PLUGIN_ZEROEXPORT) || defined(ENABLE_MQTT)*/
    #if defined(PLUGIN_ZEROEXPORT)
    mCommunication.addPowerPowerAckListener([this] (Inverter *iv) {
        zeroExport.eventAckSetPower(iv);
    });
    mCommunication.addPowerRebootAckListener([this] (Inverter *iv) {
        zeroExport.eventAckSetReboot(iv);
    });
    #endif /*PLUGIN_ZEROEXPORT*/

    esp_task_wdt_reset();

    // when WiFi is in client mode, then enable mqtt broker
    #if defined(ENABLE_MQTT)
    mMqttEnabled = (mConfig->mqtt.broker[0] > 0);
    if (mMqttEnabled) {
        mMqtt.setup(&mConfig->mqtt, mConfig->sys.deviceName, mVersion, mConfig->dtu.sendInterval);
        mCommunication.addAlarmListener([this](Inverter *iv) { mMqtt.alarmEvent(iv); });
    }
    #endif
    setupLed();

    esp_task_wdt_reset();

    this->web.setup(mConfig
        #if defined(PLUGIN_ZEROEXPORT)
        , &this->zeroExport
        #endif
        #if defined(PLUGIN_POWERMETER)
        , &this->powermeter
        #endif
        #if defined(PLUGIN_CONSUMER)
        , &this->consumer
        #endif
        #if defined(PLUGIN_BATTERY)
        , &this->battery
        #endif
    );
    this->api.setup(&mSettings
        #if defined(PLUGIN_ZEROEXPORT)
        , &this->zeroExport
        #endif
        #if defined(PLUGIN_POWERMETER)
        , &this->powermeter
        #endif
        #if defined(PLUGIN_CONSUMER)
        , &this->consumer
        #endif
        #if defined(PLUGIN_BATTERY)
        , &this->battery
        #endif
    );

    mProtection = Protection::getInstance(mConfig->sys.adminPwd);

    #ifdef ENABLE_SYSLOG
    mDbgSyslog.setup(mConfig); // be sure to init after this->web.setup (webSerial uses also debug callback)
    #endif
    // Plugins
    mMaxPower.setup(&mSys, &mTimestamp, mConfig->dtu.sendInterval);
    #if defined(PLUGIN_DISPLAY)
    if (DISP_TYPE_T0_NONE != mConfig->display.type)
        #if defined(ESP32)
        this->display.setup(&mConfig->display);
        #else
        this->display.setup(this, &mConfig->display, &mSys, &mTimestamp);
        #endif
    #endif

    esp_task_wdt_reset();

    // Plugin ZeroExport
    #if defined(PLUGIN_ZEROEXPORT)
    zeroExport.setup(&mConfig->zeroExport, &this->powermeter, mConfig->mqtt.topic, &mMqtt);
    #endif /*PLUGIN_ZEROEXPORT*/
    // Plugin ZeroExport - Ende

    // Plugin Powermeter
    #if defined(PLUGIN_POWERMETER)
    this->powermeter.setup(&mConfig->powermeter, mConfig->mqtt.topic, &mMqtt);
    #endif /*PLUGIN_POWERMETER*/
    // Plugin Powermeter - Ende

    // Plugin Consumer
    #if defined(PLUGIN_CONSUMER)
    this->consumer.setup(&mConfig->consumer, &this->powermeter, mConfig->mqtt.topic, &mMqtt);
    #endif /*PLUGIN_CONSUMER*/
    // Plugin Consumer - Ende

    // Plugin Battery
    #if defined(PLUGIN_BATTERY)
    this->battery.setup(&mConfig->battery, mConfig->mqtt.topic, &mMqtt);
    #endif /*PLUGIN_BATTERY*/
    // Plugin Battery - Ende

    #if defined(ENABLE_HISTORY)
    mHistory.setup(&mConfig->dtu);
    #endif /*ENABLE_HISTORY*/

    mPubSerial.setup(&mConfig->serial, &mSys, &mTimestamp);

    //mImprov.setup(this, mConfig->sys.deviceName, mVersion);

    #if defined(ENABLE_SIMULATOR)
    this->simulator.setup(0);
    this->simulator.addPayloadListener([this](uint8_t cmd, Inverter *iv) { payloadEventListener(cmd, iv); });
    #endif /*ENABLE_SIMULATOR*/

    esp_task_wdt_reset();
    regularTickers();
}

//-----------------------------------------------------------------------------
void app::loop(void) {
    esp_task_wdt_reset();

    mSys.loop();

    ah::Scheduler::loop();
    mCommunication.loop();

    mNetwork->loop();
    this->web.loop();

    #if defined(ENABLE_MQTT)
    if (mMqttEnabled && mNetworkConnected)
        mMqtt.loop();
    #endif

    yield();

    // Plugin ZeroExport
    #if defined(PLUGIN_ZEROEXPORT)
    if(mConfig->nrf.enabled || mConfig->cmt.enabled) {
        this->zeroExport.loop();
    }
    #endif
    // Plugin ZeroExport - Ende

    yield();

    // Plugin Powermeter
    #if defined(PLUGIN_POWERMETER)
    this->powermeter.loop();
    #endif
    // Plugin Powermeter - Ende

    yield();

    // Plugin Consumer
    #if defined(PLUGIN_CONSUMER)
    this->consumer.loop();
    #endif
    // Plugin Consumer - Ende

    yield();

    // Plugin Battery
    #if defined(PLUGIN_BATTERY)
    this->battery.loop();
    #endif
    // Plugin Battery - Ende

    yield();
}

//-----------------------------------------------------------------------------
void app::onNetwork(bool connected) {
    mNetworkConnected = connected;
    #if defined(ENABLE_MQTT)
    if (mMqttEnabled) {
        resetTickerByName("mqttS");
        resetTickerByName("mqttM");
    }
    #endif

    if(connected) {
        this->ntp->updateTime(this->mNetwork->isWiredConnection());

        resetTickerByName("tSend");
        every([this]() { tickSend(); }, mConfig->dtu.sendInterval, "tSend");

        #if defined(ENABLE_MQTT)
        if (mMqttEnabled) {
            everySec([this]() { mMqtt.tickerSecond(); }, "mqttS");
            everyMin([this]() { mMqtt.tickerMinute(); }, "mqttM");
        }
        #endif /*ENABLE_MQTT*/
    }
}

//-----------------------------------------------------------------------------
void app::regularTickers(void) {
    Log.debug("regularTickers");
    everySec([this]() { mProtection->tickSecond(); }, "prot");
    everySec([this]() { this->ntp->tickSecond(); }, "net");

    every([this]() { tickSend(); }, mConfig->dtu.sendInterval, "tSend");
    every([this]() { this->ntp->updateTime(this->mNetwork->isWiredConnection()); }, mConfig->ntp.interval * 60, "ntp");

    if (mConfig->dtu.rstValsNotAvail)
        everyMin([this]() { tickMinute(); }, "tMin");

    // Plugins
    #if defined(PLUGIN_DISPLAY)
    if (DISP_TYPE_T0_NONE != mConfig->display.type)
        everySec([this]() { this->display.tickerSecond(); }, "disp");
    #endif

    // Plugin ZeroExport
    #if defined(PLUGIN_ZEROEXPORT)
    everySec(std::bind(&ZeroExport::tickSecond, &zeroExport), "ZeroExport");
    #endif
    // Plugin ZeroExport - Ende

    every([this]() { mPubSerial.tick(); }, 5, "uart");
    //everySec([this]() { mImprov.tickSerial(); }, "impro");

    #if defined(ENABLE_HISTORY)
    everySec([this]() { mHistory.tickerSecond(); }, "hist");
    #endif /*ENABLE_HISTORY*/

    #if defined(ENABLE_SIMULATOR)
    every([this]() {this->simulator.tick(); }, 5, "sim");
    #endif /*ENABLE_SIMULATOR*/
}

//-----------------------------------------------------------------------------
void app::onNtpUpdate(uint32_t utcTimestamp) {
    if(0 == utcTimestamp) {
        // try again in 5s
        once([this]() { this->ntp->updateTime(this->mNetwork->isWiredConnection()); }, 5, "ntp");
    } else {
        mTimestamp = utcTimestamp;
        Log.info("[NTP]: %s UTC", ah::getDateTimeStr(mTimestamp).c_str());

        #if defined(UTIL_RTC)
            RTC::instance().setTimestamp(mTimestamp);
        #endif /*UTIL_RTC*/

        uint32_t localTime = gTimezone.toLocal(mTimestamp);
        uint32_t midTrig = gTimezone.toUTC(localTime - (localTime % 86400) + 86400);  // next midnight local time
        resetTickerByName("midNi");
        onceAt([this]() { tickMidnight(); }, midTrig, "midNi");

        if (mConfig->sys.schedReboot) {
            uint32_t rebootTrig = gTimezone.toUTC(localTime - (localTime % 86400) + 86410);  // reboot 10 secs after midnght
            resetTickerByName("midRe");
            onceAt([this]() { tickReboot(); }, rebootTrig, "midRe");
        }

        if ((0 == mSunrise) && (0.0 != mConfig->sun.lat) && (0.0 != mConfig->sun.lon)) {
            mCalculatedTimezoneOffset = (int8_t)((mConfig->sun.lon >= 0 ? mConfig->sun.lon + 7.5 : mConfig->sun.lon - 7.5) / 15) * 3600;
            tickCalcSunrise();
        }
    }
}

//-----------------------------------------------------------------------------
void app::tickCalcSunrise(void) {
    if (mSunrise == 0)                                          // on boot/reboot calc sun values for current time
        ah::calculateSunriseSunset(mTimestamp, mCalculatedTimezoneOffset, mConfig->sun.lat, mConfig->sun.lon, &mSunrise, &mSunset);

    if (mTimestamp > (mSunset + mConfig->sun.offsetSecEvening))        // current time is past communication stop, calc sun values for next day
        ah::calculateSunriseSunset(mTimestamp + 86400, mCalculatedTimezoneOffset, mConfig->sun.lat, mConfig->sun.lon, &mSunrise, &mSunset);

    tickIVCommunication();

    uint32_t nxtTrig = mSunset + mConfig->sun.offsetSecEvening + 60;    // set next trigger to communication stop, +60 for safety that it is certain past communication stop
    onceAt([this]() { tickCalcSunrise(); }, nxtTrig, "Sunri");
    if (mMqttEnabled) {
        tickSun();
        nxtTrig = mSunrise + mConfig->sun.offsetSecMorning + 1;         // one second safety to trigger correctly
        onceAt([this]() { tickSunrise(); }, nxtTrig, "mqSr");    // trigger on sunrise to update 'dis_night_comm'
    }
}

//-----------------------------------------------------------------------------
void app::tickIVCommunication(void) {
    bool restartTick = false;
    uint32_t zeroValues = 0;
    uint32_t nxtTrig = 0;

    mSys.loopThroughInverters([this, &nxtTrig, &zeroValues, &restartTick](Inverter* iv) {
        iv->commEnabled = !iv->disableNightCommunication; // if sun.disNightCom is false, communication is always on
        if (!iv->commEnabled) {  // inverter communication only during the day
            if (mTimestamp < (mSunrise + mConfig->sun.offsetSecMorning)) { // current time is before communication start, set next trigger to communication start
                nxtTrig = mSunrise + mConfig->sun.offsetSecMorning;
                if(mConfig->dtu.rstValsCommStart)
                    zeroValues = nxtTrig;
            } else {
                if (mTimestamp >= (mSunset + mConfig->sun.offsetSecEvening)) { // current time is past communication stop, nothing to do. Next update will be done at midnight by tickCalcSunrise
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
            zeroValues = mTimestamp + mConfig->dtu.sendInterval;
    });

    if(restartTick) // at least one inverter
        onceAt([this]() { tickIVCommunication(); }, nxtTrig, "ivCom");

    if (0 != zeroValues) // at least one inverter
        onceAt([this]() { tickZeroValues(); }, zeroValues, "tZero");
}

//-----------------------------------------------------------------------------
void app::tickSun(void) {
    // only used and enabled by MQTT (see setup())
    #if defined(ENABLE_MQTT)
    mMqtt.tickerSun(mSunrise, mSunset, mConfig->sun.offsetSecMorning, mConfig->sun.offsetSecEvening);
    #endif
}

//-----------------------------------------------------------------------------
void app::tickSunrise(void) {
    // only used and enabled by MQTT (see setup())
    #if defined(ENABLE_MQTT)
    mMqtt.tickerSun(mSunrise, mSunset, mConfig->sun.offsetSecMorning, mConfig->sun.offsetSecEvening, true);
    #endif
}

//-----------------------------------------------------------------------------
void app::tickZeroValues(void) {
    zeroIvValues(!CHECK_AVAIL, SKIP_YIELD_DAY);
}

//-----------------------------------------------------------------------------
void app::tickMinute(void) {
    // only triggered if 'reset values on no avail is enabled'

    zeroIvValues(CHECK_AVAIL, SKIP_YIELD_DAY);
}

//-----------------------------------------------------------------------------
void app::tickMidnight(void) {
    uint32_t localTime = gTimezone.toLocal(mTimestamp);
    uint32_t nxtTrig = gTimezone.toUTC(localTime - (localTime % 86400) + 86400);  // next midnight local time
    resetTickerByName("midNi");
    onceAt([this]() { tickMidnight(); }, nxtTrig, "midNi");

    mSys.loopThroughInverters([this](Inverter* iv) {
        // reset alarms
        if(InverterStatus::OFF == iv->getStatus())
            iv->reset();
    });

    if (mConfig->dtu.rstValsAtMidNight) {
        zeroIvValues(!CHECK_AVAIL, !SKIP_YIELD_DAY);

        #if defined(ENABLE_MQTT)
        if (mMqttEnabled)
            mMqtt.tickerMidnight();
        #endif
    }

    #if defined(PLUGIN_ZEROEXPORT)
        zeroExport.tickMidnight();
    #endif /*defined(PLUGIN_ZEROEXPORT)*/
}

//-----------------------------------------------------------------------------
void app::tickSend(void) {
    uint8_t fill = mCommunication.getFillState();
    uint8_t max = mCommunication.getMaxFill();
    if((max-mSys.getNumInverters()) <= fill) {
        Log.warn("send queue almost full, consider to increase interval, %d of %d entries used", fill, max);
    }

    mSys.loopThroughInverters([this](Inverter* iv) { sendIv(iv); });
    updateLed();
}

//-----------------------------------------------------------------------------
void app::sendIv(Inverter *iv) {
    xSemaphoreTake(mutexSendIv, portMAX_DELAY);

    if(iv->enable) {
        if(!iv->commEnabled) {
            Log.info("(#%d) no communication to the inverter (night time)", iv->getIndex());
            if(InverterStatus::OFF != iv->getStatus())
                iv->checkProducing(); // update status
        } else {
            if(InverterStatus::PRODUCING != iv->getStatus())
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

//-----------------------------------------------------------------------------
void app:: zeroIvValues(bool checkAvail, bool skipYieldDay) {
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

        payloadEventListener(RealTimeRunData_Debug, iv);
    });
}

//-----------------------------------------------------------------------------
void app::resetSystem(void) {
    snprintf(mVersion, sizeof(mVersion), "%d.%d.%d.%d", VERSION_MAJOR, VERSION_MINOR, VERSION_PATCH, VERSION_DEV);
    snprintf(mVersionModules, sizeof(mVersionModules), "%s",
    #ifdef ENABLE_PROMETHEUS_EP
        "P"
    #endif

    #ifdef ENABLE_MQTT
        "M"
    #endif

    #ifdef PLUGIN_DISPLAY
        "D"
    #endif

    #ifdef ENABLE_HISTORY
        "H"
    #endif

    #ifdef AP_ONLY
        "A"
    #endif

    #ifdef ENABLE_SYSLOG
        "Y"
    #endif

    #ifdef ENABLE_SIMULATOR
        "S"
    #endif

        "-"
    #ifdef LANG_DE
        "de"
    #else
        "en"
    #endif
    );

#ifdef AP_ONLY
    mTimestamp = 1;
#endif
    mMqttEnabled = false;

    mSendLastIvId = 0;
    mShowRebootRequest = false;
    mSavePending = false;
    mSaveReboot = false;

    mNetworkConnected = false;
}

//-----------------------------------------------------------------------------
void app::mqttConnectCb(void) {
    #if defined(PLUGIN_POWERMETER)
        this->powermeter.onMqttConnect();
    #endif

    #if defined(PLUGIN_ZEROEXPORT)
        this->zeroExport.onMqttConnect();
    #endif

    #if defined(PLUGIN_CONSUMER)
        this->consumer.onMqttConnect();
    #endif

    #if defined(PLUGIN_BATTERY)
        this->battery.onMqttConnect();
    #endif
}

//-----------------------------------------------------------------------------
void app::mqttSubRxCb(const char* topic, const uint8_t* payload, size_t len, size_t index, size_t total)
{
    if (mConfig->serial.debug) {
        Log.info("got topic: %s", topic);
    }

    #if defined(PLUGIN_POWERMETER)
        if (this->powermeter.onMqttMessage(topic, payload, len))
            return;
    #endif

    #if defined(PLUGIN_BATTERY)
        if (this->battery.onMqttMessage(topic, payload, len))
            return;
    #endif

    #if defined(PLUGIN_ZEROEXPORT)
        if (zeroExport.onMqttMessage(topic, payload, len))
            return;
    #endif

    #if defined(PLUGIN_CONSUMER)
        if (this->consumer.onMqttMessage(topic, payload, len))
            return;
    #endif

    // AhoyTopic ist für Ahoy
    int baseTopicLen = strlen(mConfig->mqtt.topic) + strlen("/ctrl") + 1;
    char baseTopic[baseTopicLen];

    strcpy(baseTopic, mConfig->mqtt.topic);  // copy mqtt.topic
    strcat(baseTopic, "/ctrl"); // '/ctrl' concat

    if (strncmp(topic, baseTopic, strlen(baseTopic)) == 0) {
        Log.info("got topic: %s", topic);
        const char* p = topic + strlen(baseTopic);

        // extract number from topic
        int IvID = -1;
        while (*p) {
            if (isdigit(*p)) {
                IvID = atoi(p);
                break;
            }
            p++;
        }

        // reset to pointer with offset
        p = topic + strlen(baseTopic);

        Inverter *iv = mSys.findInverterById(IvID);
        String sPayload = String((const char*)payload).substring(0, len);

        // ???/ctrl/limit/+             100 % oder 400 W
        if (strncmp(p, "/limit", strlen("/limit")) == 0) {
            // immer
            Log.info("limit #%d", IvID);

            iv->powerLimit[0] = static_cast<uint16_t>(sPayload.toInt() * 10.0);

            if (sPayload.endsWith("W"))
                iv->powerLimit[1] = AbsolutNonPersistent;
            else if (sPayload.endsWith("%"))
                iv->powerLimit[1] = RelativNonPersistent;

            if (iv->setDevControlRequest(ActivePowerContr))
                triggerTickSend(iv->getIndex());

            return;
        }

        // ???/ctrl/power/+             0/1
        if (strncmp(p, "/power", strlen("/power")) == 0) {
            // immer
            Log.info("power #%d", IvID);

            if (sPayload.equals("1") || sPayload.equals("true"))
            {
                if (iv->setDevControlRequest(TurnOn))
                    triggerTickSend(iv->getIndex());
            }
            else if (sPayload.equals("0") || sPayload.equals("false"))
            {
                if (iv->setDevControlRequest(TurnOff))
                    triggerTickSend(iv->getIndex());
            }
            return;
        }

        // ???/ctrl/restart/+           0/1
        if (strncmp(p, "/restart", strlen("/restart")) == 0) {
            // mit NR = WR
            if (IvID != -1) {
                Log.info("restart #%d", IvID);

                if (sPayload.equals("1") || sPayload.equals("true")) {
                    if (iv->setDevControlRequest(Restart)) {
                        triggerTickSend(iv->getIndex());
                    }
                    mMqtt.publish(topic, "successful", false, PubMqtt::QOS_2);
                }

            }
            // ohne NR = Ahoy
            else {
                //TODO: set mqtt-topic back to false (=>successful)? wait a moment
                Log.info("restart Ahoy");
                if (sPayload.equals("1") || sPayload.equals("true"))
                {
                    mMqtt.publish(topic, "successful", false, PubMqtt::QOS_2);
                    yield();
                    delay(1000);
                    yield();
                    ESP.restart();
                }
            }
            return;
        }
        return;
    }

/// TODO: discuss setup???
        // ???/setup/set_time           unix timestamp
/// TODO: Wunschdenken?

}

/*
            bool limitAbs = false;
            if(len > 0) {
                char *pyld = new char[len + 1];
                memcpy(pyld, payload, len);
                pyld[len] = '\0';
                if(NULL == strstr(topic, "limit"))
                    root[F("val")] = atoi(pyld);
                else
                    root[F("val")] = atof(pyld);

                if(pyld[len-1] == 'W')
                    limitAbs = true;
                delete[] pyld;
            }

            const char *p = topic + strlen(mCfgMqtt->topic);
            uint8_t pos = 0, elm = 0;
            char tmp[30];

            while(1) {
                if(('/' == p[pos]) || ('\0' == p[pos])) {
                    memcpy(tmp, p, pos);
                    tmp[pos] = '\0';
                    switch(elm++) {
                        case 1: root[F("path")] = String(tmp); break;
                        case 2:
                            if(strncmp("limit", tmp, 5) == 0) {
                                if(limitAbs)
                                    root[F("cmd")] = F("limit_nonpersistent_absolute");
                                else
                                    root[F("cmd")] = F("limit_nonpersistent_relative");
                            } else
                                root[F("cmd")] = String(tmp);
                            break;
                        case 3: root[F("id")] = atoi(tmp);   break;
                        default: break;
                    }
                    if('\0' == p[pos])
                        break;
                    p = p + pos + 1;
                    pos = 0;
                }
                pos++;
            }
*/
//-----------------------------------------------------------------------------
void app::setupLed(void) {
    uint8_t led_off = (mConfig->led.highActive) ? 0 : 255;
    for(uint8_t i = 0; i < 3; i ++) {
        if (mConfig->led.led[i] != DEF_PIN_OFF) {
            pinMode(mConfig->led.led[i], OUTPUT);
            analogWrite(mConfig->led.led[i], led_off);
        }
    }
}

//-----------------------------------------------------------------------------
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
        if (getMqttIsConnected()) {
            analogWrite(mConfig->led.led[1], led_on);
        } else {
            analogWrite(mConfig->led.led[1], led_off);
        }
    }

    if (mConfig->led.led[2] != DEF_PIN_OFF) {
        if((mTimestamp > (mSunset + mConfig->sun.offsetSecEvening)) || (mTimestamp < (mSunrise + mConfig->sun.offsetSecMorning)))
            analogWrite(mConfig->led.led[2], led_on);
        else
            analogWrite(mConfig->led.led[2], led_off);
    }
}




void app::subscribeExtern(const char *subTopic, uint8_t qos) {
    mMqtt.subscribeExtern(subTopic, qos);
}

void app::unsubscribeExtern(const char *subTopic) {
    mMqtt.unsubscribeExtern(subTopic);
}
