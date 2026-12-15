//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_DISPLAY)

    #include "plugins/display/Display.hpp"
    #include "hm/HeuristicInverter.hpp"
    #include "utils/Scheduler.hpp"

    #include <WiFi.h>

Display::Display(IApp* app, HmSystem* sys)
    : Component(Type::Display)
    , app {app}
    , sys {sys}
    , idTimer {Scheduler::InvalidTimerId}

    , taskHandle {nullptr}
    , tickSec {false}
    , displayData {}
    , newPayload {false}
    , lastPayloadTime {0}
    , lastOledLoopTime {0}
    , cfg {nullptr}
    #if defined(AHOY_MULTILINGUAL) && defined(DISPLAY_OLED_USED)
    , language {nullptr}
    #endif
    , refreshCycle {0}
    , wifiRssiIndex {0}
    , wifiRssiAverage {-99}
    , wifiRssiLastSent {-99}
    , wifiRssiInitialized {false}
    , radioRssiIndex {0}
    , radioRssiAverage {-99}
    , radioRssiLastSent {-99}
    , radioRssiInitialized {false}

    , subscriber {[this](std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data) {
        onDataUpdate(std::move(data));
    }}
    , acPower {0}
    , yieldDay {0}
    , yieldTotal {0}
    , worstRssi {0}
    , numActiveInverters {0}
    , lastDataUpdate {0}

    #if defined(DISPLAY_OLED_USED)
    , oled {}
    #endif /*DISPLAY_OLED_USED*/
    #if defined(ESP32)
        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154)
    , epaper154 {}
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154*/
    #endif
{
    this->preventLoopCall = true;
}

void Display::setup(SettingDisplay* cfg
    #if defined(AHOY_MULTILINGUAL) && defined(DISPLAY_OLED_USED)
                    ,
                    const std::string& language
    #endif
) {
    #if defined(AHOY_MULTILINGUAL) && defined(DISPLAY_OLED_USED)
    this->language = &language;
    this->oled.setLanguage(language);
    #endif
    this->cfg             = cfg;
    this->newPayload      = false;
    this->lastPayloadTime = millis(); // Initial setzen

    if (this->app->isNetworkConnected([](String ip) {}))
        this->networkUp = true;

    // screenSaver interpretieren: 0=off, 1=pixelShift, 2=motionSensor
    bool enablePixelShift   = (this->cfg->screenSaver == 1);
    bool enableMotionSensor = (this->cfg->screenSaver == 2);

    switch (this->cfg->type) {
    #if defined(DISPLAY_OLED_USED)
        DISPLAY_OLED_CASES // SSD1306 / SH1106 / SSD1309, I2C or SPI
        {
            this->refreshCycle = 0;
            this->oled.config(this->cfg->rot, this->cfg->pwrSaveAtIvOffline, enablePixelShift, this->cfg->contrast);

            // motion sensor only if screenSaver == 2
            this->oled.setMotionSensor(enableMotionSensor ? this->cfg->pirPin : -1);
            this->oled.setDisplayTimeControl(this->cfg->displayTimeControl, this->cfg->displayOffTime,
                                             this->cfg->displayOnTime);
            break;
        }
    #endif /*DISPLAY_OLED_USED*/

    #if defined(ESP32)
        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154)
        case DISP_TYPE_T10_EPAPER:
            this->refreshCycle = 0;
            this->epaper154.config(this->cfg->rot, this->cfg->pwrSaveAtIvOffline);
            break;
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154*/
    #endif
        default:
            Log.error(DebugPrint::Function::Display, "Display: Unknown display type %d\n", this->cfg->type);
            break;
    }

    // setup PIR pin for motion sensor
    #ifdef ESP32
    if ((this->cfg->screenSaver == 2) && (this->cfg->pirPin != DEF_PIN_OFF))
        pinMode(this->cfg->pirPin, INPUT);
    #else
    if ((this->cfg->screenSaver == 2) && (this->cfg->pirPin != DEF_PIN_OFF) && (this->cfg->pirPin != A0))
        pinMode(this->cfg->pirPin, INPUT);
    #endif

    xTaskCreatePinnedToCore((TaskFunction_t)loopStart, "display", 4096, this, TaskPriority, &this->taskHandle,
                            TaskCoreNumber);

    this->idTimer = Timer.everySec([this]() { tickSec = true; }, "Display");

    Data.subscribe(&this->subscriber);
}

