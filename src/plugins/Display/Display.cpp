//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_DISPLAY)

#include "Display.hpp"
#include "../../hm/HeuristicInverter.hpp"
#include "../../utils/Scheduler.hpp"

Display::Display(IApp *app, HmSystem *sys)
    : Component(Type::Display)
    , app {app}
    , sys {sys}

    , taskHandle {nullptr}
    , tickSec {false}
    , displayData {}
    , newPayload {false}
    , loopCnt {0}
    , cfg {nullptr}
    , refreshCycle {0}

    , mono {nullptr}
    , ssd1309 {}

    #if defined(ESP32)
    , epaper {}
    , sharp {}
    #endif
{
    this->preventLoopCall = true; // prevent loop call from component control
}

void Display::setup(SettingDisplay *cfg) {
    this->cfg = cfg;
    this->newPayload = false;
    this->loopCnt = 0;

    // screenSaver interpretieren: 0=off, 1=pixelShift, 2=motionSensor
    bool enablePixelShift = (this->cfg->screenSaver == 1);
    bool enableMotionSensor = (this->cfg->screenSaver == 2);

    switch (this->cfg->type) {
        case DISP_TYPE_T0_NONE:             this->mono = nullptr; break;                    // None
        case DISP_TYPE_T1_SSD1306_128X64:   this->mono = new DisplayMono128X64(); break; // SSD1306_128X64 (0.96", 1.54")
        case DISP_TYPE_T2_SH1106_128X64:    this->mono = new DisplayMono128X64(); break; // SH1106_128X64 (1.3")
        case DISP_TYPE_T3_PCD8544_84X48:    this->mono = new DisplayMono84X48();  break; // PCD8544_84X48 (1.6" - Nokia 5110)
        case DISP_TYPE_T4_SSD1306_128X32:   this->mono = new DisplayMono128X32(); break; // SSD1306_128X32 (0.91")
        case DISP_TYPE_T5_SSD1306_64X48:    this->mono = new DisplayMono64X48();  break; // SSD1306_64X48 (0.66" - Wemos OLED Shield)
        case DISP_TYPE_T6_SSD1309_128X64:   this->mono = new DisplayMono128X64(); break; // SSD1309_128X64 (2.42")

        // New SSD1309 displays using different library
        case DISP_TYPE_T7_SSD1309_128X64:   // SSD1309 I2C (ESP8266 + ESP32)
            this->mono = nullptr;  // SSD1309 does not use mono interface
            this->refreshCycle = 0;
            this->ssd1309.config(this->cfg->rot, this->cfg->pwrSaveAtIvOffline,
                                enablePixelShift, this->cfg->contrast);
            this->ssd1309.init(this->cfg->type, this->cfg->disp_data, this->cfg->disp_clk, 0x3C);  // I2C: data=SDA, clk=SCL

            // Motion Sensor nur wenn screenSaver == 2
            if (enableMotionSensor) {
                this->ssd1309.setMotionSensor(this->cfg->pirPin);
            } else {
                this->ssd1309.setMotionSensor(-1);  // Deaktivieren
            }

            this->ssd1309.setApp(this->app);
            break;

        #if defined(ESP32)
        case DISP_TYPE_T8_SSD1309_128X64:   // SSD1309 SPI (ESP32 only)
            this->mono = nullptr;  // SSD1309 does not use mono interface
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

        case DISP_TYPE_T10_EPAPER:
            this->mono = NULL;   // ePaper does not use this
            this->refreshCycle = 0;
            this->epaper.config(this->cfg->rot, this->cfg->pwrSaveAtIvOffline);
            this->epaper.init(this->cfg->type, this->cfg->disp_cs, this->cfg->disp_dc, this->cfg->disp_reset, this->cfg->disp_busy, this->cfg->disp_clk, this->cfg->disp_data);
            break;
        case DISP_TYPE_T11_SHARP:
            this->mono = NULL;   // SHARP does not use this
            this->refreshCycle = 0;
            this->sharp.config(this->cfg->rot, this->cfg->pwrSaveAtIvOffline);
            this->sharp.init(this->cfg->disp_clk, this->cfg->disp_data, this->cfg->disp_cs);
            // NEU: App-Referenz über IApp Interface setzen
            this->sharp.setApp(this->app);
            break;
        #endif
        default: this->mono = NULL; break;
    }

    if(this->mono) {
        #if defined(UTIL_I2C)
            if (I2C::instance().lock(portMAX_DELAY)) {
        #endif /*UTIL_I2C*/
                this->mono->config(this->cfg);
                this->mono->init(&this->displayData);
        #if defined(UTIL_I2C)
                I2C::instance().unlock();
            }
        #endif /*UTIL_I2C*/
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
    if ((nullptr != this->cfg) && (DISP_TYPE_T10_EPAPER == this->cfg->type)) {
        this->epaper.refreshLoop();
    }
    #endif

    bool wasActive = false;
    uint32_t loopStartTime = millis();

    #if PLUGIN_DISPLAY_DEBUG
    static uint32_t debugCounter = 0;
    #endif /*PLUGIN_DISPLAY_DEBUG*/

    static uint32_t totalActiveLoops = 0;

    if(tickSec) {
        wasActive = true;
        totalActiveLoops++;
        tickSec = false;
        uint32_t start = millis();

        bool requestRefresh = false;

        if (this->mono != NULL) {
            requestRefresh = this->mono->loop(motionSensorActive());
            if (this->newPayload || (((++this->loopCnt) % 5) == 0) || requestRefresh) {
                DataScreen();
                this->newPayload = false;
                this->loopCnt = 0;
            }
        }
        // Handle SSD1309 displays (T7 and T8)
        else if ((DISP_TYPE_T7_SSD1309_128X64 == this->cfg->type) ||
                 (DISP_TYPE_T8_SSD1309_128X64 == this->cfg->type)) {
            // SSD1309 has its own motion detection and timing
            this->ssd1309.loop(motionSensorActive());

            if (this->newPayload || (((++this->loopCnt) % 5) == 0)) {
                DataScreen();
                this->newPayload = false;
                this->loopCnt = 0;
            }
        }
        #if defined(ESP32)
        else if ((DISP_TYPE_T10_EPAPER == this->cfg->type) || (DISP_TYPE_T11_SHARP == this->cfg->type)) {
            if (this->newPayload) { // immer aufrufen, ePaper kümmert sich selber um das Timing !
                DataScreen();
                this->newPayload = false;
                this->loopCnt = 0;
            }
            if (DISP_TYPE_T10_EPAPER == this->cfg->type) {
                this->epaper.tickerSecond();
            }
        }
        #endif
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
                case DISP_TYPE_T10_EPAPER:
                    delayTime = 100; // ePaper sehr langsam
                    break;
                case DISP_TYPE_T0_NONE:
                    delayTime = 200; // Kein Display - sehr lange Pausen
                    break;
                case DISP_TYPE_T7_SSD1309_128X64:
                case DISP_TYPE_T8_SSD1309_128X64:
                    delayTime = motionSensorActive() ? 20 : 35; // SSD1309 - optimiert für async updates
                    break;
                default:
                    delayTime = motionSensorActive() ? 25 : 40; // LCD/OLED
                    break;
            }
        } else {
            delayTime = 50; // Fallback
        }
    }

    // Debug-Output alle 30 Sekunden
    #if PLUGIN_DISPLAY_DEBUG
    if (++debugCounter >= (30000 / delayTime)) {
        Log.info("Display Task Stats: %lu active loops, avg delay: %lu ms, processing: %lu ms\n",
                     totalActiveLoops, delayTime, processingTime);
        debugCounter = 0;
        totalActiveLoops = 0;
    }
    #endif /*PLUGIN_DISPLAY_DEBUG*/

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
    int8_t  minQAllInv = 4;

    bool allOff = true;
    this->sys->loopThroughInverters([this, &nrprod, &nrsleep, &totalPower, &totalYieldDay, &totalYieldTotal, &minQAllInv, &allOff](Inverter* iv) {

        if (InverterStatus::PRODUCING == iv->getStatus())  // also updates inverter state engine
            nrprod++;
        else
            nrsleep++;

        record_t* rec = iv->getRecordStruct(RealTimeRunData_Debug);

        if ((iv->getStatus() != InverterStatus::OFF) && (iv->getStatus() != InverterStatus::WAS_PRODUCING)) {  // consider only radio quality of inverters still communicating
            int8_t maxQInv = iv->heuristics.getMaxRfQuality();
            if (maxQInv < minQAllInv)
                minQAllInv = maxQInv;

            totalPower += iv->getChannelFieldValue(CH0, FLD_PAC, rec); // add only FLD_PAC from inverters still communicating
            allOff = false;
        }

        totalYieldDay += iv->getChannelFieldValue(CH0, FLD_YD, rec);
        totalYieldTotal += iv->getChannelFieldValue(CH0, FLD_YT, rec);
    });

    if (allOff)
            minQAllInv = -6;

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
    this->app->getMqttInfos([this](bool connected, uint8_t reason, uint32_t rx, uint32_t tx, uint32_t notConnected, uint32_t outdated) {
        this->displayData.MQTTSymbol = connected;
    });
    #endif
    this->displayData.RadioRSSI = ivQuality2RadioRSSI(minQAllInv); // Workaround as NRF24 has no RSSI. Approximation by quality levels from heuristic function
    this->displayData.WifiRSSI = (WiFi.status() == WL_CONNECTED) ? WiFi.RSSI() : SCHAR_MIN;
    this->displayData.ipAddress = WiFi.localIP();

    // provide localized times to display classes
    uint32_t utc = Timer.getTimestamp();
    if (year(utc) > 2020)
        this->displayData.utcTs = gTimezone.toLocal(utc);
    else
        this->displayData.utcTs = 0;
    this->displayData.pGraphStartTime = gTimezone.toLocal(this->app->getSunrise());
    this->displayData.pGraphEndTime = gTimezone.toLocal(this->app->getSunset());

    if (this->mono ) {
        #if defined(UTIL_I2C)
            if (I2C::instance().lock(pdMS_TO_TICKS(100))) {
        #endif /*UTIL_I2C*/
                this->mono->disp();
        #if defined(UTIL_I2C)
                I2C::instance().unlock();
            }
        #endif /*UTIL_I2C*/
    }
    // Handle SSD1309 displays (T7 and T8)
    else if ((DISP_TYPE_T7_SSD1309_128X64 == this->cfg->type) ||
             (DISP_TYPE_T8_SSD1309_128X64 == this->cfg->type)) {

        String devName = this->app->getDeviceName();

        // SSD1309 async update with all necessary parameters
        this->ssd1309.requestAsyncUpdate(
            round(totalPower),
            round(totalYieldDay),
            round(totalYieldTotal),
            nrprod,
            this->app->getIp(),
            this->app->isNetworkConnected([](String ip) {}),
            devName,
            this->displayData.WifiRSSI,
            minQAllInv
        );

        // Process the update (non-blocking)
        this->ssd1309.processAsyncUpdate();
    }

