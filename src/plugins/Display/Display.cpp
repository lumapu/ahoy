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
    #if defined(ESP32)
    , epaper {}
    #endif
{
    this->preventLoopCall = true; // prevent loop call from component control
}

void Display::setup(SettingDisplay *cfg) {
    this->cfg = cfg;
    this->newPayload = false;
    this->loopCnt = 0;

    switch (this->cfg->type) {
        case DISP_TYPE_T0_NONE:             this->mono = nullptr; break;                    // None
        case DISP_TYPE_T1_SSD1306_128X64:   this->mono = new DisplayMono128X64(); break; // SSD1306_128X64 (0.96", 1.54")
        case DISP_TYPE_T2_SH1106_128X64:    this->mono = new DisplayMono128X64(); break; // SH1106_128X64 (1.3")
        case DISP_TYPE_T3_PCD8544_84X48:    this->mono = new DisplayMono84X48();  break; // PCD8544_84X48 (1.6" - Nokia 5110)
        case DISP_TYPE_T4_SSD1306_128X32:   this->mono = new DisplayMono128X32(); break; // SSD1306_128X32 (0.91")
        case DISP_TYPE_T5_SSD1306_64X48:    this->mono = new DisplayMono64X48();  break; // SSD1306_64X48 (0.66" - Wemos OLED Shield)
        case DISP_TYPE_T6_SSD1309_128X64:   this->mono = new DisplayMono128X64(); break; // SSD1309_128X64 (2.42")
        #if defined(ESP32)
        case DISP_TYPE_T10_EPAPER:
            this->mono = NULL;   // ePaper does not use this
            this->refreshCycle = 0;
            this->epaper.config(this->cfg->rot, this->cfg->pwrSaveAtIvOffline);
            this->epaper.init(this->cfg->type, this->cfg->disp_cs, this->cfg->disp_dc, this->cfg->disp_reset, this->cfg->disp_busy, this->cfg->disp_clk, this->cfg->disp_data);
            break;
        #endif
        default: this->mono = NULL; break;
    }

    if(this->mono) {
        #if defined(ENABLE_UTIL_I2C)
            if (I2C::instance().lock(portMAX_DELAY)) {
        #endif /*ENABLE_UTIL_I2C*/
                this->mono->config(this->cfg);
                this->mono->init(&this->displayData);
        #if defined(ENABLE_UTIL_I2C)
                I2C::instance().unlock();
            }
        #endif /*ENABLE_UTIL_I2C*/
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

    if(tickSec) {
        tickSec = false;
        uint32_t start = millis();

        bool requestRefresh = false;

        if (this->mono != NULL) {
            // maintain LCD and OLED displays with pixel shift screensavers, at least every 5 seconds
            requestRefresh = this->mono->loop(motionSensorActive());
            if (this->newPayload || (((++this->loopCnt) % 5) == 0) || requestRefresh) {
                DataScreen();
                this->newPayload = false;
                this->loopCnt = 0;
            }
        }
        #if defined(ESP32)
        else if (DISP_TYPE_T10_EPAPER == this->cfg->type) {
            // maintain ePaper at least every 15 seconds
            if (this->newPayload || (((++this->loopCnt) % 15) == 0)) {
                DataScreen();
                this->newPayload = false;
                this->loopCnt = 0;
            }
            this->epaper.tickerSecond();
        }
        #endif
        updateTimeInfo(millis() - start);
    }

    vTaskDelay(10);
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
        #if defined(ENABLE_UTIL_I2C)
            if (I2C::instance().lock(pdMS_TO_TICKS(100))) {
        #endif /*ENABLE_UTIL_I2C*/
                this->mono->disp();
        #if defined(ENABLE_UTIL_I2C)
                I2C::instance().unlock();
            }
        #endif /*ENABLE_UTIL_I2C*/
    }

#if defined(ESP32)
    else if (DISP_TYPE_T10_EPAPER == this->cfg->type) {
        this->epaper.loop((totalPower), totalYieldDay, totalYieldTotal, nrprod, this->app->getIp(), this->app->isNetworkConnected([](String ip) {}));
        this->refreshCycle++;

        if (this->refreshCycle > 2880) { // 15 * 2280 = 44300s = 12h
            this->epaper.fullRefresh();
            this->refreshCycle = 0;
        }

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