void Display::onNetworkConnectionChanged(bool connected) {
    if (connected)
        this->networkUp = true;
}

void Display::onPayloadEvent(uint8_t cmd) {
    this->newPayload      = true;
    this->lastPayloadTime = millis(); // Zeitstempel bei jedem Payload aktualisieren
}

void Display::initHardware() {
    switch (this->cfg->type) {
    #if defined(DISPLAY_OLED_USED)
        DISPLAY_OLED_CASES // SSD1306 / SH1106 / SSD1309, I2C or SPI
        {
            const bool spi = (DISP_TYPE_T8_SSD1309_128X64 == this->cfg->type);

            // OledDriver handles I2C locking for each transaction.
            // SPI: data = MOSI
            const bool ok = spi ? this->oled.initSpi(this->cfg->disp_cs, this->cfg->disp_dc, this->cfg->disp_reset,
                                                     this->cfg->disp_clk, this->cfg->disp_data)
                                : this->oled.initI2c((DISP_TYPE_T2_SH1106_128X64 == this->cfg->type));
            if (!ok)
                Log.error(DebugPrint::Function::Display, "Display: OLED init failed\n");
            break;
        }
    #endif /*DISPLAY_OLED_USED*/

    #if defined(ESP32)
        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154)
        case DISP_TYPE_T10_EPAPER:
            this->epaper154.init(this->cfg->type, this->cfg->disp_cs, this->cfg->disp_dc, this->cfg->disp_reset,
                                 this->cfg->disp_busy, this->cfg->disp_clk, this->cfg->disp_data);
            break;
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154*/
    #endif
        default:
            break;
    }
}

void Display::loopStart(Display* c) {
    #if defined(DISPLAY_CLIENT_USE_WATCHDOG)
    esp_task_wdt_add(NULL);
    #endif

    c->initHardware();
    #if defined(DISPLAY_CLIENT_USE_WATCHDOG)
    esp_task_wdt_reset();
    #endif

    for (;;) {
        c->loop();
    #if defined(DISPLAY_CLIENT_USE_WATCHDOG)
        esp_task_wdt_reset();
    #endif
    }
}