#if defined(ESP32)
    else if (DISP_TYPE_T10_EPAPER == this->cfg->type) {

        String devName = this->app->getDeviceName();

        // Waveshare 1.54" ePaper
        this->epaper.requestAsyncUpdate(round(totalPower), round(totalYieldDay), round(totalYieldTotal), nrprod, this->app->getIp(), this->app->isNetworkConnected([](String ip) {}), devName);
        this->epaper.processAsyncUpdate(); // Jeden Loop-Zyklus aufrufen

        this->refreshCycle++;

        if (this->refreshCycle > 500) { // alle 500 Aufrufe
            this->epaper.fullRefresh();
            this->refreshCycle = 0;
        }
    }
    else if (DISP_TYPE_T11_SHARP == this->cfg->type) {

        String devName = this->app->getDeviceName();

        // neues Adafruit SHARP Memory 2.7"-Display
        this->sharp.requestAsyncUpdate(round(totalPower), round(totalYieldDay), round(totalYieldTotal), nrprod, this->app->getIp(), this->app->isNetworkConnected([](String ip) {}), devName);
        this->sharp.processAsyncUpdate(); // Jeden Loop-Zyklus aufrufen
    }

#endif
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
        case  4: pseudoRSSIdB = -55; break;
        case  3:
        case  2:
        case  1: pseudoRSSIdB = -65; break;
        case  0:
        case -1:
        case -2: pseudoRSSIdB = -75; break;
        case -3:
        case -4:
        case -5: pseudoRSSIdB = -85; break;
        case -6:
        default:  pseudoRSSIdB = -95; break;
    }
    return (pseudoRSSIdB);
}

#endif /*PLUGIN_DISPLAY*/
