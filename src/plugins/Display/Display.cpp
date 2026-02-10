//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_DISPLAY)

#include "Display.hpp"
#include "../../hm/HeuristicInverter.hpp"
#include "../../utils/Scheduler.hpp"

#include <WiFi.h>

Display::Display(IApp *app, HmSystem *sys)
    : Component(Type::Display)
    , app {app}
    , sys {sys}

    , taskHandle {nullptr}
    , tickSec {false}
    , displayData {}
    , newPayload {false}
    , lastPayloadTime {0}
    , cfg {nullptr}
    , refreshCycle {0}
    , wifiRssiIndex {0}
    , wifiRssiAverage {-99}
    , wifiRssiLastSent {-99}
    , wifiRssiInitialized {false}
    , radioRssiIndex {0}
    , radioRssiAverage {-99}
    , radioRssiLastSent {-99}
    , radioRssiInitialized {false}

    #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1306_128X64)
        , ssd1306 {}
    #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1306_128X64*/
    #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SH1106_128X64)
        , sh1106 {}
    #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SH1106_128X64*/
    #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1309_128X64) || defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SSD1309_128X64)
        , ssd1309 {}
    #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1309_128X64 || ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SSD1309_128X64*/
    #if defined(ESP32)
        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154)
            , epaper154 {}
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154*/
        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_370)
            , epaper370 {}
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_370*/
        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_579)
            , epaper579 {}
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_579*/
        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SHARP)
            , sharp {}
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SHARP*/
    #endif
{
    this->preventLoopCall = true;
}