uint32_t Display::loop() {
    #if defined(ENABLE_COMPONENT_TIMER)
    const uint32_t profileStartTimeUs = micros();
    #endif

    #if defined(ESP32)
    if (nullptr != this->cfg) {
        switch (this->cfg->type) {
        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154)
            case DISP_TYPE_T10_EPAPER:
                this->epaper154.refreshLoop();
                break;
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154*/
        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_370)
            case DISP_TYPE_T9_EPAPER:
                this->epaper370.refreshLoop();
                break;
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_370*/
        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_579)
            case DISP_TYPE_T12_EPAPER:
                this->epaper579.refreshLoop();
                break;
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_579*/
        }
    }
    #endif /*ESP32*/

    bool wasActive         = false;
    uint32_t loopStartTime = millis();

    #if ENABLE_PLUGIN_DISPLAY_DEBUG
    static uint32_t debugCounter = 0;
    #endif

    static uint32_t totalActiveLoops = 0;

    // OLED: draw, power save and motion handling, every ~100 ms
    #if defined(DISPLAY_OLED_USED)
    if (this->cfg && ((loopStartTime - this->lastOledLoopTime) >= 100)) {
        this->lastOledLoopTime = loopStartTime;

        switch (this->cfg->type) {
            DISPLAY_OLED_CASES {

                this->oled.setDisplayTimeControl(this->cfg->displayTimeControl, this->cfg->displayOffTime,
                                                 this->cfg->displayOnTime);
        #ifdef AHOY_MULTILINGUAL
                this->oled.setLanguage(*this->language);
        #endif
                this->oled.loop();
                break;
            }

            default:
                break;
        }
    }
    #endif /*DISPLAY_OLED_USED*/

    if (this->networkUp.exchange(false)) {
        wasActive = true;
        DataScreen();
        this->lastPayloadTime = millis();
    }

    if (tickSec) {
        wasActive = true;
        totalActiveLoops++;
        tickSec = false;
        // Prüfe ob zu lange kein Payload kam (Timeout)
        bool payloadTimeout = (millis() - this->lastPayloadTime) > PAYLOAD_TIMEOUT;

    #if ENABLE_PLUGIN_DISPLAY_DEBUG
        if (payloadTimeout) {
            uint32_t timeSincePayload = millis() - this->lastPayloadTime;
            Log.info(DebugPrint::Function::Display, "Display: Payload timeout triggered after %lu ms\n",
                     timeSincePayload);
        }
    #endif

        // update display data on new payload or timeout
        if (this->newPayload || payloadTimeout) {
            DataScreen();
            this->newPayload = false;

            if (payloadTimeout)
                this->lastPayloadTime = millis();
        }

    // ePaper tickers
    #if defined(ESP32)
        switch (this->cfg->type) {
        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154)
            case DISP_TYPE_T10_EPAPER:
                this->epaper154.tickerSecond();
                break;
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154*/

        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_370)
            case DISP_TYPE_T9_EPAPER:
                this->epaper370.tickerSecond();
                break;
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_370*/

        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_579)
            case DISP_TYPE_T12_EPAPER:
                this->epaper579.tickerSecond();
                this->epaper579.tickForecastUpdate();
                break;
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_579*/

            default:
                break;
        }
    #endif /*ESP32*/
    }

    uint32_t processingTime = millis() - loopStartTime;

    // Adaptiver Delay
    uint32_t delayTime;
    if (wasActive) {
        if (processingTime > 50) {
            delayTime = 2; // Kritisch lange Verarbeitung
        } else if (processingTime > 20) {
            delayTime = 5; // Lange Verarbeitung
        } else if (processingTime > 10) {
            delayTime = 8; // Mittlere Verarbeitung
        } else {
            delayTime = 12; // Schnelle Verarbeitung
        }
    } else {
        // Unterscheidung nach Display-Typ für optimale Performance
        if (this->cfg) {
            switch (this->cfg->type) {
                case DISP_TYPE_T9_EPAPER:
                case DISP_TYPE_T10_EPAPER:
                case DISP_TYPE_T12_EPAPER:
                    delayTime = 100; // ePaper sehr langsam
                    break;
                case DISP_TYPE_T0_NONE:
                    delayTime = 200; // Kein Display - sehr lange Pausen
                    break;
                case DISP_TYPE_T1_SSD1306_128X64:
                case DISP_TYPE_T2_SH1106_128X64:
                case DISP_TYPE_T7_SSD1309_128X64:
                case DISP_TYPE_T8_SSD1309_128X64:
                    delayTime = motionSensorActive() ? 20 : 35; // OLED Displays - optimiert für async updates
                    break;
                default:
                    delayTime = motionSensorActive() ? 25 : 40; // LCD/andere OLED
                    break;
            }
        } else {
            delayTime = 50; // Fallback
        }
    }

    // Debug-Output alle 30 Sekunden
    #if ENABLE_PLUGIN_DISPLAY_DEBUG
    if (++debugCounter >= (30000 / delayTime)) {
        Log.info(DebugPrint::Function::Display,
                 "Display Task Stats: %lu active loops, avg delay: %lu ms, processing: %lu ms\n", totalActiveLoops,
                 delayTime, processingTime);
        debugCounter     = 0;
        totalActiveLoops = 0;
    }
    #endif

    #if defined(ENABLE_COMPONENT_TIMER)
    // Measure active Display task processing only. The task sleep below
    // must not be counted as CPU runtime.
    updateTimeInfo(micros() - profileStartTimeUs);
    #endif

    vTaskDelay(delayTime);

    return 0;
}

