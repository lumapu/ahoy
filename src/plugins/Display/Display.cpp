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

    , displayHandler {nullptr}
    , displayLooper {nullptr}
{
    this->preventLoopCall = true; // prevent loop call from component control
}

Display::~Display() {
    // Stack objects are automatically destroyed
}

void Display::setup(SettingDisplay *cfg) {
    this->cfg = cfg;
    this->newPayload = false;
    this->loopCnt = 0;
    this->displayHandler = nullptr;
    this->displayLooper = nullptr;

    switch (this->cfg->type) {
        case DISP_TYPE_T0_NONE:
            // No display
            break;

        case DISP_TYPE_T1_SSD1306_128X64:
        case DISP_TYPE_T2_SH1106_128X64:
        case DISP_TYPE_T3_PCD8544_84X48:
        case DISP_TYPE_T4_SSD1306_128X32:
        case DISP_TYPE_T5_SSD1306_64X48:
        case DISP_TYPE_T6_SSD1309_128X64:
            setupMonoDisplay();
            displayHandler = &Display::handleMonoDisplay;
            displayLooper = &Display::loopMonoDisplay;
            break;

        case DISP_TYPE_T7_SSD1309_128X64:   // I2C - beide Plattformen
            setupSSD1309Display();
            displayHandler = &Display::handleSSD1309Display;
            displayLooper = &Display::loopSSD1309Display;
            break;

        #if defined(ESP32)
        case DISP_TYPE_T8_SSD1309_128X64:   // SPI - nur ESP32
            setupSSD1309Display();
            displayHandler = &Display::handleSSD1309Display;
            displayLooper = &Display::loopSSD1309Display;
            break;

        case DISP_TYPE_T10_EPAPER:
            setupEPaperDisplay();
            displayHandler = &Display::handleEPaperDisplay;
            displayLooper = &Display::loopEPaperDisplay;
            break;

        case DISP_TYPE_T11_SHARP:
            setupSharpDisplay();
            displayHandler = &Display::handleSharpDisplay;
            displayLooper = &Display::loopSharpDisplay;
            break;
        #endif

        default:
            // Unknown display type
            break;
    }

    // Setup PIR pin for motion sensor
    #ifdef ESP32
    if ((this->cfg->screenSaver == 2) && (this->cfg->pirPin != DEF_PIN_OFF))
        pinMode(this->cfg->pirPin, INPUT);
    #else
    if ((this->cfg->screenSaver == 2) && (this->cfg->pirPin != DEF_PIN_OFF) && (this->cfg->pirPin != A0))
        pinMode(this->cfg->pirPin, INPUT);
    #endif

    // Create display task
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

//-----------------------------------------------------------------------------
// Setup Functions for each Display Type
//-----------------------------------------------------------------------------
void Display::setupMonoDisplay() {
    switch (this->cfg->type) {
        case DISP_TYPE_T1_SSD1306_128X64:   this->mono = new DisplayMono128X64(); break;
        case DISP_TYPE_T2_SH1106_128X64:    this->mono = new DisplayMono128X64(); break;
        case DISP_TYPE_T3_PCD8544_84X48:    this->mono = new DisplayMono84X48();  break;
        case DISP_TYPE_T4_SSD1306_128X32:   this->mono = new DisplayMono128X32(); break;
        case DISP_TYPE_T5_SSD1306_64X48:    this->mono = new DisplayMono64X48();  break;
        case DISP_TYPE_T6_SSD1309_128X64:   this->mono = new DisplayMono128X64(); break;
        default: this->mono = nullptr; break;
    }

    if (this->mono) {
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
}

void Display::setupSSD1309Display() {
    this->mono = nullptr;
    
    // screenSaver interpretieren: 0=off, 1=pixelShift, 2=motionSensor
    bool enablePixelShift = (this->cfg->screenSaver == 1);
    bool enableMotionSensor = (this->cfg->screenSaver == 2);
    
    this->ssd1309.config(this->cfg->rot, this->cfg->pwrSaveAtIvOffline, enablePixelShift, this->cfg->contrast);
    
    if (DISP_TYPE_T7_SSD1309_128X64 == this->cfg->type) {
        this->ssd1309.init(this->cfg->type, this->cfg->disp_data, this->cfg->disp_clk, 0x3C);
    }
    #if defined(ESP32)
    else if (DISP_TYPE_T8_SSD1309_128X64 == this->cfg->type) {
        this->ssd1309.init(this->cfg->type, this->cfg->disp_cs, this->cfg->disp_dc, 
                          this->cfg->disp_reset, this->cfg->disp_clk, this->cfg->disp_data);
    }
    #endif
    
    // Motion Sensor nur wenn screenSaver == 2
    if (enableMotionSensor) {
        this->ssd1309.setMotionSensor(this->cfg->pirPin);
    } else {
        this->ssd1309.setMotionSensor(-1);  // Deaktivieren
    }
    
    this->ssd1309.setApp(this->app);
}
/*
void Display::setupSSD1309Display() {
    this->mono = nullptr; // Disable old mono system
    
    // Configure SSD1309
    this->ssd1309.config(this->cfg->rot, this->cfg->pwrSaveAtIvOffline, true, this->cfg->contrast);
    
    // Initialize based on display type
    if (DISP_TYPE_T7_SSD1309_128X64 == this->cfg->type) {
        // I2C Mode - use standard I2C address 0x3C
        this->ssd1309.init(this->cfg->type, this->cfg->disp_data, this->cfg->disp_clk, 0x3C);
    }
    #if defined(ESP32)
    else if (DISP_TYPE_T8_SSD1309_128X64 == this->cfg->type) {
        // SPI Mode
        this->ssd1309.init(this->cfg->type, this->cfg->disp_cs, this->cfg->disp_dc, 
                          this->cfg->disp_reset, this->cfg->disp_clk, this->cfg->disp_data);
    }
    #endif
    
    this->ssd1309.setMotionSensor(this->cfg->pirPin);
    this->ssd1309.setApp(this->app);
}
*/
#if defined(ESP32)
void Display::setupEPaperDisplay() {
    this->mono = nullptr;
    this->refreshCycle = 0;
    this->epaper.config(this->cfg->rot, this->cfg->pwrSaveAtIvOffline);
    this->epaper.init(this->cfg->type, this->cfg->disp_cs, this->cfg->disp_dc, 
                     this->cfg->disp_reset, this->cfg->disp_busy, this->cfg->disp_clk, this->cfg->disp_data);
}

void Display::setupSharpDisplay() {
    this->mono = nullptr;
    this->refreshCycle = 0;
    this->sharp.config(this->cfg->rot, this->cfg->pwrSaveAtIvOffline);
    this->sharp.init(this->cfg->disp_clk, this->cfg->disp_data, this->cfg->disp_cs);
    this->sharp.setApp(this->app);
}
#endif

//-----------------------------------------------------------------------------
// Display Handler Functions (called from DataScreen)
//-----------------------------------------------------------------------------
void Display::handleMonoDisplay() {
    if (this->mono) {
        #if defined(UTIL_I2C)
            if (I2C::instance().lock(pdMS_TO_TICKS(100))) {
        #endif /*UTIL_I2C*/
                this->mono->disp();
        #if defined(UTIL_I2C)
                I2C::instance().unlock();
            }
        #endif /*UTIL_I2C*/
    }
}

void Display::handleSSD1309Display() {
    if (this->newPayload) {
        String devName = this->app->getDeviceName();
        
        // Radio Quality ermitteln (wie bei Sharp Display)
        int8_t minQAllInv = 4;
        bool allOff = true;
        
        this->sys->loopThroughInverters([&minQAllInv, &allOff](Inverter* iv) {
            if ((iv->getStatus() != InverterStatus::OFF) && 
                (iv->getStatus() != InverterStatus::WAS_PRODUCING)) {
                int8_t maxQInv = iv->heuristics.getMaxRfQuality();
                if (maxQInv < minQAllInv)
                    minQAllInv = maxQInv;
                allOff = false;
            }
        });
        
        if (allOff) minQAllInv = -6;

        int16_t wifiRSSI = (WiFi.status() == WL_CONNECTED) ? WiFi.RSSI() : -999;
        
        this->ssd1309.requestAsyncUpdate(
            this->displayData.totalPower,
            this->displayData.totalYieldDay,
            this->displayData.totalYieldTotal,
            this->displayData.nrProducing,
            this->displayData.ipAddress.toString(),
            this->displayData.WifiSymbol,
            devName,
            WiFi.RSSI(),      // WiFi RSSI hinzufügen
            minQAllInv        // Radio Quality hinzufügen
        );
    }
}
/*
void Display::handleSSD1309Display() {
    if (this->newPayload) {
        String devName = this->app->getDeviceName();
        this->ssd1309.requestAsyncUpdate(
            this->displayData.totalPower,
            this->displayData.totalYieldDay,
            this->displayData.totalYieldTotal,
            this->displayData.nrProducing,
            this->displayData.ipAddress.toString(),
            this->displayData.WifiSymbol,
            devName
        );
    }
}
*/
#if defined(ESP32)
void Display::handleEPaperDisplay() {
    String devName = this->app->getDeviceName();
    
    this->epaper.requestAsyncUpdate(
        round(this->displayData.totalPower), 
        round(this->displayData.totalYieldDay), 
        round(this->displayData.totalYieldTotal), 
        this->displayData.nrProducing, 
        this->app->getIp(), 
        this->app->isNetworkConnected([](String ip) {}), 
        devName
    );
    this->epaper.processAsyncUpdate();

    this->refreshCycle++;
    if (this->refreshCycle > 1000) {
        this->epaper.fullRefresh();
        this->refreshCycle = 0;
    }
}

void Display::handleSharpDisplay() {
    String devName = this->app->getDeviceName();
    
    this->sharp.requestAsyncUpdate(
        round(this->displayData.totalPower), 
        round(this->displayData.totalYieldDay), 
        round(this->displayData.totalYieldTotal), 
        this->displayData.nrProducing, 
        this->app->getIp(), 
        this->app->isNetworkConnected([](String ip) {}), 
        devName
    );
    this->sharp.processAsyncUpdate();
}
#endif

//-----------------------------------------------------------------------------
// Display Loop Functions (called from main loop)
//-----------------------------------------------------------------------------
void Display::loopMonoDisplay() {
    bool requestRefresh = this->mono->loop(motionSensorActive());
    if (this->newPayload || (((++this->loopCnt) % 5) == 0) || requestRefresh) {
        DataScreen();
        this->newPayload = false;
        this->loopCnt = 0;
    }
}

void Display::loopSSD1309Display() {
    // SSD1309 has its own task handling, just trigger DataScreen on new payload
    if (this->newPayload) {
        DataScreen();
        this->newPayload = false;
        this->loopCnt = 0;
    }
}

#if defined(ESP32)
void Display::loopEPaperDisplay() {
    this->epaper.refreshLoop();
    
    if (this->newPayload) {
        DataScreen();
        this->newPayload = false;
        this->loopCnt = 0;
    }
    
    this->epaper.tickerSecond();
}

void Display::loopSharpDisplay() {
    if (this->newPayload) {
        DataScreen();
        this->newPayload = false;
        this->loopCnt = 0;
    }
}
#endif

//-----------------------------------------------------------------------------
// Main Functions
//-----------------------------------------------------------------------------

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
    bool wasActive = false;
    uint32_t loopStartTime = millis();

    #if PLUGIN_DISPLAY_DEBUG
    static uint32_t debugCounter = 0;
    static uint32_t totalActiveLoops = 0;
    #endif

    if (tickSec) {
        wasActive = true;
        #if PLUGIN_DISPLAY_DEBUG
        totalActiveLoops++;
        #endif
        tickSec = false;
        uint32_t start = millis();

        // Call display-specific loop handler
        if (displayLooper) {
            (this->*displayLooper)();
        }

        updateTimeInfo(millis() - start);
    }

    uint32_t processingTime = millis() - loopStartTime;

    // Adaptive delay based on processing time and display type
    uint32_t delayTime;
    if (wasActive) {
        if (processingTime > 50) {
            delayTime = 2;   // Critical processing time
        } else if (processingTime > 20) {
            delayTime = 5;   // Long processing
        } else if (processingTime > 10) {
            delayTime = 8;   // Medium processing
        } else {
            delayTime = 12;  // Fast processing
        }
    } else {
        // Display type specific delays
        if (this->cfg) {
            switch(this->cfg->type) {
                case DISP_TYPE_T10_EPAPER:
                    delayTime = 100; // ePaper very slow
                    break;
                case DISP_TYPE_T0_NONE:
                    delayTime = 200; // No display - long pauses
                    break;
                case DISP_TYPE_T7_SSD1309_128X64:
                case DISP_TYPE_T8_SSD1309_128X64:
                    delayTime = 50; // SSD1309 has own task
                    break;
                default:
                    delayTime = motionSensorActive() ? 25 : 40; // OLED
                    break;
            }
        } else {
            delayTime = 50; // Fallback
        }
    }

    #if PLUGIN_DISPLAY_DEBUG
    // Debug output every 30 seconds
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
    if (DISP_TYPE_T0_NONE == this->cfg->type || !displayHandler)
        return;

    // Collect inverter data
    float totalPower = 0.0;
    float totalYieldDay = 0.0;
    float totalYieldTotal = 0.0;
    uint8_t nrprod = 0;
    uint8_t nrsleep = 0;
    int8_t minQAllInv = 4;
    bool allOff = true;

    this->sys->loopThroughInverters([this, &nrprod, &nrsleep, &totalPower, &totalYieldDay, &totalYieldTotal, &minQAllInv, &allOff](Inverter* iv) {
        if (InverterStatus::PRODUCING == iv->getStatus())
            nrprod++;
        else
            nrsleep++;

        record_t* rec = iv->getRecordStruct(RealTimeRunData_Debug);

        if ((iv->getStatus() != InverterStatus::OFF) && (iv->getStatus() != InverterStatus::WAS_PRODUCING)) {
            int8_t maxQInv = iv->heuristics.getMaxRfQuality();
            if (maxQInv < minQAllInv)
                minQAllInv = maxQInv;

            totalPower += iv->getChannelFieldValue(CH0, FLD_PAC, rec);
            allOff = false;
        }

        totalYieldDay += iv->getChannelFieldValue(CH0, FLD_YD, rec);
        totalYieldTotal += iv->getChannelFieldValue(CH0, FLD_YT, rec);
    });

    if (allOff)
        minQAllInv = -6;

    // Prepare display data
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

    // Call display-specific handler
    (this->*displayHandler)();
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
    return pseudoRSSIdB;
}

#endif /*PLUGIN_DISPLAY*/