void Display::setup(SettingDisplay *cfg) {
    this->cfg = cfg;
    this->newPayload = false;
    this->lastPayloadTime = millis();  // Initial setzen

    // screenSaver interpretieren: 0=off, 1=pixelShift, 2=motionSensor
    bool enablePixelShift = (this->cfg->screenSaver == 1);
    bool enableMotionSensor = (this->cfg->screenSaver == 2);

    switch (this->cfg->type) {
        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1306_128X64)
            // SSD1306 displays using dedicated library
            case DISP_TYPE_T1_SSD1306_128X64:   // SSD1306 I2C (ESP8266 + ESP32)
                this->refreshCycle = 0;
                #if defined(ENABLE_UTIL_I2C)
                    if (I2C::instance().lock(portMAX_DELAY)) {
                #endif /*ENABLE_UTIL_I2C*/
                        this->ssd1306.config(this->cfg->rot, this->cfg->pwrSaveAtIvOffline, enablePixelShift, this->cfg->contrast);
                        this->ssd1306.init(this->cfg->type, this->cfg->disp_data, this->cfg->disp_clk, 0x3C);  // I2C: data=SDA, clk=SCL
                #if defined(ENABLE_UTIL_I2C)
                        I2C::instance().unlock();
                    }
                #endif /*ENABLE_UTIL_I2C*/

                // Motion Sensor nur wenn screenSaver == 2
                if (enableMotionSensor) {
                    this->ssd1306.setMotionSensor(this->cfg->pirPin);
                } else {
                    this->ssd1306.setMotionSensor(-1);  // Deaktivieren
                }

                this->ssd1306.setApp(this->app);
                break;
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1306_128X64*/

        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SH1106_128X64)
            // SH1106 displays using dedicated library
            case DISP_TYPE_T2_SH1106_128X64:    // SH1106 I2C (ESP8266 + ESP32)
                this->refreshCycle = 0;
                #if defined(ENABLE_UTIL_I2C)
                    if (I2C::instance().lock(portMAX_DELAY)) {
                #endif /*ENABLE_UTIL_I2C*/
                        this->sh1106.config(this->cfg->rot, this->cfg->pwrSaveAtIvOffline, enablePixelShift, this->cfg->contrast);
                        this->sh1106.init(this->cfg->type, this->cfg->disp_data, this->cfg->disp_clk, 0x3C);  // I2C: data=SDA, clk=SCL
                #if defined(ENABLE_UTIL_I2C)
                        I2C::instance().unlock();
                    }
                #endif /*ENABLE_UTIL_I2C*/

                // Motion Sensor nur wenn screenSaver == 2
                if (enableMotionSensor) {
                    this->sh1106.setMotionSensor(this->cfg->pirPin);
                } else {
                    this->sh1106.setMotionSensor(-1);  // Deaktivieren
                }

                this->sh1106.setApp(this->app);
                break;
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SH1106_128X64*/

        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1309_128X64)
            // SSD1309 displays using dedicated library
            case DISP_TYPE_T7_SSD1309_128X64:   // SSD1309 I2C (ESP8266 + ESP32)
                this->refreshCycle = 0;
                #if defined(ENABLE_UTIL_I2C)
                    if (I2C::instance().lock(portMAX_DELAY)) {
                #endif /*ENABLE_UTIL_I2C*/
                        this->ssd1309.config(this->cfg->rot, this->cfg->pwrSaveAtIvOffline, enablePixelShift, this->cfg->contrast);
                        this->ssd1309.init(this->cfg->type, this->cfg->disp_data, this->cfg->disp_clk, 0x3C);  // I2C: data=SDA, clk=SCL
                #if defined(ENABLE_UTIL_I2C)
                        I2C::instance().unlock();
                    }
                #endif /*ENABLE_UTIL_I2C*/

                // Motion Sensor nur wenn screenSaver == 2
                if (enableMotionSensor) {
                    this->ssd1309.setMotionSensor(this->cfg->pirPin);
                } else {
                    this->ssd1309.setMotionSensor(-1);  // Deaktivieren
                }

                this->ssd1309.setApp(this->app);
                break;
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1309_128X64*/

        #if defined(ESP32)
            #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SSD1309_128X64)
                case DISP_TYPE_T8_SSD1309_128X64:   // SSD1309 SPI (ESP32 only)
                    this->refreshCycle = 0;
                    this->ssd1309.config(this->cfg->rot, this->cfg->pwrSaveAtIvOffline,
                                        enablePixelShift, this->cfg->contrast);
                    this->ssd1309.init(this->cfg->type, this->cfg->disp_cs, this->cfg->disp_dc,
                                    this->cfg->disp_reset, this->cfg->disp_clk, this->cfg->disp_data);
                                    // SPI: cs, dc, rst, clk, data

                    // Motion Sensor nur wenn screenSaver == 2
                    if (enableMotionSensor) {
                        this->ssd1309.setMotionSensor(this->cfg->pirPin);
                    } else {
                        this->ssd1309.setMotionSensor(-1);  // Deaktivieren
                    }

                    this->ssd1309.setApp(this->app);
                    break;
            #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SSD1309_128X64*/

            #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154)
                case DISP_TYPE_T10_EPAPER:
                    this->refreshCycle = 0;
                    this->epaper154.config(this->cfg->rot, this->cfg->pwrSaveAtIvOffline);
                    this->epaper154.init(this->cfg->type, this->cfg->disp_cs, this->cfg->disp_dc, this->cfg->disp_reset, this->cfg->disp_busy, this->cfg->disp_clk, this->cfg->disp_data);
                    break;
            #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154*/

            #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_370)
                case DISP_TYPE_T9_EPAPER:
                    this->refreshCycle = 0;
                    this->epaper370.config(this->cfg->rot, this->cfg->pwrSaveAtIvOffline);
                    this->epaper370.init(this->cfg->type, this->cfg->disp_cs, this->cfg->disp_dc, this->cfg->disp_reset, this->cfg->disp_busy, this->cfg->disp_clk, this->cfg->disp_data);
                    this->epaper370.setApp(this->app);
                    break;
            #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_370*/

            #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_579)
                case DISP_TYPE_T12_EPAPER:
                    this->refreshCycle = 0;
                    this->epaper579.config(this->cfg->rot, this->cfg->pwrSaveAtIvOffline);
                    this->epaper579.init(this->cfg->type, this->cfg->disp_cs, this->cfg->disp_dc, this->cfg->disp_reset, this->cfg->disp_busy, this->cfg->disp_clk, this->cfg->disp_data);
                    this->epaper579.setApp(this->app);
                    break;
            #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_579*/

            #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SHARP)
                case DISP_TYPE_T11_SHARP:
                    this->refreshCycle = 0;
                    this->sharp.config(this->cfg->rot, this->cfg->pwrSaveAtIvOffline);
                    this->sharp.init(this->cfg->disp_clk, this->cfg->disp_data, this->cfg->disp_cs);
                    this->sharp.setApp(this->app);
                    break;
            #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SHARP*/
        #endif

        default:
            Log.error("Display: Unknown display type %d\n", this->cfg->type);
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

    xTaskCreatePinnedToCore(
        (TaskFunction_t)loopStart,
        "display",
        4096,
        this,
        TaskPriority,
        &this->taskHandle,
        TaskCoreNumber
    );

    Timer.everySec([this]() {
        tickSec = true;
    }, Scheduler::Type::Display);
}