void Display::onDataUpdate(std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data) {
    for (const auto& [topic, point] : data) {
        switch (topic.field) {
            case static_cast<uint8_t>(AhoyLib::InverterField::Power):
                this->acPower = point.value;
                break;
            case static_cast<uint8_t>(AhoyLib::InverterField::YieldDay):
                this->yieldDay = point.value;
                break;
            case static_cast<uint8_t>(AhoyLib::InverterField::YieldTotal):
                this->yieldTotal = point.value;
                break;
            case static_cast<uint8_t>(AhoyLib::InverterField::NumberOfActiveInverters):
                this->numActiveInverters = point.value;
                break;
        }
        this->lastDataUpdate = point.timestamp;
    }
}

void Display::DataScreen() {
    if (DISP_TYPE_T0_NONE == this->cfg->type)
        return;

    // Average valid per-inverter RX RSSI values locally for the OLED only.
    // No new aggregate value is published to MQTT.
    worstRssi = -95;
    if (this->numActiveInverters > 0) {
        const auto search = DataManagement::SubscriptionTopic::makeInverter(
            DataManagement::SubscriptionTopic::ALL, AhoyLib::InverterCategory::Status, AhoyLib::InverterField::Rssi);
        const uint32_t now = Timer.getTimestamp();
        float rssiSum      = 0.0f;
        uint16_t rssiCount = 0;
        Data.getAllData(search, [now, &rssiSum, &rssiCount](const DataManagement::SubscriptionTopic& topic,
                                                            const DataManagement::DataPoint& point) {
            (void)topic;
            if (!point.isValid(now) || point.value > 0 || point.value < -100)
                return;
            rssiSum += point.value;
            ++rssiCount;
        });
        if (rssiCount > 0)
            worstRssi = static_cast<int8_t>(rssiSum / rssiCount);
    }

    // prepare display data
    this->displayData.nrProducing     = this->numActiveInverters;
    this->displayData.totalPower      = this->acPower;
    this->displayData.totalYieldDay   = this->yieldDay;
    this->displayData.totalYieldTotal = this->yieldTotal;
    bool nrf_en                       = this->app->getNrfEnabled();
    bool nrf_ok                       = nrf_en && this->sys->getRadio(Radio::Type::NRF)->isChipConnected();
    #if defined(ESP32)
    bool cmt_en = this->app->getCmtEnabled();
    bool cmt_ok = cmt_en && this->sys->getRadio(Radio::Type::CMT)->isChipConnected();
    #else
    bool cmt_en = false;
    bool cmt_ok = false;
    #endif
    this->displayData.RadioSymbol = (nrf_ok && !cmt_en) || (cmt_ok && !nrf_en) || (nrf_ok && cmt_ok);
    this->displayData.WifiSymbol  = (WiFi.status() == WL_CONNECTED);
    #if defined(ENABLE_MQTT)
    this->app->getMqttInfos([this](const bool connected, const uint8_t reason, const uint32_t rx, const uint32_t tx,
                                   const uint32_t notConnected,
                                   const uint32_t publishDelay[]) { this->displayData.MQTTSymbol = connected; });
    #endif
    this->displayData.RadioRSSI = worstRssi;
    int8_t currentWifiRssi      = (WiFi.status() == WL_CONNECTED) ? WiFi.RSSI() : -95;
    int8_t smoothedWifiRssi     = updateWifiRssi(currentWifiRssi);
    int8_t smoothedRadioRSSI    = updateRadioRssi(worstRssi);

    // provide localized times to display classes
    uint32_t utc = Timer.getTimestamp();
    if (utc > 1000000)
        this->displayData.utcTs = utc;
    else
        this->displayData.utcTs = 0;
    const auto [sunrise, sunset]      = this->app->getSunriseSunSet();
    this->displayData.pGraphStartTime = sunrise;
    this->displayData.pGraphEndTime   = sunset;

    switch (this->cfg->type) {
    #if defined(DISPLAY_OLED_USED)
        DISPLAY_OLED_CASES
        // drawn in oled.loop()
        this->oled.setData(round(this->acPower), round(this->yieldDay), round(this->yieldTotal),
                           this->numActiveInverters, this->app->getIp(),
                           this->app->isNetworkConnected([](String ip) {}), this->app->getDeviceName(),
                           smoothedWifiRssi, smoothedRadioRSSI);
        break;
    #endif /*DISPLAY_OLED_USED*/

    #if defined(ESP32)
        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154)
        case DISP_TYPE_T10_EPAPER:
            this->epaper154.requestAsyncUpdate(
                round(this->acPower), round(this->yieldDay), round(this->yieldTotal), this->numActiveInverters,
                this->app->getIp(), this->app->isNetworkConnected([](String ip) {}), this->app->getDeviceName());

            this->epaper154.processAsyncUpdate();

            this->refreshCycle++;
            if (this->refreshCycle > 500) {
                this->epaper154.fullRefresh();
                this->refreshCycle = 0;
            }
            break;
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154*/

        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_370)
        case DISP_TYPE_T9_EPAPER:
            this->epaper370.requestAsyncUpdate(round(this->acPower), round(this->yieldDay), round(this->yieldTotal),
                                               this->numActiveInverters, this->app->getIp(),
                                               this->app->isNetworkConnected([](String ip) {}),
                                               this->app->getDeviceName(), smoothedWifiRssi, smoothedRadioRSSI);

            this->epaper370.processAsyncUpdate();

            this->refreshCycle++;
            if (this->refreshCycle > 500) {
                this->epaper370.fullRefresh();
                this->refreshCycle = 0;
            }
            break;
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_370*/

        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_579)
        case DISP_TYPE_T12_EPAPER:
            this->epaper579.requestAsyncUpdate(round(this->acPower), round(this->yieldDay), round(this->yieldTotal),
                                               this->numActiveInverters, this->app->getIp(),
                                               this->app->isNetworkConnected([](String ip) {}),
                                               this->app->getDeviceName(), smoothedWifiRssi, smoothedRadioRSSI);

            this->epaper579.processAsyncUpdate();

            this->refreshCycle++;
            if (this->refreshCycle > 1000) {
                this->epaper579.fullRefresh();
                this->refreshCycle = 0;
            }
            break;
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_579*/

        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SHARP)
        case DISP_TYPE_T11_SHARP:
            this->sharp.requestAsyncUpdate(round(this->acPower), round(this->yieldDay), round(this->yieldTotal),
                                           this->numActiveInverters, this->app->getIp(),
                                           this->app->isNetworkConnected([](String ip) {}), this->app->getDeviceName(),
                                           smoothedWifiRssi);

            this->sharp.processAsyncUpdate();
            break;
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SHARP*/
    #endif
    }
}