void Display::onPayloadEvent(uint8_t cmd) {
    this->newPayload = true;
    this->lastPayloadTime = millis();  // Zeitstempel bei jedem Payload aktualisieren
}

void Display::loopStart(Display* c) {
    #if defined(DISPLAY_CLIENT_USE_WATCHDOG)
        esp_task_wdt_add(NULL);
    #endif

    for (;;) {
        c->loop();
        #if defined(DISPLAY_CLIENT_USE_WATCHDOG)
            esp_task_wdt_reset();
        #endif
    }
}

void Display::loop() {
    #if defined(ESP32)
        if (nullptr != this->cfg) {
            switch (this->cfg->type)
            {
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

    bool wasActive = false;
    uint32_t loopStartTime = millis();

    #if ENABLE_PLUGIN_DISPLAY_DEBUG
        static uint32_t debugCounter = 0;
    #endif

    static uint32_t totalActiveLoops = 0;

    if(tickSec) {
        wasActive = true;
        totalActiveLoops++;
        tickSec = false;
        uint32_t start = millis();

        // Prüfe ob zu lange kein Payload kam (Timeout)
        bool payloadTimeout = (millis() - this->lastPayloadTime) > PAYLOAD_TIMEOUT;

        #if ENABLE_PLUGIN_DISPLAY_DEBUG
            if (payloadTimeout) {
                uint32_t timeSincePayload = millis() - this->lastPayloadTime;
                Log.info("Display: Payload timeout triggered after %lu ms\n", timeSincePayload);
            }
        #endif

        switch (this->cfg->type) {
            #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1306_128X64)
                case DISP_TYPE_T1_SSD1306_128X64:
                    // SSD1306 Loop für Motion Detection und interne Timing-Logik
                    this->ssd1306.loop(motionSensorActive());

                    // Nur bei newPayload oder Timeout die Daten aktualisieren
                    if (this->newPayload || payloadTimeout) {
                        DataScreen();  // Daten vorbereiten
                        this->newPayload = false;

                        // Bei Timeout den Timer zurücksetzen
                        if (payloadTimeout) {
                            this->lastPayloadTime = millis();
                        }
                    }
                    break;
            #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1306_128X64*/

            #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SH1106_128X64)
                case DISP_TYPE_T2_SH1106_128X64:
                    // SH1106 Loop für Motion Detection und interne Timing-Logik
                    this->sh1106.loop(motionSensorActive());

                    // Nur bei newPayload oder Timeout die Daten aktualisieren
                    if (this->newPayload || payloadTimeout) {
                        DataScreen();  // Daten vorbereiten
                        this->newPayload = false;

                        // Bei Timeout den Timer zurücksetzen
                        if (payloadTimeout) {
                            this->lastPayloadTime = millis();
                        }
                    }
                    break;
            #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SH1106_128X64*/

            #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1309_128X64) || defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SSD1309_128X64)
                case DISP_TYPE_T7_SSD1309_128X64:
                case DISP_TYPE_T8_SSD1309_128X64:
                    // SSD1309 Loop für Motion Detection und interne Timing-Logik
                    this->ssd1309.loop(motionSensorActive());

                    // Nur bei newPayload oder Timeout die Daten aktualisieren
                    if (this->newPayload || payloadTimeout) {
                        DataScreen();  // Daten vorbereiten
                        this->newPayload = false;

                        // Bei Timeout den Timer zurücksetzen
                        if (payloadTimeout) {
                            this->lastPayloadTime = millis();
                        }
                    }
                    break;
            #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1309_128X64 || ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SSD1309_128X64*/

            #if defined(ESP32)
                #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154)
                    case DISP_TYPE_T10_EPAPER:
                        // ePaper: Nur bei newPayload oder Timeout aktualisieren
                        if (this->newPayload || payloadTimeout) {
                            DataScreen();
                            this->newPayload = false;

                            // Bei Timeout den Timer zurücksetzen
                            if (payloadTimeout) {
                                this->lastPayloadTime = millis();
                            }
                        }

                        this->epaper154.tickerSecond();
                        break;
                #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154*/

                #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_370)
                    case DISP_TYPE_T9_EPAPER:
                    // ePaper: Nur bei newPayload oder Timeout aktualisieren
                    if (this->newPayload || payloadTimeout) {
                        DataScreen();
                        this->newPayload = false;

                        // Bei Timeout den Timer zurücksetzen
                        if (payloadTimeout) {
                            this->lastPayloadTime = millis();
                        }
                    }
                    this->epaper370.tickerSecond();
                        break;
                #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_370*/

                #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_579)
                    case DISP_TYPE_T12_EPAPER:
                        // ePaper: Nur bei newPayload oder Timeout aktualisieren
                        if (this->newPayload || payloadTimeout) {
                            DataScreen();
                            this->newPayload = false;

                            // Bei Timeout den Timer zurücksetzen
                            if (payloadTimeout) {
                                this->lastPayloadTime = millis();
                            }
                        }

                        this->epaper579.tickerSecond();
                        this->epaper579.tickForecastUpdate();
                        break;
                #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_579*/

                #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SHARP)
                    case DISP_TYPE_T11_SHARP:
                        // Sharp: Nur bei newPayload oder Timeout aktualisieren
                        if (this->newPayload || payloadTimeout) {
                            DataScreen();
                            this->newPayload = false;

                            // Bei Timeout den Timer zurücksetzen
                            if (payloadTimeout) {
                                this->lastPayloadTime = millis();
                            }
                        }
                        break;
                #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SHARP*/
            #endif
        }

        updateTimeInfo(millis() - start);
    }

    uint32_t processingTime = millis() - loopStartTime;

    // Adaptiver Delay
    uint32_t delayTime;
    if (wasActive) {
        if (processingTime > 50) {
            delayTime = 2;   // Kritisch lange Verarbeitung
        } else if (processingTime > 20) {
            delayTime = 5;   // Lange Verarbeitung
        } else if (processingTime > 10) {
            delayTime = 8;   // Mittlere Verarbeitung
        } else {
            delayTime = 12;  // Schnelle Verarbeitung
        }
    } else {
        // Unterscheidung nach Display-Typ für optimale Performance
        if (this->cfg) {
            switch(this->cfg->type) {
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
            Log.info("Display Task Stats: %lu active loops, avg delay: %lu ms, processing: %lu ms\n",
                        totalActiveLoops, delayTime, processingTime);
            debugCounter = 0;
            totalActiveLoops = 0;
        }
    #endif

    vTaskDelay(delayTime);
}

void Display::DataScreen() {
    if (DISP_TYPE_T0_NONE == this->cfg->type)
        return;

    float totalPower = 0.0;
    float totalYieldDay = 0.0;
    float totalYieldTotal = 0.0;

    uint8_t nrprod = 0;
    uint8_t nrsleep = 0;
    int8_t  worstRssi = 4;  // Startwert: bestes mögliches Signal

    bool allOff = true;

    this->sys->loopThroughInverters([this, &nrprod, &nrsleep, &totalPower, &totalYieldDay, &totalYieldTotal, &worstRssi, &allOff](Inverter* iv) {

    if (InverterStatus::PRODUCING == iv->getStatus())  // also updates inverter state engine
        nrprod++;
    else
        nrsleep++;

    if ((iv->getStatus() != InverterStatus::OFF) && (iv->getStatus() != InverterStatus::WAS_PRODUCING)) {  // consider only radio quality of inverters still communicating

        int8_t currentRssi;

        // Unterscheide zwischen NRF und CMT
        if (iv->getRadioType() == Radio::Type::NRF) {
            // NRF: Konvertiere Heuristik-Qualität zu Pseudo-RSSI
            int8_t quality = iv->heuristics.getMaxRfQuality();
            currentRssi = ivQuality2RadioRSSI(quality);
        }
        else if (iv->getRadioType() == Radio::Type::CMT) {
            // CMT: Verwende echtes RSSI
            #warning subscribe rssi
            int8_t cmtRssi = 0; //iv->getRssi();

            if(cmtRssi < 0)
                currentRssi = cmtRssi;
            else
                currentRssi = -95;
        }
        else {
            currentRssi = -95;
        }

        // Behalte den schlechtesten Wert (höchster negativer Wert)
        if (currentRssi < worstRssi) {
            worstRssi = currentRssi;
        }

        #warning subscribe Power AC
        //totalPower += iv->getChannelFieldValue(CH0, FLD_PAC, rec); // add only FLD_PAC from inverters still communicating
        allOff = false;

        #ifdef DISPLAY_RADIO_RSSI
        if (iv->getRadioType() == Radio::Type::NRF) {
            int8_t quality = iv->heuristics.getMaxRfQuality();
            Log.info("Display: Inv #%d (NRF) - Quality: %d, RSSI: %d dBm, worst: %d dBm",
                     iv->getIndex(), quality, currentRssi, worstRssi);
        } else if (iv->getRadioType() == Radio::Type::CMT) {
            Log.info("Display: Inv #%d (CMT) - RSSI: %d dBm, worst: %d dBm",
                     iv->getIndex(), currentRssi, worstRssi);
        }
        #endif
    }

    #warning subscribe Yield day
        //totalYieldDay += iv->getChannelFieldValue(CH0, FLD_YD, rec);
    #warning subscribe yield total
        //totalYieldTotal += iv->getChannelFieldValue(CH0, FLD_YT, rec);
    });

    if (allOff)
        worstRssi = -95;  // schlechtester möglicher Wert

    // prepare display data
    this->displayData.nrProducing = nrprod;
    this->displayData.nrSleeping = nrsleep;
    this->displayData.totalPower = totalPower;
    this->displayData.totalYieldDay = totalYieldDay;
    this->displayData.totalYieldTotal = totalYieldTotal;
    bool nrf_en = this->app->getNrfEnabled();
    bool nrf_ok = nrf_en && this->sys->getRadio(Radio::Type::NRF)->isChipConnected();
    #if defined(ESP32)
        bool cmt_en = this->app->getCmtEnabled();
        bool cmt_ok = cmt_en && this->sys->getRadio(Radio::Type::CMT)->isChipConnected();
    #else
        bool cmt_en = false;
        bool cmt_ok = false;
    #endif
    this->displayData.RadioSymbol = (nrf_ok && !cmt_en) || (cmt_ok && !nrf_en) || (nrf_ok && cmt_ok);
    this->displayData.WifiSymbol = (WiFi.status() == WL_CONNECTED);
    #if defined(ENABLE_MQTT)
        this->app->getMqttInfos([this](const bool connected, const uint8_t reason, const uint32_t rx, const uint32_t tx, const uint32_t notConnected, const uint32_t publishDelay[]) {
            this->displayData.MQTTSymbol = connected;
        });
    #endif
    this->displayData.RadioRSSI = worstRssi;
    int8_t currentWifiRssi = (WiFi.status() == WL_CONNECTED) ? WiFi.RSSI() : -95;
    int8_t smoothedWifiRssi = updateWifiRssi(currentWifiRssi);
    int8_t smoothedRadioRSSI = updateRadioRssi(worstRssi);

    // provide localized times to display classes
    uint32_t utc = Timer.getTimestamp();
    if (year(utc) > 2020)
        this->displayData.utcTs = gTimezone.toLocal(utc);
    else
        this->displayData.utcTs = 0;
    this->displayData.pGraphStartTime = gTimezone.toLocal(this->app->getSunrise());
    this->displayData.pGraphEndTime = gTimezone.toLocal(this->app->getSunset());

    switch (this->cfg->type) {
        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1306_128X64)
            case DISP_TYPE_T1_SSD1306_128X64:
                // SSD1306 async update with all necessary parameters
                this->ssd1306.requestAsyncUpdate(
                    round(totalPower),
                    round(totalYieldDay),
                    round(totalYieldTotal),
                    nrprod,
                    this->app->getIp(),
                    this->app->isNetworkConnected([](String ip) {}),
                    this->app->getDeviceName(),
                    smoothedWifiRssi,
                    smoothedRadioRSSI
                );

                // Process the update (non-blocking)
                #if defined(ENABLE_UTIL_I2C)
                    if (I2C::instance().lock(pdMS_TO_TICKS(100))) {
                #endif /*ENABLE_UTIL_I2C*/
                        this->ssd1306.processAsyncUpdate();
                #if defined(ENABLE_UTIL_I2C)
                        I2C::instance().unlock();
                    }
                #endif /*ENABLE_UTIL_I2C*/
                break;
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1306_128X64*/

        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SH1106_128X64)
            case DISP_TYPE_T2_SH1106_128X64:
                // SH1106 async update with all necessary parameters
                this->sh1106.requestAsyncUpdate(
                    round(totalPower),
                    round(totalYieldDay),
                    round(totalYieldTotal),
                    nrprod,
                    this->app->getIp(),
                    this->app->isNetworkConnected([](String ip) {}),
                    this->app->getDeviceName(),
                    smoothedWifiRssi,
                    smoothedRadioRSSI
                );

                // Process the update (non-blocking)
                #if defined(ENABLE_UTIL_I2C)
                    if (I2C::instance().lock(pdMS_TO_TICKS(100))) {
                #endif /*ENABLE_UTIL_I2C*/
                        this->sh1106.processAsyncUpdate();
                #if defined(ENABLE_UTIL_I2C)
                        I2C::instance().unlock();
                    }
                #endif /*ENABLE_UTIL_I2C*/
                break;
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SH1106_128X64*/

        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1309_128X64) || defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SSD1309_128X64)
            case DISP_TYPE_T7_SSD1309_128X64:
            case DISP_TYPE_T8_SSD1309_128X64:
                // SSD1309 async update with all necessary parameters
                this->ssd1309.requestAsyncUpdate(
                    round(totalPower),
                    round(totalYieldDay),
                    round(totalYieldTotal),
                    nrprod,
                    this->app->getIp(),
                    this->app->isNetworkConnected([](String ip) {}),
                    this->app->getDeviceName(),
                    smoothedWifiRssi,
                    smoothedRadioRSSI
                );

                // Process the update (non-blocking)
                #if defined(ENABLE_UTIL_I2C)
                    if (I2C::instance().lock(pdMS_TO_TICKS(100))) {
                #endif /*ENABLE_UTIL_I2C*/
                        this->ssd1309.processAsyncUpdate();
                #if defined(ENABLE_UTIL_I2C)
                        I2C::instance().unlock();
                    }
                #endif /*ENABLE_UTIL_I2C*/
                break;
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1309_128X64 || ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SSD1309_128X64*/

        #if defined(ESP32)
            #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154)
                case DISP_TYPE_T10_EPAPER:
                    this->epaper154.requestAsyncUpdate(
                        round(totalPower),
                        round(totalYieldDay),
                        round(totalYieldTotal),
                        nrprod,
                        this->app->getIp(),
                        this->app->isNetworkConnected([](String ip) {}),
                        this->app->getDeviceName()
                    );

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
                    this->epaper370.requestAsyncUpdate(
                        round(totalPower),
                        round(totalYieldDay),
                        round(totalYieldTotal),
                        nrprod,
                        this->app->getIp(),
                        this->app->isNetworkConnected([](String ip) {}),
                        this->app->getDeviceName(),
                        smoothedWifiRssi,
                        smoothedRadioRSSI
                    );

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
                    this->epaper579.requestAsyncUpdate(
                        round(totalPower),
                        round(totalYieldDay),
                        round(totalYieldTotal),
                        nrprod,
                        this->app->getIp(),
                        this->app->isNetworkConnected([](String ip) {}),
                        this->app->getDeviceName(),
                        smoothedWifiRssi,
                        smoothedRadioRSSI
                    );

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
                    this->sharp.requestAsyncUpdate(
                        round(totalPower),
                        round(totalYieldDay),
                        round(totalYieldTotal),
                        nrprod,
                        this->app->getIp(),
                        this->app->isNetworkConnected([](String ip) {}),
                        this->app->getDeviceName(),
                        smoothedWifiRssi
                    );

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

// approximate RSSI in dB by invQuality levels from heuristic function (very unscientific but better than nothing :-) )
int8_t Display::ivQuality2RadioRSSI(int8_t invQuality) {
    int8_t pseudoRSSIdB;
    switch(invQuality) {
        case  4: pseudoRSSIdB = -40; break;
        case  3: pseudoRSSIdB = -45; break;
        case  2: pseudoRSSIdB = -50; break;
        case  1: pseudoRSSIdB = -55; break;
        case  0: pseudoRSSIdB = -60; break;
        case -1: pseudoRSSIdB = -65; break;
        case -2: pseudoRSSIdB = -70; break;
        case -3: pseudoRSSIdB = -75; break;
        case -4: pseudoRSSIdB = -80; break;
        case -5: pseudoRSSIdB = -85; break;
        case -6: pseudoRSSIdB = -90; break;
        default: pseudoRSSIdB = -95; break;
    }
    return (pseudoRSSIdB);
}

int8_t Display::updateWifiRssi(int8_t newRssi) {
    // Ungültige Werte SOFORT abweisen
    if (newRssi > 0 || newRssi < -100) {
        #if DISPLAY_WIFI_RSSI
        Log.info("Display: Invalid WiFi RSSI %d - ignoring", newRssi);
        #endif
        return wifiRssiLastSent;
    }

    // Beim ersten Aufruf: Array mit aktuellem Wert füllen
    if (!wifiRssiInitialized) {
        for (uint8_t i = 0; i < WIFI_RSSI_SAMPLES; i++) {
            wifiRssiSamples[i] = newRssi;
        }
        wifiRssiAverage = newRssi;
        wifiRssiLastSent = newRssi;
        wifiRssiInitialized = true;
        return newRssi;
    }

    // Neuen Wert in Ring-Buffer speichern
    wifiRssiSamples[wifiRssiIndex] = newRssi;
    wifiRssiIndex = (wifiRssiIndex + 1) % WIFI_RSSI_SAMPLES;

    // Mittelwert berechnen
    int32_t sum = 0;
    for (uint8_t i = 0; i < WIFI_RSSI_SAMPLES; i++) {
        sum += static_cast<int32_t>(wifiRssiSamples[i]);
    }
    wifiRssiAverage = static_cast<int8_t>(sum / WIFI_RSSI_SAMPLES);

    #if DISPLAY_WIFI_RSSI
    Log.info("Display: WiFi RSSI samples: %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, avg: %d\n",
             wifiRssiSamples[0], wifiRssiSamples[1], wifiRssiSamples[1], wifiRssiSamples[3], wifiRssiSamples[4],
             wifiRssiSamples[5], wifiRssiSamples[6], wifiRssiSamples[7], wifiRssiSamples[8], wifiRssiSamples[9], wifiRssiAverage);
    #endif

    // Nur bei signifikanter Änderung neuen Wert zurückgeben
    if (!wifiRssiInitialized) {
        wifiRssiLastSent = wifiRssiAverage;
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
        Log.info("Display: Invalid Radio RSSI %d - ignoring", newRssi);
        #endif
        return radioRssiLastSent;  // Letzten gültigen Wert zurückgeben
    }

    // Beim ersten Aufruf: Array mit echtem Radio-Wert füllen
    if (!radioRssiInitialized) {
        for (uint8_t i = 0; i < RADIO_RSSI_SAMPLES; i++) {
            radioRssiSamples[i] = newRssi;
        }
        radioRssiAverage = newRssi;
        radioRssiLastSent = newRssi;
        radioRssiInitialized = true;
        return newRssi;
    }

    // Neuen Wert in Ring-Buffer speichern
    radioRssiSamples[radioRssiIndex] = newRssi;
    radioRssiIndex = (radioRssiIndex + 1) % RADIO_RSSI_SAMPLES;

    // Mittelwert berechnen
    int32_t sum = 0;
    for (uint8_t i = 0; i < RADIO_RSSI_SAMPLES; i++) {
        sum += static_cast<int32_t>(radioRssiSamples[i]);
    }
    radioRssiAverage = static_cast<int8_t>(sum / RADIO_RSSI_SAMPLES);

    #if DISPLAY_RADIO_RSSI
    Log.info("Display: Radio RSSI samples: %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, avg: %d\n",
             radioRssiSamples[0], radioRssiSamples[1], radioRssiSamples[2], radioRssiSamples[3], radioRssiSamples[4],
             radioRssiSamples[5], radioRssiSamples[6], radioRssiSamples[7], radioRssiSamples[8], radioRssiSamples[9],
             radioRssiAverage);
    #endif

    // Nur bei signifikanter Änderung neuen Wert zurückgeben
    if (!radioRssiInitialized) {
        radioRssiLastSent = wifiRssiAverage;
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