bool Display::motionSensorActive() {
    if ((this->cfg->screenSaver == 2) && (this->cfg->pirPin != DEF_PIN_OFF)) {
    #if defined(ESP8266)
        if (this->cfg->pirPin == A0)
            return (analogRead(A0) >= 512);
        else
            return digitalRead(this->cfg->pirPin);
    #elif defined(ESP32)
        return digitalRead(this->cfg->pirPin);
    #endif
    } else
        return false;
}

int8_t Display::updateWifiRssi(int8_t newRssi) {
    // Ungültige Werte SOFORT abweisen
    if (newRssi > 0 || newRssi < -100) {
    #if DISPLAY_WIFI_RSSI
        Log.info(DebugPrint::Function::Display, "Display: Invalid WiFi RSSI %d - ignoring", newRssi);
    #endif
        return wifiRssiLastSent;
    }

    // Beim ersten Aufruf: Array mit aktuellem Wert füllen
    if (!wifiRssiInitialized) {
        for (uint8_t i = 0; i < WIFI_RSSI_SAMPLES; i++) {
            wifiRssiSamples[i] = newRssi;
        }
        wifiRssiAverage     = newRssi;
        wifiRssiLastSent    = newRssi;
        wifiRssiInitialized = true;
        return newRssi;
    }

    // Neuen Wert in Ring-Buffer speichern
    wifiRssiSamples[wifiRssiIndex] = newRssi;
    wifiRssiIndex                  = (wifiRssiIndex + 1) % WIFI_RSSI_SAMPLES;

    // Mittelwert berechnen
    int32_t sum = 0;
    for (uint8_t i = 0; i < WIFI_RSSI_SAMPLES; i++) {
        sum += static_cast<int32_t>(wifiRssiSamples[i]);
    }
    wifiRssiAverage = static_cast<int8_t>(sum / WIFI_RSSI_SAMPLES);

    #if DISPLAY_WIFI_RSSI
    Log.info(DebugPrint::Function::Display,
             "Display: WiFi RSSI samples: %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, avg: %d\n", wifiRssiSamples[0],
             wifiRssiSamples[1], wifiRssiSamples[1], wifiRssiSamples[3], wifiRssiSamples[4], wifiRssiSamples[5],
             wifiRssiSamples[6], wifiRssiSamples[7], wifiRssiSamples[8], wifiRssiSamples[9], wifiRssiAverage);
    #endif

    // Nur bei signifikanter Änderung neuen Wert zurückgeben
    if (!wifiRssiInitialized) {
        wifiRssiLastSent    = wifiRssiAverage;
        wifiRssiInitialized = true;
        return wifiRssiAverage;
    }

    // Prüfe ob Änderung groß genug ist
    int8_t diff = abs(wifiRssiAverage - wifiRssiLastSent);
    if (diff >= WIFI_RSSI_THRESHOLD) {
        wifiRssiLastSent = wifiRssiAverage;
        return wifiRssiAverage;
    }

    // Keine signifikante Änderung - letzten Wert zurückgeben
    return wifiRssiLastSent;
}

int8_t Display::updateRadioRssi(int8_t newRssi) {
    // Ungültige Werte SOFORT abweisen
    if (newRssi > 0 || newRssi < -100) {
    #if DISPLAY_RADIO_RSSI
        Log.info(DebugPrint::Function::Display, "Display: Invalid Radio RSSI %d - ignoring", newRssi);
    #endif
        return radioRssiLastSent; // Letzten gültigen Wert zurückgeben
    }

    // Beim ersten Aufruf: Array mit echtem Radio-Wert füllen
    if (!radioRssiInitialized) {
        for (uint8_t i = 0; i < RADIO_RSSI_SAMPLES; i++) {
            radioRssiSamples[i] = newRssi;
        }
        radioRssiAverage     = newRssi;
        radioRssiLastSent    = newRssi;
        radioRssiInitialized = true;
        return newRssi;
    }

    // Neuen Wert in Ring-Buffer speichern
    radioRssiSamples[radioRssiIndex] = newRssi;
    radioRssiIndex                   = (radioRssiIndex + 1) % RADIO_RSSI_SAMPLES;

    // Mittelwert berechnen
    int32_t sum = 0;
    for (uint8_t i = 0; i < RADIO_RSSI_SAMPLES; i++) {
        sum += static_cast<int32_t>(radioRssiSamples[i]);
    }
    radioRssiAverage = static_cast<int8_t>(sum / RADIO_RSSI_SAMPLES);

    #if DISPLAY_RADIO_RSSI
    Log.info(DebugPrint::Function::Display,
             "Display: Radio RSSI samples: %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, avg: %d\n", radioRssiSamples[0],
             radioRssiSamples[1], radioRssiSamples[2], radioRssiSamples[3], radioRssiSamples[4], radioRssiSamples[5],
             radioRssiSamples[6], radioRssiSamples[7], radioRssiSamples[8], radioRssiSamples[9], radioRssiAverage);
    #endif

    // Nur bei signifikanter Änderung neuen Wert zurückgeben
    if (!radioRssiInitialized) {
        radioRssiLastSent    = wifiRssiAverage;
        radioRssiInitialized = true;
        return wifiRssiAverage;
    }

    // Prüfe ob Änderung groß genug ist
    int8_t diff = abs(radioRssiAverage - radioRssiLastSent);
    if (diff >= RADIO_RSSI_THRESHOLD) {
        radioRssiLastSent = radioRssiAverage;
        return radioRssiAverage;
    }

    // Keine signifikante Änderung - letzten Wert zurückgeben
    return radioRssiLastSent;
}

#endif /*ENABLE_PLUGIN_DISPLAY*/
