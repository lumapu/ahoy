//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_579)

#include "Display_ePaper_579.h"

#if defined(ESP32)
#include "../../utils/helper.h"
#include "../../utils/Scheduler.hpp"
#include "imagedata.h"
#include "../../defines.h"
#include "../../version.h"
#include "../plugin_lang.h"
#include "esp_task_wdt.h"
#include "../../appInterface.h"

static const uint32_t spiClk = 4000000;

// ============================================================================
// RTC MEMORY DEFINITIONEN - Gemeinsam für alle Displays
// ============================================================================
RTC_NOINIT_ATTR float rtc_hourlyCurrentValues[24];
RTC_NOINIT_ATTR float rtc_hourlyPreviousValues[24];
RTC_NOINIT_ATTR float rtc_hourlyMaxValue;
RTC_NOINIT_ATTR float rtc_hourlyLastYieldDay;
RTC_NOINIT_ATTR uint8_t rtc_hourlyCurrentHour;
RTC_NOINIT_ATTR bool rtc_hourlyInitialized;

RTC_NOINIT_ATTR float rtc_forecastWattsPerHour[24];
RTC_NOINIT_ATTR float rtc_actualWattsPerHour[24];
RTC_NOINIT_ATTR float rtc_forecastCumulativeWh[24];
RTC_NOINIT_ATTR float rtc_actualCumulativeWh[24];
RTC_NOINIT_ATTR float rtc_forecastMaxWattsPerHour;
RTC_NOINIT_ATTR float rtc_forecastMaxCumulativeWh;
RTC_NOINIT_ATTR uint8_t rtc_forecastCurrentHour;
RTC_NOINIT_ATTR bool rtc_forecastInitialized;
RTC_NOINIT_ATTR uint32_t rtc_forecastLastApiUpdate;

RTC_NOINIT_ATTR uint32_t rtc_chartMagic;
RTC_NOINIT_ATTR bool rtc_dataValid;

#if defined(ESP32) && defined(USE_HSPI_FOR_EPD)
SPIClass hspi(HSPI);
#endif

// LANDSCAPE (792x272)
// Spalte links
const DisplayEPaper579::DisplayRegion DisplayEPaper579::WIFI_REGION_LANDSCAPE   = {0, 0, 50, 31};
const DisplayEPaper579::DisplayRegion DisplayEPaper579::RADIO_REGION_LANDSCAPE  = {52, 0, 50, 31};
const DisplayEPaper579::DisplayRegion DisplayEPaper579::MQTT_REGION_LANDSCAPE   = {104, 0, 50, 31};
// const DisplayEPaper579::DisplayRegion DisplayEPaper579::NRF_REGION_LANDSCAPE   = {156, 0, 50, 47};
// const DisplayEPaper579::DisplayRegion DisplayEPaper579::CMT_REGION_LANDSCAPE   = {208, 0, 50, 47};
const DisplayEPaper579::DisplayRegion DisplayEPaper579::EXTRA_REGION_LANDSCAPE  = {0, 35, 262, 100};
const DisplayEPaper579::DisplayRegion DisplayEPaper579::HOURLY_REGION_LANDSCAPE = {0, 137, 262, 135};
// SPalte mitte
const DisplayEPaper579::DisplayRegion DisplayEPaper579::HEADER_REGION_LANDSCAPE = {265, 0, 262, 30};
const DisplayEPaper579::DisplayRegion DisplayEPaper579::POWER_REGION_LANDSCAPE  = {265, 32, 262, 66};
const DisplayEPaper579::DisplayRegion DisplayEPaper579::DAILY_REGION_LANDSCAPE  = {265, 101, 262, 45};
const DisplayEPaper579::DisplayRegion DisplayEPaper579::TOTAL_REGION_LANDSCAPE  = {265, 148, 262, 45};
const DisplayEPaper579::DisplayRegion DisplayEPaper579::STATUS_REGION_LANDSCAPE = {265, 195, 262, 45};
const DisplayEPaper579::DisplayRegion DisplayEPaper579::FOOTER_REGION_LANDSCAPE = {265, 242, 262, 30};
// SPalte rechts
const DisplayEPaper579::DisplayRegion DisplayEPaper579::FOREC1_REGION_LANDSCAPE = {530, 0, 262, 135};
const DisplayEPaper579::DisplayRegion DisplayEPaper579::FOREC2_REGION_LANDSCAPE = {530, 137, 262, 135};

// PORTRAIT (272x792)
const DisplayEPaper579::DisplayRegion DisplayEPaper579::HEADER_REGION_PORTRAIT  = {0, 0, 272, 30};
const DisplayEPaper579::DisplayRegion DisplayEPaper579::POWER_REGION_PORTRAIT   = {0, 32, 272, 59};
const DisplayEPaper579::DisplayRegion DisplayEPaper579::DAILY_REGION_PORTRAIT   = {0, 93, 272, 45};
const DisplayEPaper579::DisplayRegion DisplayEPaper579::TOTAL_REGION_PORTRAIT   = {0, 140, 272, 45};
const DisplayEPaper579::DisplayRegion DisplayEPaper579::STATUS_REGION_PORTRAIT  = {0, 187, 272, 45};
const DisplayEPaper579::DisplayRegion DisplayEPaper579::HOURLY_REGION_PORTRAIT  = {0, 234, 272, 120};
const DisplayEPaper579::DisplayRegion DisplayEPaper579::FOREC1_REGION_PORTRAIT  = {0, 356, 272, 120};
const DisplayEPaper579::DisplayRegion DisplayEPaper579::FOREC2_REGION_PORTRAIT  = {0, 478, 272, 120};
const DisplayEPaper579::DisplayRegion DisplayEPaper579::EXTRA_REGION_PORTRAIT   = {0, 600, 272, 96};
const DisplayEPaper579::DisplayRegion DisplayEPaper579::WIFI_REGION_PORTRAIT    = {0, 698, 272, 30};
const DisplayEPaper579::DisplayRegion DisplayEPaper579::RADIO_REGION_PORTRAIT   = {0, 730, 272, 30};
const DisplayEPaper579::DisplayRegion DisplayEPaper579::FOOTER_REGION_PORTRAIT  = {0, 762, 272, 30};

const int16_t DisplayEPaper579::SYMBOL_X_LANDSCAPE = 5;
const int16_t DisplayEPaper579::SYMBOL_X_PORTRAIT  = 8;

// BUSYCALLBACK SYSTEM
static volatile bool display_busy_active = false;
static volatile uint32_t busy_start_time = 0;
static volatile uint32_t total_busy_time = 0;
static volatile uint32_t busy_yield_count = 0;

uint32_t DisplayEPaper579::mTotalDisplayUpdates = 0;
uint32_t DisplayEPaper579::mTotalBusyTime = 0;
uint32_t DisplayEPaper579::mMaxBusyTime = 0;
uint32_t DisplayEPaper579::mMinBusyTime = UINT32_MAX;

DisplayEPaper579::DisplayEPaper579()
    : mApp{nullptr}
    , mExtraInfoChanged{false}
    , mSymbolX{SYMBOL_X_LANDSCAPE}
    , mCurrentOrientation{DisplayOrientation::LANDSCAPE}
    , mDisplayRotation{2}
    , _changed{false}
    , _display{nullptr}
    , mEnPowerSave{false}
    , mRefreshState{RefreshStatus::LOGO}
    , mSecondCnt{0}
    , mLogoDisplayed{false}
    , mAsyncStep{AsyncDisplayStep::IDLE}
    , mAsyncStartTime{0}
    , mPendingTotalPower{0}
    , mPendingTotalYieldDay{0}
    , mPendingTotalYieldTotal{0}
    , mPendingIsprod{0}
    , mPendingNetworkConnected{false}
    , mPendingWifiSignal{-99}
    , mPendingRadioSignal{-99}
    , mPendingMqttConnected{false}
    , mAsyncUpdateRequested{false}
    , mCachedNetworkConnected{false}
    , mCachedTotalPower{-1}
    , mCachedTotalYieldDay{-1}
    , mCachedTotalYieldTotal{-1}
    , mCachedIsprod{255}
    , mStaticSymbolsDrawn{false}
    , mCachedHasProduction{false}
    , mFirstDisplayAfterBoot{true}
    , mNeedForec1Update{false}
    , mNeedForec2Update{false}
    , mForecastNextUpdate{0}
    , mForecastRetryMode{false}
{
    memset(_fmtText, 0, EPAPER_MAX_TEXT_LEN);

    mExtraInfo.weeklyYield = 0;
    mExtraInfo.monthlyYield = 0;
    mExtraInfo.yearlyYield = 0;
    mExtraInfo.wifiSignal = -99;
    mExtraInfo.radioSignal = -99;
    mExtraInfo.hasExtraData = false;
    mExtraInfoChanged = false;

    // DEBUG: Boot-Zustand aufzeichnen
    #ifdef PLUGIN_MEMORY_DEBUG
    mBootDebugLog = "=== Constructor RTC Debug ===\n";

    // NEU: RTC Memory Adressen prüfen
    char addrBuf[64];
    snprintf(addrBuf, sizeof(addrBuf), "RTC Addr rtc_chartMagic: %p\n", (void*)&rtc_chartMagic);
    mBootDebugLog += addrBuf;
    snprintf(addrBuf, sizeof(addrBuf), "RTC Addr rtc_hourlyCurrentValues: %p\n", (void*)&rtc_hourlyCurrentValues[0]);
    mBootDebugLog += addrBuf;

    mBootDebugLog += "rtc_chartMagic = 0x" + String(rtc_chartMagic, HEX) + "\n";
    mBootDebugLog += "rtc_dataValid = " + String(rtc_dataValid ? "TRUE" : "FALSE") + "\n";
    mBootDebugLog += "rtc_hourlyInitialized = " + String(rtc_hourlyInitialized ? "TRUE" : "FALSE") + "\n";
    mBootDebugLog += "rtc_hourlyMaxValue = " + String(rtc_hourlyMaxValue, 2) + "\n";
    mBootDebugLog += "rtc_hourlyCurrentValues[17] = " + String(rtc_hourlyCurrentValues[17], 0) + "\n";
    #endif

    // NEU: Daten aus RTC Memory laden oder initialisieren
    if (rtc_chartMagic == 0xC4A27DA7 && rtc_dataValid) {
        mBootDebugLog += "→ Loading from RTC\n";
        loadChartsFromRTC();
    } else {
        mBootDebugLog += "→ Initializing fresh\n";
        initializeHourlyChart();
        initializeForecastChart();
        rtc_chartMagic = 0xC4A27DA7;
        saveChartsToRTC();
    }

    #ifdef PLUGIN_MEMORY_DEBUG
    mBootDebugLog += "AFTER load/init:\n";
    mBootDebugLog += "mHourlyChart.maxValue = " + String(mHourlyChart.maxValue, 2) + "\n";
    mBootDebugLog += "mHourlyChart.currentHourlyValues[17] = " + String(mHourlyChart.currentHourlyValues[16], 0) + "\n";
    #endif
}

void DisplayEPaper579::initializeHourlyChart() {
    for (int i = 0; i < 24; i++) {
        mHourlyChart.currentHourlyValues[i] = 0.0f;
        mHourlyChart.previousHourlyValues[i] = 0.0f;
    }
    mHourlyChart.maxValue = 10.0f;
    mHourlyChart.currentHour = 0;
    mHourlyChart.lastYieldDay = 0.0f;
    mHourlyChart.isInitialized = false;
    mHourlyChart.lastMidnightCheck = 0;
}

void IRAM_ATTR displayBusyCallback579([[maybe_unused]] const void* p) {
    static uint32_t last_yield = 0;
    uint32_t current_time = millis();

    if (!display_busy_active) {
        display_busy_active = true;
        busy_start_time = current_time;
        busy_yield_count = 0;
    }

    if (current_time - last_yield >= 10) {
        taskYIELD();
        esp_task_wdt_reset();
        last_yield = current_time;
        busy_yield_count++;
    }

    delayMicroseconds(100);
}

void resetBusyStats579() {
    if (display_busy_active) {
        total_busy_time = millis() - busy_start_time;
        display_busy_active = false;

        DisplayEPaper579::mTotalDisplayUpdates++;
        DisplayEPaper579::mTotalBusyTime += total_busy_time;
        if (total_busy_time > DisplayEPaper579::mMaxBusyTime) {
            DisplayEPaper579::mMaxBusyTime = total_busy_time;
        }
        if (total_busy_time < DisplayEPaper579::mMinBusyTime) {
            DisplayEPaper579::mMinBusyTime = total_busy_time;
        }

        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        // Detaillierte Blocking/Non-Blocking Analyse
        float msPerYield = (busy_yield_count > 0) ?
            static_cast<float>(total_busy_time) / static_cast<float>(busy_yield_count) : 0.0f;

        uint32_t expectedYields = total_busy_time / 10;  // Alle 10ms sollte ein Yield stattfinden
        float yieldEfficiency = (expectedYields > 0) ?
            static_cast<float>(busy_yield_count) / static_cast<float>(expectedYields) * 100.0f : 0.0f;

        uint32_t nonBlockingTime = busy_yield_count * 10;  // Zeit wo CPU für andere Tasks frei war
        float nonBlockingPercent = (total_busy_time > 0) ?
            static_cast<float>(nonBlockingTime) / static_cast<float>(total_busy_time) * 100.0f : 0.0f;

        Log.info(DebugPrint::Function::Display, "ePaper: Duration: %lums | Yields: %lu | Per Yield: %.1fms",
                  total_busy_time, busy_yield_count, msPerYield);
        Log.info(DebugPrint::Function::Display, "ePaper: Non-blocking: %lums (%.1f%%) | Yield efficiency: %.1f%%",
                  nonBlockingTime, nonBlockingPercent, yieldEfficiency);
        Log.info(DebugPrint::Function::Display, "ePaper: CPU freed for other tasks: %lu times × 10ms = %lums",
                  busy_yield_count, nonBlockingTime);
        #endif
    }
}

void DisplayEPaper579::init(uint8_t type, uint8_t _CS, uint8_t _DC, uint8_t _RST, uint8_t _BUSY, uint8_t _SCK, uint8_t _MOSI) {
    mRefreshState = RefreshStatus::LOGO;
    mSecondCnt = 0;
    mLogoDisplayed = false;
    vTaskPrioritySet(NULL, 1);

    if (DISP_TYPE_T12_EPAPER == type) {
        #if defined(SPI_HAL)
            hal.init(_MOSI, _DC, _SCK, _CS, _RST, _BUSY);
            _display = new GxEPD2_BW<GxEPD2_579_GDEY0579T93, GxEPD2_579_GDEY0579T93::HEIGHT>(GxEPD2_579_GDEY0579T93(&hal));
        #else
            _display = new GxEPD2_BW<GxEPD2_579_GDEY0579T93, GxEPD2_579_GDEY0579T93::HEIGHT>(GxEPD2_579_GDEY0579T93(_CS, _DC, _RST, _BUSY));
            #if defined(USE_HSPI_FOR_EPD)
            hspi.begin(_SCK, _BUSY, _MOSI, _CS);
            _display->epd2.selectSPI(hspi, SPISettings(spiClk, MSBFIRST, SPI_MODE0));
            #elif defined(ENABLE_PLUGIN_DISPLAY)
            _display->epd2.init(_SCK, _MOSI, 115200, true, 20, false);
            #endif
        #endif

        _display->epd2.setBusyCallback(displayBusyCallback579);
        _display->init(0, true, 20, false);
    }
}

void DisplayEPaper579::config(uint8_t rotation, bool enPowerSave) {
    mDisplayRotation = rotation;
    mEnPowerSave = enPowerSave;
    detectOrientation();
    updateLayoutRegions();
}

void DisplayEPaper579::detectOrientation() {
    DisplayOrientation oldOrientation = mCurrentOrientation;

    if (mDisplayRotation == 1 || mDisplayRotation == 3) {
        mCurrentOrientation = DisplayOrientation::PORTRAIT;
    } else {
        mCurrentOrientation = DisplayOrientation::LANDSCAPE;
    }

    if (oldOrientation != mCurrentOrientation) {
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: Orientation changed to: %s",
                  (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? "PORTRAIT" : "LANDSCAPE");
        #endif
        mFirstDisplayAfterBoot = true;
    }
}

void DisplayEPaper579::updateLayoutRegions() {
    if (mCurrentOrientation == DisplayOrientation::PORTRAIT) {
        mHeaderRegion = HEADER_REGION_PORTRAIT;
        mPowerRegion  = POWER_REGION_PORTRAIT;
        mDailyRegion  = DAILY_REGION_PORTRAIT;
        mTotalRegion  = TOTAL_REGION_PORTRAIT;
        mStatusRegion = STATUS_REGION_PORTRAIT;
        mForec1Region = FOREC1_REGION_PORTRAIT;
        mForec2Region = FOREC2_REGION_PORTRAIT;
        mHourlyRegion = HOURLY_REGION_PORTRAIT;
        mExtraRegion  = EXTRA_REGION_PORTRAIT;
        mWifiRegion   = WIFI_REGION_PORTRAIT;
        mRadioRegion  = RADIO_REGION_PORTRAIT;
        mFooterRegion = FOOTER_REGION_PORTRAIT;
        mMqttRegion   = {0, 0, 0, 0};
        mSymbolX      = SYMBOL_X_PORTRAIT;
    } else {
        mHourlyRegion = HOURLY_REGION_LANDSCAPE;
        mExtraRegion  = EXTRA_REGION_LANDSCAPE;
        mWifiRegion   = WIFI_REGION_LANDSCAPE;
        mHeaderRegion = HEADER_REGION_LANDSCAPE;
        mPowerRegion  = POWER_REGION_LANDSCAPE;
        mDailyRegion  = DAILY_REGION_LANDSCAPE;
        mTotalRegion  = TOTAL_REGION_LANDSCAPE;
        mStatusRegion = STATUS_REGION_LANDSCAPE;
        mFooterRegion = FOOTER_REGION_LANDSCAPE;
        mForec1Region = FOREC1_REGION_LANDSCAPE;
        mForec2Region = FOREC2_REGION_LANDSCAPE;
        mRadioRegion  = RADIO_REGION_LANDSCAPE;
        mMqttRegion   = MQTT_REGION_LANDSCAPE;
        mSymbolX      = SYMBOL_X_LANDSCAPE;
    }

    mStaticSymbolsDrawn = false;
}

const GFXfont* DisplayEPaper579::getPowerFont() { return &FreeSansBold24pt7b; }
const GFXfont* DisplayEPaper579::getEnergyFont() { return &FreeSans18pt7b; }
const GFXfont* DisplayEPaper579::getHeaderFont() { return (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? &FreeSansBold9pt7b : &FreeSans9pt7b; }
const GFXfont* DisplayEPaper579::getStatusFont() { return &FreeSans12pt7b; }
const GFXfont* DisplayEPaper579::getFooterFont() { return (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? &FreeSansBold9pt7b : &FreeSans9pt7b; }
const GFXfont* DisplayEPaper579::getExtraFont() { return &FreeSans12pt7b; }
const GFXfont* DisplayEPaper579::getExtraUnitFont() { return &FreeSans9pt7b; }

void DisplayEPaper579::fullRefresh() {
    if(RefreshStatus::DONE != mRefreshState) return;
    if(mLogoDisplayed) return;

    if (_display) {
        _display->powerOff();
        vTaskDelay(pdMS_TO_TICKS(100));
    }

    if (_display) {
        _display->init(0, true, 20, false);
        _display->epd2.setBusyCallback(displayBusyCallback579);
    }

    mRefreshState = RefreshStatus::BLACK;

    mCachedIP = "";
    mCachedNetworkConnected = false;
    mCachedTotalPower = -1;
    mCachedTotalYieldDay = -1;
    mCachedTotalYieldTotal = -1;
    mCachedIsprod = 255;
    mStaticSymbolsDrawn = false;
    mCachedDailyUnit = "";
    mCachedTotalUnit = "";
    mCachedHasProduction = false;
    mFirstDisplayAfterBoot = true;

    if (mAsyncStep != AsyncDisplayStep::IDLE) {
        resetAsyncState();
    }
}

void DisplayEPaper579::refreshLoop() {
    switch(mRefreshState) {
        case RefreshStatus::LOGO:
            _display->setFullWindow();
            _display->setRotation(mDisplayRotation);
            _display->firstPage();
            renderBootLogo();
            if(_display->nextPage()) { resetBusyStats579(); return; }

            #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
            Log.info(DebugPrint::Function::Display, "ePaper: Logo update starting (non-blocking)...");
            #endif

            mSecondCnt = 10;
            mRefreshState = RefreshStatus::LOGO_WAIT;
            break;

        case RefreshStatus::LOGO_WAIT:
            if(mSecondCnt != 0) break;
            mRefreshState = RefreshStatus::WHITE;
            _display->firstPage();
            break;

        case RefreshStatus::BLACK:
            _display->setRotation(0);
            _display->setFullWindow();
            _display->firstPage();
            _display->fillScreen(GxEPD_BLACK);
            if(_display->nextPage()) { resetBusyStats579(); break; }
            mRefreshState = RefreshStatus::WHITE;
            _display->firstPage();
            break;

        case RefreshStatus::WHITE:
            _display->setRotation(0);
            _display->setFullWindow();
            _display->firstPage();
            _display->fillScreen(GxEPD_WHITE);
            if(_display->nextPage()) { resetBusyStats579(); break; }
            mRefreshState = RefreshStatus::PARTITIALS;
            break;

        case RefreshStatus::PARTITIALS:
            _display->setRotation(mDisplayRotation);
            mRefreshState = RefreshStatus::DONE;
            break;

        default:
            break;
    }

    vTaskDelay(pdMS_TO_TICKS(10));
}

void DisplayEPaper579::tickerSecond() {
    if(RefreshStatus::LOGO_WAIT == mRefreshState) {
        if(mSecondCnt != 0) mSecondCnt--;
    }
}

void DisplayEPaper579::renderBootLogo() {
    if (!_display) return;

    uint16_t displayWidth = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 272 : 792;
    uint16_t displayHeight = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 792 : 272;

    int16_t logo_x = static_cast<int16_t>((displayWidth - 200) / 2);
    int16_t logo_y = static_cast<int16_t>((displayHeight - 200) / 2);

    _display->drawInvertedBitmap(logo_x, logo_y, logo, 200, 200, GxEPD_BLACK);
}

void DisplayEPaper579::renderHeader() {
    static bool showDeviceName = false;
    static uint32_t lastToggle = 0;

    if (mPendingNetworkConnected && (millis() - lastToggle > 60000)) {
        showDeviceName = !showDeviceName;
        lastToggle = millis();
    }

    if (mCurrentOrientation == DisplayOrientation::PORTRAIT) {
        _display->fillRect(mHeaderRegion.x, mHeaderRegion.y, mHeaderRegion.width, mHeaderRegion.height, GxEPD_BLACK);
        _display->setTextColor(GxEPD_WHITE);
    } else {
        _display->drawRect(mHeaderRegion.x, mHeaderRegion.y, mHeaderRegion.width, mHeaderRegion.height, GxEPD_BLACK);
        _display->setTextColor(GxEPD_BLACK);
    }
    _display->setFont(getHeaderFont());

    String headerText;
    if (!mPendingNetworkConnected) {
        headerText = STR_NO_WIFI;
    } else if (showDeviceName && mPendingDeviceName.length() > 0) {
        headerText = mPendingDeviceName;
    } else {
        headerText = mPendingIp;
    }

    snprintf(_fmtText, EPAPER_MAX_TEXT_LEN, "%s", headerText.c_str());

    int16_t x1, y1;
    uint16_t w, h;
    _display->getTextBounds(_fmtText, 0, 0, &x1, &y1, &w, &h);

    int16_t text_x = static_cast<int16_t>(mHeaderRegion.x + (mHeaderRegion.width - w) / 2);
    int16_t text_y = static_cast<int16_t>(mHeaderRegion.y + mHeaderRegion.height - 9);

    _display->setCursor(text_x, text_y);
    _display->print(_fmtText);

    mCachedIP = mPendingIp;
    mCachedNetworkConnected = mPendingNetworkConnected;
}

void DisplayEPaper579::renderStaticSymbols() {
    _display->setTextColor(GxEPD_BLACK);

    if (!mStaticSymbolsDrawn) {
        uint16_t symbolAreaWidth = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 48 : 43;
        int16_t symbol_height = static_cast<int16_t>(mDailyRegion.height + mTotalRegion.height + mStatusRegion.height + 4);
        _display->fillRect(mDailyRegion.x, mDailyRegion.y, symbolAreaWidth, symbol_height, GxEPD_WHITE);
//        _display->drawRect(mDailyRegion.x, mDailyRegion.y, symbolAreaWidth, symbol_height, GxEPD_BLACK);
    }

    uint16_t symbol_x = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? mSymbolX : (mDailyRegion.x + mSymbolX);
    uint16_t symbol_y = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 7 : 8;
    int16_t daily_y = static_cast<int16_t>(mDailyRegion.y + symbol_y);
    int16_t total_y = static_cast<int16_t>(mTotalRegion.y + symbol_y);
    int16_t status_y = static_cast<int16_t>(mStatusRegion.y + symbol_y);

    _display->drawInvertedBitmap(symbol_x, daily_y, myToday, 30, 30, GxEPD_BLACK);
    _display->drawInvertedBitmap(symbol_x, total_y, mySigma, 30, 30, GxEPD_BLACK);
    _display->drawInvertedBitmap(symbol_x, status_y, mySun, 30, 30, GxEPD_BLACK);

    mStaticSymbolsDrawn = true;
}

void DisplayEPaper579::renderPower() {
    _display->fillRect(mPowerRegion.x, mPowerRegion.y, mPowerRegion.width, mPowerRegion.height, GxEPD_WHITE);
//    _display->drawRect(mPowerRegion.x, mPowerRegion.y, mPowerRegion.width, mPowerRegion.height, GxEPD_BLACK);

    formatPowerText(mPendingTotalPower, _fmtText, EPAPER_MAX_TEXT_LEN);

    _display->setTextColor(GxEPD_BLACK);
    _display->setFont(getPowerFont());

    int16_t x1, y1;
    uint16_t w, h;
    _display->getTextBounds(_fmtText, 0, 0, &x1, &y1, &w, &h);

    uint8_t offset = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 50 : 52;
    int16_t text_x = static_cast<int16_t>(mPowerRegion.x + (mPowerRegion.width - w) / 2);
    int16_t text_y = static_cast<int16_t>(mPowerRegion.y + offset);

    _display->setCursor(text_x, text_y);
    _display->print(_fmtText);

    mCachedTotalPower = mPendingTotalPower;
}

void DisplayEPaper579::renderDailyEnergy() {
    uint16_t clearX = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 50 : 45;
    uint16_t clearW = (mDailyRegion.width - clearX);
    _display->fillRect(mDailyRegion.x + clearX, mDailyRegion.y, clearW, mDailyRegion.height, GxEPD_WHITE);
//    _display->drawRect(mDailyRegion.x + clearX, mDailyRegion.y, clearW, mDailyRegion.height, GxEPD_BLACK);

    bool useKilo;
    char energyText[20];
    formatEnergyText(mPendingTotalYieldDay, energyText, sizeof(energyText), useKilo);
    String unit = useKilo ? "kWh" : "Wh";

    _display->setTextColor(GxEPD_BLACK);
    _display->setFont(getEnergyFont());

    int16_t x1, y1;
    uint16_t w, h;
    _display->getTextBounds(energyText, 0, 0, &x1, &y1, &w, &h);

    int16_t number_x = static_cast<int16_t>(mDailyRegion.x + (mDailyRegion.width - w) / 2);
    int16_t number_y = static_cast<int16_t>(mDailyRegion.y + 34);
    _display->setCursor(number_x, number_y);
    _display->print(energyText);

    _display->setFont(getExtraUnitFont());
    _display->getTextBounds(unit.c_str(), 0, 0, &x1, &y1, &w, &h);
    int16_t unit_x = static_cast<int16_t>(mDailyRegion.x + mDailyRegion.width - w - mSymbolX - 2);
    int16_t unit_y = static_cast<int16_t>(mDailyRegion.y + 32);
    _display->setCursor(unit_x, unit_y);
    _display->print(unit);

    mCachedTotalYieldDay = mPendingTotalYieldDay;
    mCachedDailyUnit = unit;
}

void DisplayEPaper579::renderTotalEnergy() {
    uint16_t clearX = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 50 : 45;
    uint16_t clearW = (mTotalRegion.width - clearX);
    _display->fillRect(mTotalRegion.x + clearX, mTotalRegion.y, clearW, mTotalRegion.height, GxEPD_WHITE);
//    _display->drawRect(mTotalRegion.x + clearX, mTotalRegion.y, clearW, mTotalRegion.height, GxEPD_BLACK);

    bool useMega = (mPendingTotalYieldTotal >= 10000);
    char energyText[20];
    if (useMega) {
        snprintf(energyText, sizeof(energyText), "%.2f", mPendingTotalYieldTotal / 1000.0f);
    } else {
        snprintf(energyText, sizeof(energyText), "%.0f", mPendingTotalYieldTotal);
    }
    String unit = useMega ? "MWh" : "kWh";

    _display->setTextColor(GxEPD_BLACK);
    _display->setFont(getEnergyFont());

    int16_t x1, y1;
    uint16_t w, h;
    _display->getTextBounds(energyText, 0, 0, &x1, &y1, &w, &h);

    int16_t number_x = static_cast<int16_t>(mTotalRegion.x + (mTotalRegion.width - w) / 2);
    int16_t number_y = static_cast<int16_t>(mTotalRegion.y + 34);
    _display->setCursor(number_x, number_y);
    _display->print(energyText);

    _display->setFont(getExtraUnitFont());
    _display->getTextBounds(unit.c_str(), 0, 0, &x1, &y1, &w, &h);
    int16_t unit_x = static_cast<int16_t>(mTotalRegion.x + mTotalRegion.width - w - mSymbolX - 2);
    int16_t unit_y = static_cast<int16_t>(mTotalRegion.y + 32);
    _display->setCursor(unit_x, unit_y);
    _display->print(unit);

    mCachedTotalYieldTotal = mPendingTotalYieldTotal;
    mCachedTotalUnit = unit;
}

void DisplayEPaper579::renderStatus() {
    uint16_t clearX = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 50 : 45;
    uint16_t clearW = (mStatusRegion.width - clearX);
    _display->fillRect(mStatusRegion.x + clearX, mStatusRegion.y, clearW, mStatusRegion.height, GxEPD_WHITE);
//    _display->drawRect(mStatusRegion.x + clearX, mStatusRegion.y, clearW, mStatusRegion.height, GxEPD_BLACK);

    _display->setTextColor(GxEPD_BLACK);
    _display->setFont(getStatusFont());

    if (mPendingIsprod == 0) {
        snprintf(_fmtText, EPAPER_MAX_TEXT_LEN, "Inverter %s", STR_OFFLINE);
    } else {
        snprintf(_fmtText, EPAPER_MAX_TEXT_LEN, "%d Inverter %s", mPendingIsprod, STR_ONLINE);
    }

    int16_t x1, y1;
    uint16_t w, h;
    _display->getTextBounds(_fmtText, 0, 0, &x1, &y1, &w, &h);

    int16_t text_x = static_cast<int16_t>(mStatusRegion.x + 25 + ((mStatusRegion.width - w) / 2));
    int16_t text_y = static_cast<int16_t>(mStatusRegion.y + 32);
    _display->setCursor(text_x, text_y);
    _display->print(_fmtText);

    mCachedIsprod = mPendingIsprod;
}

void DisplayEPaper579::renderFooter() {
    bool currentHasProduction = (mPendingIsprod > 0) && (mPendingTotalPower > 0);

    if (mCurrentOrientation == DisplayOrientation::PORTRAIT) {
        _display->fillRect(mFooterRegion.x, mFooterRegion.y, mFooterRegion.width, mFooterRegion.height, GxEPD_BLACK);
        _display->setTextColor(GxEPD_WHITE);
    } else {
        _display->drawRect(mFooterRegion.x, mFooterRegion.y, mFooterRegion.width, mFooterRegion.height, GxEPD_BLACK);
        _display->setTextColor(GxEPD_BLACK);
    }
    _display->setFont(getFooterFont());

    time_t now = Timer.getTimestamp();
    bool ntpSynced = (now >= 946684800);

    if (!mPendingNetworkConnected) {
        snprintf(_fmtText, EPAPER_MAX_TEXT_LEN, STR_NO_WIFI);
        #ifdef ENABLE_PLUGIN_DISPLAY_EXTRA_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: Footer showing WiFi status (no connection)");
        #endif
    } else if (currentHasProduction && ntpSynced) {
        snprintf(_fmtText, EPAPER_MAX_TEXT_LEN, "%s", ah::getDateTimeStr(gTimezone.toLocal(Timer.getTimestamp())).c_str());
        #ifdef ENABLE_PLUGIN_DISPLAY_EXTRA_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: Footer showing timestamp (production active, NTP synced)");
        #endif
    } else if (_changed && ntpSynced) {
        snprintf(_fmtText, EPAPER_MAX_TEXT_LEN, "%s", ah::getDateTimeStr(gTimezone.toLocal(Timer.getTimestamp())).c_str());
        #ifdef ENABLE_PLUGIN_DISPLAY_EXTRA_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: Footer showing timestamp (data changed, NTP synced)");
        #endif
    } else {
        snprintf(_fmtText, EPAPER_MAX_TEXT_LEN, "%s: %s", STR_VERSION, VERSION_STRING);
        #ifdef ENABLE_PLUGIN_DISPLAY_EXTRA_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: Footer showing version (no changes/production OR NTP not synced)");
        #endif
    }

    int16_t x1, y1;
    uint16_t w, h;
    _display->getTextBounds(_fmtText, 0, 0, &x1, &y1, &w, &h);

    int16_t text_x = static_cast<int16_t>(mFooterRegion.x + (mFooterRegion.width - w) / 2);
    int16_t text_y = static_cast<int16_t>(mFooterRegion.y + mFooterRegion.height - 9);

    _display->setCursor(text_x, text_y);
    _display->print(_fmtText);

    mCachedHasProduction = currentHasProduction;

    #ifdef ENABLE_PLUGIN_DISPLAY_EXTRA_DEBUG
    Log.info(DebugPrint::Function::Display, "ePaper: Footer rendered - Production=%s, Network=%s, Changed=%s, NTP=%s, Text='%s'",
              currentHasProduction ? "YES" : "NO",
              mPendingNetworkConnected ? "YES" : "NO",
              _changed ? "YES" : "NO",
              ntpSynced ? "YES" : "NO",
              _fmtText);
    #endif
}

void DisplayEPaper579::renderMqtt() {
    if (mCurrentOrientation != DisplayOrientation::LANDSCAPE) return;

    bool mqttConnected = mApp ? mApp->getMqttIsConnected() : false;

    _display->fillRect(mMqttRegion.x, mMqttRegion.y, mMqttRegion.width, mMqttRegion.height, GxEPD_WHITE);
//    _display->drawRect(mMqttRegion.x, mMqttRegion.y, mMqttRegion.width, mMqttRegion.height, GxEPD_BLACK);

    int16_t mqttX = static_cast<int16_t>(mMqttRegion.x + 10);
    int16_t mqttY = static_cast<int16_t>(mMqttRegion.y + 7);
    int16_t textX = static_cast<int16_t>(mqttX + 3);
    int16_t textY = static_cast<int16_t>(mqttY + 3);

    if (mqttConnected) {
        _display->drawRect(mqttX, mqttY, 29, 13, GxEPD_BLACK);
        _display->setFont(nullptr);
        _display->setTextSize(1);
        _display->setTextColor(GxEPD_BLACK);
        _display->setCursor(textX, textY);
        _display->print("MQTT");
    }
}

void DisplayEPaper579::renderWifi() {
    uint16_t wifiY = static_cast<uint16_t>(mWifiRegion.y + 24);
    int16_t x1, y1;
    uint16_t w, h;

    const uint16_t labelX = mWifiRegion.x + mSymbolX;
    const uint16_t centerX = static_cast<uint16_t>(mWifiRegion.x + 140);
    const uint16_t unitX = static_cast<uint16_t>(mWifiRegion.x + mWifiRegion.width - mSymbolX -2);

    _display->fillRect(mWifiRegion.x, mWifiRegion.y, mWifiRegion.width, mWifiRegion.height, GxEPD_WHITE);
//    _display->drawRect(mWifiRegion.x, mWifiRegion.y, mWifiRegion.width, mWifiRegion.height, GxEPD_BLACK);

    if (mCurrentOrientation == DisplayOrientation::PORTRAIT) {
        _display->setFont(getExtraFont());
        _display->setTextColor(GxEPD_BLACK);
        _display->setCursor(labelX, wifiY);
        _display->print("WiFi:");

        int16_t barsX = static_cast<int16_t>(centerX - 40);
        int16_t barsY = static_cast<int16_t>(wifiY - 16);
        drawWifiSignalBars(barsX, barsY, mExtraInfo.wifiSignal);

        char wifiValue[16];
        if (mExtraInfo.wifiSignal != -99) {
            snprintf(wifiValue, sizeof(wifiValue), "%d", mExtraInfo.wifiSignal);
        } else {
            snprintf(wifiValue, sizeof(wifiValue), "---");
        }

        _display->getTextBounds(wifiValue, 0, 0, &x1, &y1, &w, &h);
        int16_t wifiValueX = static_cast<int16_t>(centerX - w/2 + 36);
        _display->setCursor(wifiValueX, wifiY);
        _display->print(wifiValue);

        _display->setFont(getExtraUnitFont());
        _display->getTextBounds("dBm", 0, 0, &x1, &y1, &w, &h);
        int16_t wifiUnitX = static_cast<int16_t>(unitX - w);
        int16_t wifiUnitY = static_cast<int16_t>(wifiY - 2);
        _display->setCursor(wifiUnitX, wifiUnitY);
        _display->print("dBm");
   } else {
        int16_t barsX = static_cast<int16_t>(mWifiRegion.x + 12);
        int16_t barsY = static_cast<int16_t>(mWifiRegion.y + 1);
        drawWifiSignalBars(barsX, barsY, mExtraInfo.wifiSignal);

        int16_t textX = static_cast<int16_t>(barsX + 3);
        int16_t textY = static_cast<int16_t>(barsY + 18);
        _display->setFont(nullptr);
        _display->setTextSize(1);
        _display->setTextColor(GxEPD_BLACK);
        _display->setCursor(textX, textY);
        _display->print("WiFi");
    }
}

void DisplayEPaper579::drawWifiSignalBars(int16_t x, int16_t y, int16_t rssi) {
    const uint16_t barWidth = 6;
    const uint16_t barSpacing = 1;
    const uint16_t maxHeight = 16;
    uint16_t heights[4] = {4, 8, 12, 16};

    uint8_t activeBars = 0;
    if (rssi > -50) activeBars = 4;
    else if (rssi > -60) activeBars = 3;
    else if (rssi > -70) activeBars = 2;
    else if (rssi > -80) activeBars = 1;

    for (uint8_t i = 0; i < 4; i++) {
        int16_t barX = static_cast<int16_t>(x + i * (barWidth + barSpacing));
        int16_t barY = static_cast<int16_t>(y + maxHeight - heights[i]);

        if (i < activeBars) {
            _display->fillRect(barX, barY, barWidth, heights[i], GxEPD_BLACK);
        } else {
            _display->drawRect(barX, barY, barWidth, heights[i], GxEPD_BLACK);
        }
    }
}

void DisplayEPaper579::renderRadio() {
    uint16_t radioY = static_cast<uint16_t>(mRadioRegion.y + 24);
    int16_t x1, y1;
    uint16_t w, h;

    const uint16_t labelX = mRadioRegion.x + mSymbolX;
    const uint16_t centerX = static_cast<uint16_t>(mRadioRegion.x + 140);
    const uint16_t unitX = static_cast<uint16_t>(mRadioRegion.x + mRadioRegion.width - mSymbolX -2);

    _display->fillRect(mRadioRegion.x, mRadioRegion.y, mRadioRegion.width, mRadioRegion.height, GxEPD_WHITE);
//    _display->drawRect(mRadioRegion.x, mRadioRegion.y, mRadioRegion.width, mRadioRegion.height, GxEPD_BLACK);

    if (mCurrentOrientation == DisplayOrientation::PORTRAIT) {
        _display->setFont(getExtraFont());
        _display->setTextColor(GxEPD_BLACK);
        _display->setCursor(labelX, radioY);
        _display->print("Radio:");

        int16_t barsX = static_cast<int16_t>(centerX - 40);
        int16_t barsY = static_cast<int16_t>(radioY - 16);
        drawRadioSignalBars(barsX, barsY, mPendingRadioSignal);

        char radioValue[16];
        if (mPendingRadioSignal != -99) {
            snprintf(radioValue, sizeof(radioValue), "%d", mPendingRadioSignal);
        } else {
            snprintf(radioValue, sizeof(radioValue), "---");
        }

        _display->getTextBounds(radioValue, 0, 0, &x1, &y1, &w, &h);
        int16_t radioValueX = static_cast<int16_t>(centerX - w/2 + 36);
        _display->setCursor(radioValueX, radioY);
        _display->print(radioValue);

        _display->setFont(getExtraUnitFont());
        _display->getTextBounds("dBm", 0, 0, &x1, &y1, &w, &h);
        int16_t radioUnitX = static_cast<int16_t>(unitX - w);
        int16_t radioUnitY = static_cast<int16_t>(radioY - 2);
        _display->setCursor(radioUnitX, radioUnitY);
        _display->print("dBm");
   } else {
        int16_t barsX = static_cast<int16_t>(mRadioRegion.x + 12);
        int16_t barsY = static_cast<int16_t>(mRadioRegion.y + 1);
        drawRadioSignalBars(barsX, barsY, mPendingRadioSignal);

        int16_t textX = static_cast<int16_t>(barsX - 1);
        int16_t textY = static_cast<int16_t>(barsY + 18);
        _display->setFont(nullptr);
        _display->setTextSize(1);
        _display->setTextColor(GxEPD_BLACK);
        _display->setCursor(textX, textY);
        _display->print("Radio");
    }
}

void DisplayEPaper579::drawRadioSignalBars(int16_t x, int16_t y, int16_t rssi) {
    const uint16_t barWidth = 6;
    const uint16_t barSpacing = 1;
    const uint16_t maxHeight = 16;
    uint16_t heights[4] = {4, 8, 12, 16};

    uint8_t activeBars = 0;
    if (rssi > -50) activeBars = 4;
    else if (rssi > -60) activeBars = 3;
    else if (rssi > -70) activeBars = 2;
    else if (rssi > -80) activeBars = 1;

    for (uint8_t i = 0; i < 4; i++) {
        int16_t barX = static_cast<int16_t>(x + i * (barWidth + barSpacing));
        int16_t barY = static_cast<int16_t>(y + maxHeight - heights[i]);

        if (i < activeBars) {
            _display->fillRect(barX, barY, barWidth, heights[i], GxEPD_BLACK);
        } else {
            _display->drawRect(barX, barY, barWidth, heights[i], GxEPD_BLACK);
        }
    }
}

void DisplayEPaper579::renderExtraInfo() {
    _display->setTextColor(GxEPD_BLACK);
    renderHourlyChart();
    renderNormalExtraInfo();
}

void DisplayEPaper579::renderNormalExtraInfo() {
    uint16_t lineHeight = 32;
    const uint16_t labelX = mExtraRegion.x + mSymbolX;
    const uint16_t offset = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 2 : 5;
    const uint16_t centerX = static_cast<uint16_t>(150 - offset);
    const uint16_t unitX = static_cast<uint16_t>(mExtraRegion.width - mSymbolX - offset);

    int16_t x1, y1;
    uint16_t w, h;

    uint16_t weekY = static_cast<uint16_t>(mExtraRegion.y + 25);
    _display->setFont(getExtraFont());
    _display->setCursor(labelX, weekY);
    _display->print("Week:");

    char weekValue[16];
    if (mExtraInfo.hasExtraData && mExtraInfo.weeklyYield > 0) {
        snprintf(weekValue, sizeof(weekValue), "%.1f", mExtraInfo.weeklyYield / 1000);
    } else {
        snprintf(weekValue, sizeof(weekValue), "---.-");
    }

    _display->getTextBounds(weekValue, 0, 0, &x1, &y1, &w, &h);
    _display->setCursor(static_cast<int16_t>(centerX - w/2), weekY);
    _display->print(weekValue);

    _display->setFont(getExtraUnitFont());
    _display->getTextBounds("kWh", 0, 0, &x1, &y1, &w, &h);
    _display->setCursor(static_cast<int16_t>(unitX - w), static_cast<int16_t>(weekY - 2));
    _display->print("kWh");

    uint16_t monthY = static_cast<uint16_t>(weekY + lineHeight);
    _display->setFont(getExtraFont());
    _display->setCursor(labelX, monthY);
    _display->print("Month:");

    char monthValue[16];
    if (mExtraInfo.hasExtraData && mExtraInfo.monthlyYield > 0) {
        snprintf(monthValue, sizeof(monthValue), "%.1f", mExtraInfo.monthlyYield / 1000);
    } else {
        snprintf(monthValue, sizeof(monthValue), "---.-");
    }

    _display->getTextBounds(monthValue, 0, 0, &x1, &y1, &w, &h);
    _display->setCursor(static_cast<int16_t>(centerX - w/2), monthY);
    _display->print(monthValue);

    _display->setFont(getExtraUnitFont());
    _display->getTextBounds("kWh", 0, 0, &x1, &y1, &w, &h);
    _display->setCursor(static_cast<int16_t>(unitX - w), static_cast<int16_t>(monthY - 2));
    _display->print("kWh");

    uint16_t yearY = static_cast<uint16_t>(monthY + lineHeight);
    _display->setFont(getExtraFont());
    _display->setCursor(labelX, yearY);
    _display->print("Year:");

    char yearValue[16];
    if (mExtraInfo.hasExtraData && mExtraInfo.yearlyYield > 0) {
        snprintf(yearValue, sizeof(yearValue), "%.1f", mExtraInfo.yearlyYield / 1000);
    } else {
        snprintf(yearValue, sizeof(yearValue), "---.-");
    }

    _display->getTextBounds(yearValue, 0, 0, &x1, &y1, &w, &h);
    _display->setCursor(static_cast<int16_t>(centerX - w/2), yearY);
    _display->print(yearValue);

    _display->setFont(getExtraUnitFont());
    _display->getTextBounds("kWh", 0, 0, &x1, &y1, &w, &h);
    _display->setCursor(static_cast<int16_t>(unitX - w), static_cast<int16_t>(yearY - 2));
    _display->print("kWh");
}

void DisplayEPaper579::requestAsyncUpdate(float totalPower, float totalYieldDay, float totalYieldTotal,
                                          uint8_t isprod, String ip, bool networkConnected, String deviceName,
                                          int8_t wifiRssi, int8_t radioRssi) {
    // Statistik-Zähler
    mUpdateStats.totalRequests++;
    if (mUpdateStats.totalRequests % 100 == 0) {
        printUpdateStatistics();
    }

    if (mAsyncStep != AsyncDisplayStep::IDLE) {
        mPendingTotalPower = totalPower;
        mPendingTotalYieldDay = totalYieldDay;
        mPendingTotalYieldTotal = totalYieldTotal;
        mPendingIsprod = isprod;
        mPendingIp = ip;
        mPendingNetworkConnected = networkConnected;
        mPendingDeviceName = deviceName;
        mPendingWifiSignal = wifiRssi;
        mPendingRadioSignal = radioRssi;
        return;
    }

    if (RefreshStatus::DONE != mRefreshState) return;

    mPendingTotalPower = totalPower;
    mPendingTotalYieldDay = totalYieldDay;
    mPendingTotalYieldTotal = totalYieldTotal;
    mPendingIsprod = isprod;
    mPendingIp = ip;
    mPendingNetworkConnected = networkConnected;
    mPendingDeviceName = deviceName;
    mPendingWifiSignal = wifiRssi;
    mPendingRadioSignal = radioRssi;
    mAsyncUpdateRequested = true;
    mAsyncStep = AsyncDisplayStep::CHECK_CHANGES;
    mAsyncStartTime = millis();
}

bool DisplayEPaper579::checkForChanges() {
    #ifdef PLUGIN_MEMORY_DEBUG
    // Boot-Debug ausgeben (nur einmal)
    static bool debugPrinted = false;
    if (!debugPrinted && mBootDebugLog.length() > 0) {
        Log.info(DebugPrint::Function::Display, "ePaper: %s", mBootDebugLog.c_str());
        debugPrinted = true;
    }

    Log.info(DebugPrint::Function::Display, "ePaper: checkForChanges() === RTC Memory Dump ===");
    Log.info(DebugPrint::Function::Display, "ePaper: Magic 0x%08X (valid: %s)",
             rtc_chartMagic,
             rtc_chartMagic == 0xC4A27DA7 ? "YES" : "NO");

    Log.info(DebugPrint::Function::Display, "ePaper: --- Hourly Chart ---");
    Log.info(DebugPrint::Function::Display, "ePaper: Initialized: %s", rtc_hourlyInitialized ? "true" : "false");
    Log.info(DebugPrint::Function::Display, "ePaper: Current Hour: %d", rtc_hourlyCurrentHour);
    Log.info(DebugPrint::Function::Display, "ePaper: Max Value: %.2f", rtc_hourlyMaxValue);
    Log.info(DebugPrint::Function::Display, "ePaper: Last Yield Day: %.2f", rtc_hourlyLastYieldDay);

    Log.info(DebugPrint::Function::Display, "ePaper: Current Values:");
    for (int i = 0; i < 24; i++) {
        if (rtc_hourlyCurrentValues[i] > 0) {
            Log.info(DebugPrint::Function::Display, "ePaper:   [%02d]: %.0f Wh", i, rtc_hourlyCurrentValues[i]);
        }
    }

    Log.info(DebugPrint::Function::Display, "ePaper: --- Forecast Chart ---");
    Log.info(DebugPrint::Function::Display, "ePaper: Initialized: %s", rtc_forecastInitialized ? "true" : "false");
    Log.info(DebugPrint::Function::Display, "ePaper: Current Hour: %d", rtc_forecastCurrentHour);
    Log.info(DebugPrint::Function::Display, "ePaper: Last API Update: %lu", rtc_forecastLastApiUpdate);
    #endif

    bool hasChanges = false;

    updateExtraInfoFromApp();
    updateHourlyData(mPendingTotalYieldDay);
    updateForecastActualData();

    if (mPendingNetworkConnected) {
        mExtraInfo.wifiSignal = mPendingWifiSignal;
    } else {
        mExtraInfo.wifiSignal = -99;
    }

    bool forceAll = mFirstDisplayAfterBoot || (mCachedTotalPower < 0) ||
                   (mCachedIP.length() == 0) || (mCachedIsprod == 255);

    #ifdef ENABLE_PLUGIN_DISPLAY_EXTRA_EXTRA_DEBUG
    Log.info(DebugPrint::Function::Display, "ePaper: Checking for changes - ForceAll=%s, FirstBoot=%s",
              forceAll ? "YES" : "NO", mFirstDisplayAfterBoot ? "YES" : "NO");
    Log.info(DebugPrint::Function::Display, "ePaper: Cached: Power=%.0f, Daily=%.0f, Total=%.0f, Status=%d, IP='%s'",
              mCachedTotalPower, mCachedTotalYieldDay, mCachedTotalYieldTotal, mCachedIsprod, mCachedIP.c_str());
    Log.info(DebugPrint::Function::Display, "ePaper: Pending: Power=%.0f, Daily=%.0f, Total=%.0f, Status=%d, IP='%s'",
              mPendingTotalPower, mPendingTotalYieldDay, mPendingTotalYieldTotal, mPendingIsprod, mPendingIp.c_str());
    #endif

    static uint32_t lastHeaderToggle = 0;
    bool headerToggleTime = mPendingNetworkConnected && (millis() - lastHeaderToggle > 60000);

    if (forceAll || hasStringChanged(mPendingIp, mCachedIP) ||
        (mPendingNetworkConnected != mCachedNetworkConnected) || headerToggleTime) {
        mNeedHeaderUpdate = true;
        hasChanges = true;
        mUpdateStats.headerUpdates++;
        if (headerToggleTime) lastHeaderToggle = millis();
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: ✓ Header needs update (toggle=%s)", headerToggleTime ? "YES" : "NO");
        #endif
    }

    if (forceAll || !mStaticSymbolsDrawn) {
        mNeedSymbolsUpdate = true;
        hasChanges = true;
        mUpdateStats.symbolsUpdates++;
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: ✓ Symbols need update (drawn=%s)", mStaticSymbolsDrawn ? "YES" : "NO");
        #endif
    }

    bool dataUpdatesDetected = false;

    bool powerChanged = hasValueChanged(mPendingTotalPower, mCachedTotalPower, 1.0f);
    if (forceAll || powerChanged) {
        mNeedPowerUpdate = true;
        hasChanges = true;
        mUpdateStats.powerUpdates++;
        dataUpdatesDetected = true;
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: ✓ Power needs update (changed=%s, diff=%.0f)",
                  powerChanged ? "YES" : "NO", fabs(mPendingTotalPower - mCachedTotalPower));
        #endif
    }

    bool dailyChanged = hasValueChanged(mPendingTotalYieldDay, mCachedTotalYieldDay, 1.0f);
    if (forceAll || dailyChanged) {
        mNeedDailyUpdate = true;
        hasChanges = true;
        mUpdateStats.dailyUpdates++;
        dataUpdatesDetected = true;

        bool useKilo = (mPendingTotalYieldDay >= 10000);
        String newUnit = useKilo ? "kWh" : "Wh";
        if (forceAll || (newUnit != mCachedDailyUnit)) {
            mNeedDailyUnitUpdate = true;
            #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
            Log.info(DebugPrint::Function::Display, "ePaper: ✓ Daily unit change: %s → %s", mCachedDailyUnit.c_str(), newUnit.c_str());
            #endif
        }

        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: ✓ Daily needs update (changed=%s, diff=%.0f)",
                  dailyChanged ? "YES" : "NO", fabs(mPendingTotalYieldDay - mCachedTotalYieldDay));
        #endif
    }

    bool totalChanged = hasValueChanged(mPendingTotalYieldTotal, mCachedTotalYieldTotal, 1.0f);
    if (forceAll || totalChanged) {
        mNeedTotalUpdate = true;
        hasChanges = true;
        mUpdateStats.totalUpdates++;
        dataUpdatesDetected = true;

        bool useMega = (mPendingTotalYieldTotal >= 10000);
        String newUnit = useMega ? "MWh" : "kWh";
        if (forceAll || (newUnit != mCachedTotalUnit)) {
            mNeedTotalUnitUpdate = true;
            #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
            Log.info(DebugPrint::Function::Display, "ePaper: ✓ Total unit change: %s → %s", mCachedTotalUnit.c_str(), newUnit.c_str());
            #endif
        }

        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: ✓ Total needs update (changed=%s, diff=%.0f)",
                  totalChanged ? "YES" : "NO", fabs(mPendingTotalYieldTotal - mCachedTotalYieldTotal));
        #endif
    }

    if (forceAll || (mPendingIsprod != mCachedIsprod)) {
        mNeedStatusUpdate = true;
        hasChanges = true;
        mUpdateStats.statusUpdates++;
        dataUpdatesDetected = true;
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: ✓ Status needs update (%d → %d)", mCachedIsprod, mPendingIsprod);
        #endif
    }

    // Prüfe auf Chart-Änderungen
    static float lastHourlyValues[24] = {0};
    static bool hourlyValuesInitialized = false;
    bool hourlyChanged = false;

    if (!hourlyValuesInitialized) {
        for (int i = 0; i < 24; i++) {
            lastHourlyValues[i] = mHourlyChart.currentHourlyValues[i];
        }
        hourlyValuesInitialized = true;
    } else {
        for (int i = 0; i < 24; i++) {
            if (fabs(mHourlyChart.currentHourlyValues[i] - lastHourlyValues[i]) >= 1.0f) {
                hourlyChanged = true;
                lastHourlyValues[i] = mHourlyChart.currentHourlyValues[i];
            }
        }
    }

    if (hourlyChanged || forceAll) {
        mNeedHourlyUpdate = true;
        hasChanges = true;
        mUpdateStats.hourlyUpdates++;

        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: ✓ Hourly chart needs update (changed=%s, hourlyChanged=%s)",
                  mExtraInfoChanged ? "YES" : "NO", hourlyChanged ? "YES" : "NO");
        #endif
    }

    // Prüfe Forecast1 (Wh/h) - bei API-Update, Hourly-Update oder forceAll
    static uint32_t lastForecastApiUpdate = 0;
    bool apiUpdated = (mForecastChart.lastApiUpdate != lastForecastApiUpdate);

    if (forceAll || apiUpdated || mNeedHourlyUpdate) {
        mNeedForec1Update = true;
        hasChanges = true;
        mUpdateStats.forec1Updates++;  // NEU
        if (apiUpdated) lastForecastApiUpdate = mForecastChart.lastApiUpdate;
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: ✓ Forecast1 (Wh/h) needs update (API=%s, Hourly=%s, Force=%s)",
                  apiUpdated ? "YES" : "NO",
                  mNeedHourlyUpdate ? "YES" : "NO",
                  forceAll ? "YES" : "NO");
        #endif
    }

    // Prüfe Forecast2 (Wh Total) - bei API-Update, Hourly-Update oder forceAll
    if (forceAll || apiUpdated || mNeedHourlyUpdate) {
        mNeedForec2Update = true;
        hasChanges = true;
        mUpdateStats.forec2Updates++;  // NEU
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: ✓ Forecast2 (Wh Total) needs update (API=%s, Hourly=%s, Force=%s)",
                  apiUpdated ? "YES" : "NO",
                  mNeedHourlyUpdate ? "YES" : "NO",
                  forceAll ? "YES" : "NO");
        #endif
    }

    if (mExtraInfoChanged || forceAll) {
        mNeedExtraUpdate = true;
        hasChanges = true;
        mUpdateStats.extraUpdates++;

        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: ✓ Extra info needs update (changed=%s, hourlyChanged=%s)",
                  mExtraInfoChanged ? "YES" : "NO", hourlyChanged ? "YES" : "NO");
        #endif
        mExtraInfoChanged = false;
    }

    // WiFi prüfen - eigene Logik wegen static-Variable Problemen
    static int16_t cachedWifiSignal = -99;
    static bool wifiInitialized = false;

    if (!wifiInitialized) {
        // Erstes Mal - nur initialisieren, kein Update
        cachedWifiSignal = mExtraInfo.wifiSignal;
        wifiInitialized = true;
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: WiFi initialized to %d dBm", cachedWifiSignal);
        #endif
    } else {
        int16_t diff = static_cast<int16_t>(abs(mExtraInfo.wifiSignal - cachedWifiSignal));

        if (forceAll || diff >= 1) {
            mNeedWifiUpdate = true;
            hasChanges = true;
            mUpdateStats.wifiUpdates++;
            #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
            Log.info(DebugPrint::Function::Display, "ePaper: ✓ WiFi needs update (%d dBm → %d dBm, diff=%d, threshold=1)",
                      cachedWifiSignal, mExtraInfo.wifiSignal, diff);
            #endif
            cachedWifiSignal = mExtraInfo.wifiSignal;
        }
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        else if (diff > 0) {
            Log.info(DebugPrint::Function::Display, "ePaper: WiFi change ignored (%d dBm → %d dBm, diff=%d < 1)",
                      cachedWifiSignal, mExtraInfo.wifiSignal, diff);
        }
        #endif
    }

    static int16_t cachedRadioSignal = -99;
    static bool radioInitialized = false;

    if (!radioInitialized) {
        cachedRadioSignal = mPendingRadioSignal;
        radioInitialized = true;
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: Radio initialized to %d dBm", cachedRadioSignal);
        #endif
    } else {
        int16_t diff = static_cast<int16_t>(abs(mPendingRadioSignal - cachedRadioSignal));

        if (forceAll || diff >= 1) {
            mNeedRadioUpdate = true;
            hasChanges = true;
            mUpdateStats.radioUpdates++;
            #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
            Log.info(DebugPrint::Function::Display, "ePaper: ✓ Radio needs update (%d dBm → %d dBm, diff=%d)",
                      cachedRadioSignal, mPendingRadioSignal, diff);
            #endif
            cachedRadioSignal = mPendingRadioSignal;
        }
    }

    if (mCurrentOrientation == DisplayOrientation::LANDSCAPE) {
        bool mqttConnected = mApp ? mApp->getMqttIsConnected() : false;
        static bool lastMqttConnected = false;
        if (forceAll || (mqttConnected != lastMqttConnected)) {
            mNeedMqttUpdate = true;
            hasChanges = true;
            mUpdateStats.mqttUpdates++;
            lastMqttConnected = mqttConnected;
            #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
            Log.info(DebugPrint::Function::Display, "ePaper: ✓ MQTT needs update (%s → %s)",
                      lastMqttConnected ? "ON" : "OFF", mqttConnected ? "ON" : "OFF");
            #endif
        }
    }

    bool currentHasProduction = (mPendingIsprod > 0) && (mPendingTotalPower > 0);
    if (forceAll || (currentHasProduction != mCachedHasProduction) ||
        (mPendingNetworkConnected != mCachedNetworkConnected) || dataUpdatesDetected) {
        mNeedFooterUpdate = true;
        hasChanges = true;
        mUpdateStats.footerUpdates++;
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: ✓ Footer needs update (production=%s, network=%s, dataUpdates=%s)",
                  currentHasProduction ? "YES" : "NO",
                  mPendingNetworkConnected ? "YES" : "NO",
                  dataUpdatesDetected ? "YES" : "NO");
        #endif
    }

    if (hasChanges) {
        _changed = true;
    }
    return hasChanges;
}

void DisplayEPaper579::processAsyncUpdate() {
    if (!mAsyncUpdateRequested || mAsyncStep == AsyncDisplayStep::IDLE) return;

    static uint32_t lastStepTime = 0;
    uint32_t currentTime = millis();

    if (currentTime - lastStepTime < 200) return;

    bool workDone = false;
    int maxSteps = 19;  // Sicherheitsnetz gegen Endlosschleife

    while (!workDone && maxSteps > 0) {
        maxSteps--;

        switch(mAsyncStep) {
            case AsyncDisplayStep::IDLE:
                workDone = true;   // nichts zu tun
                break;

            case AsyncDisplayStep::CHECK_CHANGES:
                if (checkForChanges()) {
                    mAsyncStep = AsyncDisplayStep::LOGO_TRANSITION;
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Changes detected - starting render sequence");
                    #endif
                } else {
                    resetAsyncState();
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: No changes detected - aborting update");
                    #endif
                }
                lastStepTime = currentTime;
                workDone = true;  // CHECK_CHANGES immer stoppen
                break;

            case AsyncDisplayStep::LOGO_TRANSITION:
                if (mLogoDisplayed) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Logo transition (clearing screen)");
                    #endif
                    _display->setFullWindow();
                    _display->firstPage();
                    _display->fillScreen(GxEPD_WHITE);
                    if (_display->nextPage()) {
                        resetBusyStats579();
                        return;
                    }
                    resetBusyStats579();
                    mLogoDisplayed = false;
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Logo cleared - transition complete");
                    #endif
                }

                // NEU: Erster Forecast-API-Call VOR dem Content-Rendering
                static bool firstForecastFetched = false;
                static bool rtcWasValid = (rtc_chartMagic == 0xC4A27DA7 && rtc_forecastInitialized);

                if (!firstForecastFetched && mPendingNetworkConnected) {
                    // NUR API-Call wenn RTC NICHT valid war
                    if (!rtcWasValid) {
                        #ifdef PLUGIN_FORECAST_DEBUG
                        Log.info(DebugPrint::Function::Display, "ePaper: Forecast: Fetching data before first render (no valid RTC data)");
                        #endif
                        if (fetchForecastData()) {
                            firstForecastFetched = true;
                            mForecastNextUpdate = millis() + 900000;
                            #ifdef PLUGIN_FORECAST_DEBUG
                            Log.info(DebugPrint::Function::Display, "ePaper: Forecast: First fetch completed, data ready for render");
                            #endif
                        } else {
                            mForecastNextUpdate = millis() + 300000;
                            #ifdef PLUGIN_FORECAST_DEBUG
                            Log.warn(DebugPrint::Function::Display, "epaper: Forecast: First fetch failed, retry in 5min");
                            #endif
                        }
                        workDone = true;  // API-Call braucht Zeit
                    } else {
                        firstForecastFetched = true;
                        #ifdef PLUGIN_FORECAST_DEBUG
                        Log.info(DebugPrint::Function::Display, "ePaper: Forecast: Skipping initial fetch - valid RTC data present");
                        #endif
                    }
                }

                mAsyncStep = AsyncDisplayStep::CONTENT_RENDER;
                lastStepTime = currentTime;
                // Kein workDone, weiterspringen !
                break;

            case AsyncDisplayStep::CONTENT_RENDER:
                if (mFirstDisplayAfterBoot || (mCachedTotalPower < 0) ||
                    (mCachedIP.length() == 0) || (mCachedIsprod == 255)) {

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Boot mode: Complete display render");
                    uint32_t renderStart = millis();
                    #endif

                    _display->setPartialWindow(0, 0, _display->width(), _display->height());
                    _display->firstPage();
                    renderHeader();
                    renderStaticSymbols();
                    renderPower();
                    renderDailyEnergy();
                    renderTotalEnergy();
                    renderStatus();
/*
                    // Chart-Regionen umranden, nur zum Debug
                    _display->drawRect(mForec1Region.x, mForec1Region.y, mForec1Region.width, mForec1Region.height, GxEPD_BLACK);
                    _display->drawRect(mForec2Region.x, mForec2Region.y, mForec2Region.width, mForec2Region.height, GxEPD_BLACK);
                    _display->drawRect(mHourlyRegion.x, mHourlyRegion.y, mHourlyRegion.width, mHourlyRegion.height, GxEPD_BLACK);
                    _display->drawRect(mExtraRegion.x, mExtraRegion.y, mExtraRegion.width, mExtraRegion.height, GxEPD_BLACK);
                    // Ende Debug
*/
                    renderForecastPowerChart();
                    renderForecastCumulativeChart();
                    renderExtraInfo();

                    if (mCurrentOrientation == DisplayOrientation::LANDSCAPE) {
                        renderMqtt();
                    }

                    renderWifi();
                    renderRadio();
                    renderFooter();

                    if (_display->nextPage()) {
                        resetBusyStats579();
                        return;
                    }

                    resetBusyStats579();

                    mNeedSymbolsUpdate = false;
                    mNeedHeaderUpdate = false;
                    mNeedPowerUpdate = false;
                    mNeedDailyUpdate = false;
                    mNeedDailyUnitUpdate = false;
                    mNeedTotalUpdate = false;
                    mNeedTotalUnitUpdate = false;
                    mNeedStatusUpdate = false;
                    mNeedForec1Update = false;
                    mNeedForec2Update = false;
                    mNeedHourlyUpdate = false;
                    mNeedExtraUpdate = false;
                    mNeedWifiUpdate = false;
                    mNeedRadioUpdate = false;
                    mNeedMqttUpdate = false;
                    mNeedFooterUpdate = false;
                    mFirstDisplayAfterBoot = false;

                    mAsyncStep = AsyncDisplayStep::POWER_OFF;
                    workDone = true;  // Full Refresh ist Arbeit!

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Boot render completed in %lu ms", millis() - renderStart);
                    #endif
                } else {
                    mAsyncStep = AsyncDisplayStep::STEP_SYMBOLS;
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Starting step-by-step render sequence");
                    #endif
                }
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_SYMBOLS:
                if (mNeedSymbolsUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 1/14: Rendering symbols");
                    uint32_t renderStart = millis();
                    #endif

                    int16_t symbol_height = static_cast<int16_t>(mStatusRegion.y - mDailyRegion.y + mStatusRegion.height);
                    _display->setPartialWindow(mDailyRegion.x, mDailyRegion.y, 40, symbol_height);
                    _display->firstPage();
                    renderStaticSymbols();
                    if (_display->nextPage()) {
                        resetBusyStats579();
                        return;
                    }
                    resetBusyStats579();
                    mNeedSymbolsUpdate = false;
                    workDone = true;

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Symbols rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 1/14: Symbols skipped (no update needed)");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::STEP_HEADER;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_HEADER:
                if (mNeedHeaderUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 2/14: Rendering header");
                    uint32_t renderStart = millis();
                    #endif

                    _display->setPartialWindow(mHeaderRegion.x, mHeaderRegion.y, mHeaderRegion.width, mHeaderRegion.height);
                    _display->firstPage();
                    renderHeader();
                    if (_display->nextPage()) {
                        resetBusyStats579();
                        return;
                    }
                    resetBusyStats579();
                    mNeedHeaderUpdate = false;
                    workDone = true;

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Header rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 2/14: Header skipped (no update needed)");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::STEP_MQTT;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_MQTT:
                if (mCurrentOrientation == DisplayOrientation::LANDSCAPE && mNeedMqttUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 3/14: Rendering MQTT");
                    uint32_t renderStart = millis();
                    #endif

                    _display->setPartialWindow(mMqttRegion.x, mMqttRegion.y, mMqttRegion.width, mMqttRegion.height);
                    _display->firstPage();
                    renderMqtt();
                    if (_display->nextPage()) {
                        resetBusyStats579();
                        return;
                    }
                    resetBusyStats579();
                    mNeedMqttUpdate = false;
                    workDone = true;

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: MQTT rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 3/14: MQTT skipped (no update needed or portrait mode)");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::STEP_WIFI;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_WIFI:
                if (mNeedWifiUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 4/14: Rendering WiFi");
                    uint32_t renderStart = millis();
                    #endif

                    _display->setPartialWindow(mWifiRegion.x, mWifiRegion.y, mWifiRegion.width, mWifiRegion.height);
                    _display->firstPage();
                    renderWifi();
                    if (_display->nextPage()) {
                        resetBusyStats579();
                        return;
                    }
                    resetBusyStats579();
                    mNeedWifiUpdate = false;
                    workDone = true;

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: WiFi rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 4/14: WiFi skipped (no update needed)");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::STEP_RADIO;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_RADIO:
                if (mNeedRadioUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 5/14: Rendering Radio");
                    uint32_t renderStart = millis();
                    #endif

                    _display->setPartialWindow(mRadioRegion.x, mRadioRegion.y, mRadioRegion.width, mRadioRegion.height);
                    _display->firstPage();
                    renderRadio();
                    if (_display->nextPage()) {
                        resetBusyStats579();
                        return;
                    }
                    resetBusyStats579();
                    mNeedRadioUpdate = false;
                    workDone = true;

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Radio rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 5/14: Radio skipped (no update needed or landscape mode)");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::STEP_POWER;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_POWER:
                if (mNeedPowerUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 6/14: Rendering power (%.0fW)", mPendingTotalPower);
                    uint32_t renderStart = millis();
                    #endif

                    _display->setPartialWindow(mPowerRegion.x, mPowerRegion.y, mPowerRegion.width, mPowerRegion.height);
                    _display->firstPage();
                    renderPower();
                    if (_display->nextPage()) {
                        resetBusyStats579();
                        return;
                    }
                    resetBusyStats579();
                    mNeedPowerUpdate = false;
                    workDone = true;

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Power rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 6/14: Power skipped (no update needed)");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::STEP_DAILY;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_DAILY:
                if (mNeedDailyUpdate || mNeedDailyUnitUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 7/14: Rendering daily energy (%.0fWh)", mPendingTotalYieldDay);
                    uint32_t renderStart = millis();
                    #endif

                    uint16_t clearX = static_cast<uint16_t>(mDailyRegion.x + mSymbolX + 35);
                    uint16_t clearW = static_cast<uint16_t>(mDailyRegion.width - mSymbolX - 35);
                    _display->setPartialWindow(clearX, mDailyRegion.y, clearW, mDailyRegion.height);
                    _display->firstPage();
                    renderDailyEnergy();
                    if (_display->nextPage()) {
                        resetBusyStats579();
                        return;
                    }
                    resetBusyStats579();
                    mNeedDailyUpdate = false;
                    mNeedDailyUnitUpdate = false;
                    workDone = true;

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Daily rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 7/14: Daily energy skipped (no update needed)");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::STEP_TOTAL;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_TOTAL:
                if (mNeedTotalUpdate || mNeedTotalUnitUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 8/14: Rendering total energy (%.0fkWh)", mPendingTotalYieldTotal);
                    uint32_t renderStart = millis();
                    #endif

                    uint16_t clearX = static_cast<uint16_t>(mTotalRegion.x + mSymbolX + 35);
                    uint16_t clearW = static_cast<uint16_t>(mTotalRegion.width - mSymbolX - 35);
                    _display->setPartialWindow(clearX, mTotalRegion.y, clearW, mTotalRegion.height);
                    _display->firstPage();
                    renderTotalEnergy();
                    if (_display->nextPage()) {
                        resetBusyStats579();
                        return;
                    }
                    resetBusyStats579();
                    mNeedTotalUpdate = false;
                    mNeedTotalUnitUpdate = false;
                    workDone = true;

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Total rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 8/14: Total energy skipped (no update needed)");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::STEP_STATUS;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_STATUS:
                if (mNeedStatusUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 9/14: Rendering status");
                    uint32_t renderStart = millis();
                    #endif

                    uint16_t clearX = static_cast<uint16_t>(mStatusRegion.x + mSymbolX + 35);
                    uint16_t clearW = static_cast<uint16_t>(mStatusRegion.width - mSymbolX - 35);
                    _display->setPartialWindow(clearX, mStatusRegion.y, clearW, mStatusRegion.height);
                    _display->firstPage();
                    renderStatus();
                    if (_display->nextPage()) {
                        resetBusyStats579();
                        return;
                    }
                    resetBusyStats579();
                    mNeedStatusUpdate = false;
                    workDone = true;

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Status rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 9/14: Status skipped (no update needed)");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::STEP_HOURLY;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_HOURLY:
                if (mNeedHourlyUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 10/14: Rendering hourly chart");
                    uint32_t renderStart = millis();
                    #endif

                    _display->setPartialWindow(mHourlyRegion.x, mHourlyRegion.y, mHourlyRegion.width, mHourlyRegion.height);
                    _display->firstPage();
                    renderHourlyChart();
                    if (_display->nextPage()) {
                        resetBusyStats579();
                        return;
                    }
                    resetBusyStats579();
                    mNeedHourlyUpdate = false;
                    workDone = true;

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Hourly chart rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 10/14: Hourly chart skipped (no update needed or landscape mode)");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::STEP_FOREC1;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_FOREC1:
                if (mNeedForec1Update) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 11/14: Rendering Forecast Wh/h");
                    uint32_t renderStart = millis();
                    #endif

                    _display->setPartialWindow(mForec1Region.x, mForec1Region.y,
                                               mForec1Region.width, mForec1Region.height);
                    _display->firstPage();
                    renderForecastPowerChart();
                    if (_display->nextPage()) {
                        resetBusyStats579();
                        return;
                    }
                    resetBusyStats579();
                    mNeedForec1Update = false;
                    workDone = true;

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Forecast1 rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 11/14: Forecast1 skipped");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::STEP_FOREC2;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_FOREC2:
                if (mNeedForec2Update) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 12/14: Rendering Forecast Wh Total");
                    uint32_t renderStart = millis();
                    #endif

                    _display->setPartialWindow(mForec2Region.x, mForec2Region.y,
                                               mForec2Region.width, mForec2Region.height);
                    _display->firstPage();
                    renderForecastCumulativeChart();
                    if (_display->nextPage()) {
                        resetBusyStats579();
                        return;
                    }
                    resetBusyStats579();
                    mNeedForec2Update = false;
                    workDone = true;

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Forecast2 rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 12/14: Forecast2 skipped");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::STEP_EXTRA;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_EXTRA:
                if (mNeedExtraUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 13/14: Rendering extra info");
                    uint32_t renderStart = millis();
                    #endif

                    _display->setPartialWindow(mExtraRegion.x, mExtraRegion.y, mExtraRegion.width, mExtraRegion.height);
                    _display->firstPage();
                    renderNormalExtraInfo();
                    if (_display->nextPage()) {
                        resetBusyStats579();
                        return;
                    }
                    resetBusyStats579();
                    mNeedExtraUpdate = false;
                    workDone = true;

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Extra info rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 13/14: Extra info skipped (no update needed or landscape mode)");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::STEP_FOOTER;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_FOOTER:
                if (mNeedFooterUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 14/14: Rendering footer");
                    uint32_t renderStart = millis();
                    #endif

                    _display->setPartialWindow(mFooterRegion.x, mFooterRegion.y, mFooterRegion.width, mFooterRegion.height);
                    _display->firstPage();
                    renderFooter();
                    if (_display->nextPage()) {
                        resetBusyStats579();
                        return;
                    }
                    resetBusyStats579();
                    mNeedFooterUpdate = false;
                    workDone = true;

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Footer rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 14/14: Footer skipped (no update needed)");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::POWER_OFF;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::POWER_OFF:
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                Log.info(DebugPrint::Function::Display, "ePaper: → Display power off - sequence complete");
                #endif
                printBusyStatistics();
                mAsyncStep = AsyncDisplayStep::COMPLETE;
                lastStepTime = currentTime;
                workDone = true;  // Stoppen !
                break;

            case AsyncDisplayStep::COMPLETE:
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                Log.info(DebugPrint::Function::Display, "ePaper: Update sequence finished - system idle");
                #endif
                resetAsyncState();
                workDone = true;  // Fertig !
                break;

            default:
                workDone = true;  // Sicherheit
                break;
        }
    }

    vTaskDelay(pdMS_TO_TICKS(10));
}

bool DisplayEPaper579::isAsyncUpdateActive() const {
    return mAsyncUpdateRequested && (mAsyncStep != AsyncDisplayStep::IDLE);
}

void DisplayEPaper579::renderHourlyChart() {
    const int8_t offset = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? -3 : 6;
    const uint16_t chartX = static_cast<uint16_t>(mHourlyRegion.x + mSymbolX + offset);
    const uint16_t chartY = static_cast<uint16_t>(mHourlyRegion.y + 28);
    const uint16_t chartWidth = static_cast<uint16_t>(mHourlyRegion.width - 2 * mSymbolX + 8);
    const uint16_t chartHeight = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 82 : 96;
    const uint16_t barSpacing = 2;
    const uint16_t barWidth = static_cast<uint16_t>(chartWidth / 24 - barSpacing);

    float scale = static_cast<float>(chartHeight - 2) / mHourlyChart.maxValue;

    time_t localTime = gTimezone.toLocal(Timer.getTimestamp());
    struct tm* timeinfo = localtime(&localTime);
    uint8_t currentHour = static_cast<uint8_t>(timeinfo->tm_hour);

    for (uint8_t hour = 0; hour < 24; hour++) {
        uint16_t barX = static_cast<uint16_t>(chartX + hour * (barWidth + barSpacing));
        uint16_t baseBarY = static_cast<uint16_t>(chartY + chartHeight - 1);
        _display->drawRect(barX, baseBarY, barWidth, 1, GxEPD_BLACK);

        float prevValue = mHourlyChart.previousHourlyValues[hour];
        if (prevValue > 0) {
            uint16_t prevHeight = static_cast<uint16_t>(prevValue * scale);
            if (prevHeight > chartHeight - 2) prevHeight = chartHeight - 2;
            if (prevHeight < 1) prevHeight = 1;
            uint16_t prevBarY = static_cast<uint16_t>(chartY + chartHeight - prevHeight);
            _display->drawRect(barX, prevBarY, barWidth, prevHeight, GxEPD_BLACK);
        }

        float currentValue = mHourlyChart.currentHourlyValues[hour];
        if (currentValue > 0) {
            uint16_t currentHeight = static_cast<uint16_t>(currentValue * scale);
            if (currentHeight > chartHeight - 2) currentHeight = chartHeight - 2;
            if (currentHeight < 1) currentHeight = 1;
            uint16_t currentBarY = static_cast<uint16_t>(chartY + chartHeight - currentHeight);

            if (prevValue > 0) {
                uint16_t prevHeight = static_cast<uint16_t>(prevValue * scale);
                if (prevHeight > chartHeight - 2) prevHeight = chartHeight - 2;
                if (prevHeight < 1) prevHeight = 1;
                uint16_t prevBarY = static_cast<uint16_t>(chartY + chartHeight - prevHeight);

                _display->drawRect(barX, prevBarY, barWidth, prevHeight, GxEPD_BLACK);
                _display->fillRect(static_cast<int16_t>(barX + 1), static_cast<int16_t>(prevBarY + 1),
                                   static_cast<int16_t>(barWidth - 2), static_cast<int16_t>(prevHeight - 2), GxEPD_WHITE);
                _display->fillRect(barX, currentBarY, barWidth, currentHeight, GxEPD_BLACK);
            } else {
                _display->fillRect(barX, currentBarY, barWidth, currentHeight, GxEPD_BLACK);
            }
        } else if (prevValue > 0) {
            uint16_t prevHeight = static_cast<uint16_t>(prevValue * scale);
            if (prevHeight > chartHeight - 2) prevHeight = chartHeight - 2;
            if (prevHeight < 1) prevHeight = 1;
            uint16_t prevBarY = static_cast<uint16_t>(chartY + chartHeight - prevHeight);
            _display->drawRect(barX, prevBarY, barWidth, prevHeight, GxEPD_BLACK);
        }

        if (hour == currentHour) {
            _display->fillTriangle(static_cast<int16_t>(barX + 1), static_cast<int16_t>(chartY + chartHeight + 5),
                                   static_cast<int16_t>(barX + 7), static_cast<int16_t>(chartY + chartHeight + 5),
                                   static_cast<int16_t>(barX + 4), static_cast<int16_t>(chartY + chartHeight + 2), GxEPD_BLACK);
        }
    }

    _display->setFont(NULL);
    _display->setTextSize(1);
    _display->setTextColor(GxEPD_BLACK);

    for (uint8_t hour = 0; hour < 24; hour++) {
        uint16_t barX = static_cast<uint16_t>(chartX + hour * (barWidth + barSpacing));
        float value = mHourlyChart.currentHourlyValues[hour];
        float prevValue = mHourlyChart.previousHourlyValues[hour];

        if (value > 0 || prevValue > 0) {
            char valueText[5];
            snprintf(valueText, sizeof(valueText), "%4.0f", value > 0 ? value : prevValue);

            uint8_t oldRotation = _display->getRotation();
            _display->setRotation(static_cast<int8_t>(((oldRotation + 3) % 4)));
            uint16_t displayWidth = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 792 : 272;
            int16_t rotatedX = static_cast<int16_t>(displayWidth - chartY);
            int16_t rotatedY = static_cast<int16_t>(barX + 1);
            _display->setCursor(rotatedX, rotatedY);
            _display->print(valueText);
            _display->setRotation(oldRotation);
        }
    }
}

void DisplayEPaper579::updateHourlyData(float currentYieldDay) {
    #ifdef PLUGIN_MEMORY_DEBUG
    static bool firstCall = true;
    if (firstCall) {
        Log.info(DebugPrint::Function::Display, "ePaper: === FIRST updateHourlyData() call ===");
        Log.info(DebugPrint::Function::Display, "ePaper: BEFORE: isInitialized = %s", mHourlyChart.isInitialized ? "true" : "false");
        Log.info(DebugPrint::Function::Display, "ePaper: BEFORE: currentHour = %d", mHourlyChart.currentHour);
        Log.info(DebugPrint::Function::Display, "ePaper: BEFORE: maxValue = %.2f", mHourlyChart.maxValue);
        firstCall = false;
    }
    #endif

    time_t now = Timer.getTimestamp();
    if (now < 946684800) return;

    time_t localTime = gTimezone.toLocal(Timer.getTimestamp());
    struct tm* timeinfo = localtime(&localTime);
    uint8_t currentHour = static_cast<uint8_t>(timeinfo->tm_hour);

    if (!mHourlyChart.isInitialized) {
        mHourlyChart.lastYieldDay = currentYieldDay;
        mHourlyChart.currentHour = currentHour;
        mHourlyChart.isInitialized = true;
        saveChartsToRTC();  // Nur beim ersten Mal speichern
        return;
    }

    bool dataChanged = false;  // NEU: Flag für Änderungen

    // Stunde geändert?
    if (currentHour != mHourlyChart.currentHour) {
        mHourlyChart.currentHour = currentHour;
        mNeedHourlyUpdate = true;
        dataChanged = true;
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: HourlyChart: Hour changed to %d - triggering chart update", currentHour);
        #endif
    }

    float hourlyDiff = currentYieldDay - mHourlyChart.lastYieldDay;

    if (hourlyDiff > 0 && hourlyDiff < 10000) {
        mHourlyChart.currentHourlyValues[currentHour] += hourlyDiff;
        dataChanged = true;  // Daten haben sich geändert

        float maxFound = 0;
        for (int i = 0; i < 24; i++) {
            if (mHourlyChart.currentHourlyValues[i] > maxFound) {
                maxFound = mHourlyChart.currentHourlyValues[i];
            }
            if (mHourlyChart.previousHourlyValues[i] > maxFound) {
                maxFound = mHourlyChart.previousHourlyValues[i];
            }
        }

        if (maxFound > 0 && maxFound != mHourlyChart.maxValue) {
            mHourlyChart.maxValue = maxFound;
            dataChanged = true;
        }
    }

    mHourlyChart.lastYieldDay = currentYieldDay;
    checkMidnightReset();

    // NUR speichern wenn sich was geändert hat!
    if (dataChanged) {
        saveChartsToRTC();
        #ifdef PLUGIN_MEMORY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: Chart data saved to RTC (updateHourlyData() - data changed)");
        #endif
    }
}

void DisplayEPaper579::checkMidnightReset() {
    time_t localTime = gTimezone.toLocal(Timer.getTimestamp());
    struct tm* timeinfo = localtime(&localTime);
    bool isAfterMidnight = (timeinfo->tm_hour == 0 && timeinfo->tm_min <= 2);
    static bool midnightResetDone = false;

    if (isAfterMidnight && !midnightResetDone) {
        static uint32_t midnightDetectedTime = 0;
        if (midnightDetectedTime == 0) {
            midnightDetectedTime = millis();
        } else if (millis() - midnightDetectedTime > 60000) {
            for (int i = 0; i < 24; i++) {
                mHourlyChart.previousHourlyValues[i] = mHourlyChart.currentHourlyValues[i];
                mHourlyChart.currentHourlyValues[i] = 0.0f;
            }
            mHourlyChart.lastYieldDay = 0.0f;
            midnightResetDone = true;
            midnightDetectedTime = 0;
            mExtraInfoChanged = true;
        }
    } else if (!isAfterMidnight) {
        midnightResetDone = false;
    }
}

void DisplayEPaper579::updateExtraInfoFromApp() {
    if (!mApp) {
        mExtraInfo.hasExtraData = false;
        return;
    }

    mExtraInfo.weeklyYield = 0; //mApp->getWeeklyEnergy();
    mExtraInfo.monthlyYield = 0; //mApp->getMonthlyEnergy();
    mExtraInfo.yearlyYield = 0; //mApp->getYearlyEnergy();
    mExtraInfo.hasExtraData = 0; //mApp->isEnergyStatsInitialized();

    static float lastWeekly = -1;
    static float lastMonthly = -1;
    static float lastYearly = -1;

    if (lastWeekly != mExtraInfo.weeklyYield || lastMonthly != mExtraInfo.monthlyYield ||
        lastYearly != mExtraInfo.yearlyYield) {
        mExtraInfoChanged = true;
        lastWeekly = mExtraInfo.weeklyYield;
        lastMonthly = mExtraInfo.monthlyYield;
        lastYearly = mExtraInfo.yearlyYield;
    }
}

void DisplayEPaper579::setExtraInfo(float weekly, float monthly, float yearly, int8_t wifiSignal) {
    mExtraInfo.weeklyYield = weekly;
    mExtraInfo.monthlyYield = monthly;
    mExtraInfo.yearlyYield = yearly;
    mExtraInfo.wifiSignal = wifiSignal;
    mExtraInfo.hasExtraData = true;
    mExtraInfoChanged = true;
}

bool DisplayEPaper579::hasValueChanged(float newValue, float& cachedValue, float threshold) {
    if (cachedValue < 0) {
        cachedValue = newValue;
        return true;
    }
    return (fabs(newValue - cachedValue) >= threshold);
}

bool DisplayEPaper579::hasStringChanged(const String& newValue, String& cachedValue) {
    if (cachedValue.length() == 0) {
        cachedValue = newValue;
        return true;
    }
    return (newValue != cachedValue);
}

void DisplayEPaper579::formatPowerText(float power, char* buffer, size_t bufferSize) {
    if (power >= 10000) {
        snprintf(buffer, bufferSize, "%.1f kW", power / 1000.0f);
    } else {
        snprintf(buffer, bufferSize, "%.0f W", power);
    }
}

void DisplayEPaper579::formatEnergyText(float energy, char* buffer, size_t bufferSize, bool& useKilo) {
    useKilo = (energy >= 10000);
    if (useKilo) {
        snprintf(buffer, bufferSize, "%.1f", energy / 1000.0f);
    } else {
        snprintf(buffer, bufferSize, "%.0f", energy);
    }
}

void DisplayEPaper579::resetAsyncState() {
    mAsyncStep = AsyncDisplayStep::IDLE;
    mAsyncUpdateRequested = false;
    _changed = false;
    mNeedHeaderUpdate = false;
    mNeedSymbolsUpdate = false;
    mNeedPowerUpdate = false;
    mNeedDailyUpdate = false;
    mNeedDailyUnitUpdate = false;
    mNeedTotalUpdate = false;
    mNeedTotalUnitUpdate = false;
    mNeedStatusUpdate = false;
    mNeedHourlyUpdate = false;
    mNeedExtraUpdate = false;
    mNeedFooterUpdate = false;
    mNeedWifiUpdate = false;
    mNeedRadioUpdate = false;
    mNeedMqttUpdate = false;
    mNeedForec1Update = false;
    mNeedForec2Update = false;
}

void DisplayEPaper579::printBusyStatistics() const {
    #ifdef ENABLE_PLUGIN_DISPLAY_STATS
    if (mTotalDisplayUpdates > 0) {
        uint32_t avgDuration = mTotalBusyTime / mTotalDisplayUpdates;
        Log.info(DebugPrint::Function::Display, "ePaper: ============ Performance Statistics ============");
        Log.info(DebugPrint::Function::Display, "ePaper: Total Updates: %lu", mTotalDisplayUpdates);
        Log.info(DebugPrint::Function::Display, "ePaper: Total Time: %lu.%02lus", mTotalBusyTime / 1000, (mTotalBusyTime % 1000) / 10);
        Log.info(DebugPrint::Function::Display, "ePaper: Avg: %lums | Min: %lums | Max: %lums", avgDuration, mMinBusyTime, mMaxBusyTime);
        Log.info(DebugPrint::Function::Display, "ePaper: ==============================================");
    }
    #endif
}

void DisplayEPaper579::printUpdateStatistics() const {
    if (mUpdateStats.totalRequests == 0) return;

    #ifdef DISPLAY_UPDATE_STATS
    Log.info(DebugPrint::Function::Display, "========== ePaper Update Statistics (nach %lu Requests) ==========",
              mUpdateStats.totalRequests);

    auto printStat = [this](const char* name, uint32_t count) {
        float percent = (float)count / (float)mUpdateStats.totalRequests * 100.0f;
        Log.info(DebugPrint::Function::Display, "ePaper:   %-12s: %6lu updates (%5.1f%%)", name, count, percent);
    };

    printStat("Header", mUpdateStats.headerUpdates);
    printStat("Symbols", mUpdateStats.symbolsUpdates);
    printStat("MQTT", mUpdateStats.mqttUpdates);
    printStat("WiFi", mUpdateStats.wifiUpdates);
    printStat("Radio", mUpdateStats.radioUpdates);
    printStat("Power", mUpdateStats.powerUpdates);
    printStat("Daily", mUpdateStats.dailyUpdates);
    printStat("Total", mUpdateStats.totalUpdates);
    printStat("Status", mUpdateStats.statusUpdates);
    printStat("Hourly", mUpdateStats.hourlyUpdates);
    printStat("Forecast1", mUpdateStats.forec1Updates);
    printStat("Forecast2", mUpdateStats.forec2Updates);
    printStat("Extra", mUpdateStats.extraUpdates);
    printStat("Footer", mUpdateStats.footerUpdates);

    Log.info(DebugPrint::Function::Display, "ePaper: ==================================================================");
    #endif
}

void DisplayEPaper579::initializeForecastChart() {
    for (int i = 0; i < 24; i++) {
        mForecastChart.forecastWattsPerHour[i] = 0.0f;
        mForecastChart.actualWattsPerHour[i] = 0.0f;
        mForecastChart.forecastCumulativeWh[i] = 0.0f;
        mForecastChart.actualCumulativeWh[i] = 0.0f;
    }
    mForecastChart.maxWattsPerHour = 500.0f;  // Startwert
    mForecastChart.maxCumulativeWh = 2500.0f; // Startwert
    mForecastChart.isInitialized = false;
    mForecastChart.lastApiUpdate = 0;

    // NEU: Aktuelle Stunde setzen (statt hardcoded 0)
    time_t now = Timer.getTimestamp();
    if (now >= 946684800) {  // NTP synced?
        time_t localTime = gTimezone.toLocal(now);
        struct tm* timeinfo = localtime(&localTime);
        mForecastChart.currentHour = static_cast<uint8_t>(timeinfo->tm_hour);
    } else {
        mForecastChart.currentHour = 0;  // Fallback wenn NTP noch nicht synced
    }

    // API-URL setzen
    mForecastChart.apiUrl = FORECAST_API_URL;

//    TEMPORÄR: Testdaten generieren
//    generateTestForecastData();
}

// Testdaten generieren (später durch API ersetzen)
void DisplayEPaper579::generateTestForecastData() {
    // Simuliere eine typische Sonnenkurve für den Forecast
    // Sonnenaufgang ~7:00, Peak ~13:00, Sonnenuntergang ~19:00
    float sunCurve[24] = {
        0,   0,   0,   0,   0,   0,   0,    // 0-6 Uhr: Nacht (7 Werte)
        10,  40,  85,  130, 180, 260, 340,  // 7-13 Uhr: Anstieg (7 Werte)
        410, 430, 380, 250, 80,  20,        // 14-19 Uhr: Abstieg (6 Werte)
        0,   0,   0,   0                     // 20-23 Uhr: Nacht (4 Werte)
    };  // Gesamt: 24 Werte

    // Forecast Wh/h setzen
    for (int i = 0; i < 24; i++) {
        mForecastChart.forecastWattsPerHour[i] = sunCurve[i];
    }

    // Forecast kumulativ berechnen
    float cumulative = 0;
    for (int i = 0; i < 24; i++) {
        cumulative += sunCurve[i];
        mForecastChart.forecastCumulativeWh[i] = cumulative;
    }

    // Aktuelle Stunde bestimmen
    time_t localTime = gTimezone.toLocal(Timer.getTimestamp());
    struct tm* timeinfo = localtime(&localTime);
    mForecastChart.currentHour = static_cast<uint8_t>(timeinfo->tm_hour);

    // WICHTIG: Actual-Werte werden NICHT hier gesetzt,
    // sondern von updateForecastActualData() basierend auf mHourlyChart
    for (int i = 0; i < 24; i++) {
        mForecastChart.actualWattsPerHour[i] = 0;
        mForecastChart.actualCumulativeWh[i] = 0;
    }

    // Max-Werte für Skalierung
    mForecastChart.maxWattsPerHour = 500.0f;
    mForecastChart.maxCumulativeWh = 2500.0f;
    mForecastChart.isInitialized = true;
    mForecastChart.lastApiUpdate = millis();

    #ifdef PLUGIN_FORECAST_DEBUG
    Log.info(DebugPrint::Function::Display, "ePaper: Forecast: Test data generated - Current hour: %d", mForecastChart.currentHour);
    #endif
}

// Neue Funktion: Forecast von API holen
bool DisplayEPaper579::fetchForecastData() {
    if (!mPendingNetworkConnected) {
        #ifdef PLUGIN_FORECAST_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: Forecast: No network");
        #endif
        return false;
    }

    HTTPClient http;
    http.begin(mForecastChart.apiUrl);
    http.setTimeout(10000);

    int httpCode = http.GET();

    if (httpCode == HTTP_CODE_OK) {
        String payload = http.getString();
        http.end();

        #ifdef PLUGIN_FORECAST_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: Forecast: API OK (%d bytes)", payload.length());
        #endif

        parseForecastJson(payload);
        return true;
    } else {
        #ifdef PLUGIN_FORECAST_DEBUG
        Log.error(DebugPrint::Function::Display, "ePaper: Forecast: API failed: %d", httpCode);
        #endif
        http.end();
        return false;
    }
}

// JSON parsen
void DisplayEPaper579::parseForecastJson(const String& json) {
    size_t capacity = json.length() * 1.5;
    if (capacity < ESP.getMaxAllocHeap()) {
        #ifdef PLUGIN_FORECAST_DEBUG
        Log.error(DebugPrint::Function::Display, "ePaper: Forecast: JSON too large to parse (%u bytes)", capacity);
        #endif
        return;
    }

    DynamicJsonDocument doc(capacity);
    DeserializationError error = deserializeJson(doc, json);
    if (error) {
        #ifdef PLUGIN_FORECAST_DEBUG
        Log.error(DebugPrint::Function::Display, "ePaper: Forecast: JSON error: %s", error.c_str());
        #endif
        return;
    }

    // Arrays zurücksetzen
    for (int i = 0; i < 24; i++) {
        mForecastChart.forecastWattsPerHour[i] = 0;
        mForecastChart.forecastCumulativeWh[i] = 0;
    }

    JsonObject wattHoursPeriod = doc["result"]["watt_hours_period"];
    JsonObject wattHours = doc["result"]["watt_hours"];

    // Watt_hours_perid parsen
    for (JsonPair kv : wattHoursPeriod) {
        const char* timestamp = kv.key().c_str();
        float value = kv.value().as<float>();

        // Stunde extrahieren: "2025-10-14 08:00:00"
        int hour = 0;
        if (sscanf(timestamp, "%*d-%*d-%*d %d:", &hour) == 1) {
            if (hour >= 0 && hour < 24) {
                mForecastChart.forecastWattsPerHour[hour] = value;
            }
        }
    }

    // Watt_hours parsen
    for (JsonPair kv : wattHours) {
        const char* timestamp = kv.key().c_str();
        float value = kv.value().as<float>();

        int hour = 0;
        if (sscanf(timestamp, "%*d-%*d-%*d %d:", &hour) == 1) {
            if (hour >= 0 && hour < 24) {
                mForecastChart.forecastCumulativeWh[hour] = value;
            }
        }
    }

    // Max-Werte berechnen
    mForecastChart.maxWattsPerHour = 0;
    mForecastChart.maxCumulativeWh = 0;
    for (int i = 0; i < 24; i++) {
        if (mForecastChart.forecastWattsPerHour[i] > mForecastChart.maxWattsPerHour) {
            mForecastChart.maxWattsPerHour = mForecastChart.forecastWattsPerHour[i];
        }
        if (mForecastChart.forecastCumulativeWh[i] > mForecastChart.maxCumulativeWh) {
            mForecastChart.maxCumulativeWh = mForecastChart.forecastCumulativeWh[i];
        }
    }

    mForecastChart.lastApiUpdate = millis();
    mForecastChart.isInitialized = true;

    saveChartsToRTC();  // Charts-Daten in den RTC-Memory speichern
    #ifdef PLUGIN_MEMORY_DEBUG
    Log.info(DebugPrint::Function::Display, "ePaper: parseForecastJson() - Chart data saved to RTC memory");
    #endif

    #ifdef PLUGIN_FORECAST_DEBUG
    Log.info(DebugPrint::Function::Display, "ePaper: Forecast: Parsed - Max Wh/h: %.0f, Max Wh: %.0f",
              mForecastChart.maxWattsPerHour, mForecastChart.maxCumulativeWh);
    #endif
}

// Render Forecast Power Chart (Wh/h) - Forec1
void DisplayEPaper579::renderForecastPowerChart() {
    if (!mForecastChart.isInitialized) return;

    const int8_t offset = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? -3 : 8;
    const uint16_t chartX = static_cast<uint16_t>(mForec1Region.x + mSymbolX + offset);
    const uint16_t chartY = static_cast<uint16_t>(mForec1Region.y + 28);
    const uint16_t chartWidth = static_cast<uint16_t>(mForec1Region.width - 2 * mSymbolX + 8);
    const uint16_t chartHeight = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 82 : 98;
    const uint16_t barSpacing = 2;
    const uint16_t barWidth = static_cast<uint16_t>(chartWidth / 24 - barSpacing);

    float scale = static_cast<float>(chartHeight - 2) / mForecastChart.maxWattsPerHour;

    // Balken zeichnen
    for (uint8_t hour = 0; hour < 24; hour++) {
        uint16_t barX = static_cast<uint16_t>(chartX + hour * (barWidth + barSpacing));
        uint16_t baseBarY = static_cast<uint16_t>(chartY + chartHeight - 1);
        _display->drawRect(barX, baseBarY, barWidth, 1, GxEPD_BLACK);

        // Forecast (ungefüllt)
        float forecastValue = mForecastChart.forecastWattsPerHour[hour];
        if (forecastValue > 0) {
            uint16_t forecastHeight = static_cast<uint16_t>(forecastValue * scale);
            if (forecastHeight > chartHeight - 2) forecastHeight = chartHeight - 2;
            if (forecastHeight < 1) forecastHeight = 1;
            uint16_t forecastBarY = static_cast<uint16_t>(chartY + chartHeight - forecastHeight);
            _display->drawRect(barX, forecastBarY, barWidth, forecastHeight, GxEPD_BLACK);
        }

        // Tatsächlicher Wert (gefüllt)
        float actualValue = mForecastChart.actualWattsPerHour[hour];
        if (actualValue > 0) {
            uint16_t actualHeight = static_cast<uint16_t>(actualValue * scale);
            if (actualHeight > chartHeight - 2) actualHeight = chartHeight - 2;
            if (actualHeight < 1) actualHeight = 1;
            uint16_t actualBarY = static_cast<uint16_t>(chartY + chartHeight - actualHeight);
            _display->fillRect(barX, actualBarY, barWidth, actualHeight, GxEPD_BLACK);
        }

        // Aktuelles Stunden-Dreieck
        if (hour == mForecastChart.currentHour) {
            _display->fillTriangle(
                static_cast<int16_t>(barX + 1), static_cast<int16_t>(chartY + chartHeight + 5),
                static_cast<int16_t>(barX + 7), static_cast<int16_t>(chartY + chartHeight + 5),
                static_cast<int16_t>(barX + 4), static_cast<int16_t>(chartY + chartHeight + 2),
                GxEPD_BLACK);
        }
    }

    // Werte über Balken (rotiert)
    _display->setFont(NULL);
    _display->setTextSize(1);
    _display->setTextColor(GxEPD_BLACK);

    for (uint8_t hour = 0; hour < 24; hour++) {
        uint16_t barX = static_cast<uint16_t>(chartX + hour * (barWidth + barSpacing));
        float value = mForecastChart.actualWattsPerHour[hour];
        float forecastValue = mForecastChart.forecastWattsPerHour[hour];

        if (value > 0 || forecastValue > 0) {
            char valueText[5];
            snprintf(valueText, sizeof(valueText), "%4.0f", forecastValue);

            uint8_t oldRotation = _display->getRotation();
            _display->setRotation(static_cast<int8_t>(((oldRotation + 3) % 4)));
            uint16_t displayWidth = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 792 : 272;
            int16_t rotatedX = static_cast<int16_t>(displayWidth - chartY);
            int16_t rotatedY = static_cast<int16_t>(barX + 1);
            _display->setCursor(rotatedX, rotatedY);
            _display->print(valueText);
            _display->setRotation(oldRotation);
        }
    }
}

// Render Forecast Cumulative Chart (Wh Total) - Forec2
void DisplayEPaper579::renderForecastCumulativeChart() {
    if (!mForecastChart.isInitialized) return;

    const int8_t offset = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? -3 : 8;
    const uint16_t chartX = static_cast<uint16_t>(mForec2Region.x + mSymbolX + offset);
    const uint16_t chartY = static_cast<uint16_t>(mForec2Region.y + 34);
    const uint16_t chartWidth = static_cast<uint16_t>(mForec2Region.width - 2 * mSymbolX + 8);
    const uint16_t chartHeight = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 76 : 92;
    const uint16_t barSpacing = 2;
    const uint16_t barWidth = static_cast<uint16_t>(chartWidth / 24 - barSpacing);

    float scale = static_cast<float>(chartHeight - 2) / mForecastChart.maxCumulativeWh;

    // Balken zeichnen
    for (uint8_t hour = 0; hour < 24; hour++) {
        uint16_t barX = static_cast<uint16_t>(chartX + hour * (barWidth + barSpacing));
        uint16_t baseBarY = static_cast<uint16_t>(chartY + chartHeight - 1);
        _display->drawRect(barX, baseBarY, barWidth, 1, GxEPD_BLACK);

        // Forecast kumulativ (ungefüllt)
        float forecastValue = mForecastChart.forecastCumulativeWh[hour];
        if (forecastValue > 0) {
            uint16_t forecastHeight = static_cast<uint16_t>(forecastValue * scale);
            if (forecastHeight > chartHeight - 2) forecastHeight = chartHeight - 2;
            if (forecastHeight < 1) forecastHeight = 1;
            uint16_t forecastBarY = static_cast<uint16_t>(chartY + chartHeight - forecastHeight);
            _display->drawRect(barX, forecastBarY, barWidth, forecastHeight, GxEPD_BLACK);
        }

        // Tatsächlicher kumulativer Wert (gefüllt)
        float actualValue = mForecastChart.actualCumulativeWh[hour];
        if (actualValue > 0) {
            uint16_t actualHeight = static_cast<uint16_t>(actualValue * scale);
            if (actualHeight > chartHeight - 2) actualHeight = chartHeight - 2;
            if (actualHeight < 1) actualHeight = 1;
            uint16_t actualBarY = static_cast<uint16_t>(chartY + chartHeight - actualHeight);
            _display->fillRect(barX, actualBarY, barWidth, actualHeight, GxEPD_BLACK);
        }

        // Aktuelles Stunden-Dreieck
        if (hour == mForecastChart.currentHour) {
            _display->fillTriangle(
                static_cast<int16_t>(barX + 1), static_cast<int16_t>(chartY + chartHeight + 5),
                static_cast<int16_t>(barX + 7), static_cast<int16_t>(chartY + chartHeight + 5),
                static_cast<int16_t>(barX + 4), static_cast<int16_t>(chartY + chartHeight + 2),
                GxEPD_BLACK);
        }
    }

    // Werte über Balken (rotiert)
    _display->setFont(NULL);
    _display->setTextSize(1);
    _display->setTextColor(GxEPD_BLACK);

    for (uint8_t hour = 0; hour < 24; hour++) {
        uint16_t barX = static_cast<uint16_t>(chartX + hour * (barWidth + barSpacing));
        float value = mForecastChart.actualCumulativeWh[hour];
        float forecastValue = mForecastChart.forecastCumulativeWh[hour];

        if (value > 0 || forecastValue > 0) {
            char valueText[6];
            snprintf(valueText, sizeof(valueText), "%5.0f", forecastValue);

            uint8_t oldRotation = _display->getRotation();
            _display->setRotation(static_cast<int8_t>(((oldRotation + 3) % 4)));
            uint16_t displayWidth = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 792 : 272;
            int16_t rotatedX = static_cast<int16_t>(displayWidth - chartY);
            int16_t rotatedY = static_cast<int16_t>(barX + 1);
            _display->setCursor(rotatedX, rotatedY);
            _display->print(valueText);
            _display->setRotation(oldRotation);
        }
    }
}

// NEU: Forecast mit tatsächlichen Werten aus HourlyChart aktualisieren
void DisplayEPaper579::updateForecastActualData() {
    if (!mForecastChart.isInitialized || !mHourlyChart.isInitialized) return;

    // Aktuelle Stunde aktualisieren (WICHTIG!)
    time_t localTime = gTimezone.toLocal(Timer.getTimestamp());
    struct tm* timeinfo = localtime(&localTime);
    uint8_t newHour = static_cast<uint8_t>(timeinfo->tm_hour);

    // Wenn sich die Stunde geändert hat, Forecast-Update triggern
    if (newHour != mForecastChart.currentHour) {
        mForecastChart.currentHour = newHour;
        mForecastChart.lastApiUpdate = millis(); // Trigger update
        #ifdef PLUGIN_FORECAST_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: Forecast: Hour changed to %d - triggering update", newHour);
        #endif
    } else {
        mForecastChart.currentHour = newHour;
    }

    // Actual Wh/h aus HourlyChart übernehmen
    float cumulative = 0;
    for (int i = 0; i < 24; i++) {
        mForecastChart.actualWattsPerHour[i] = mHourlyChart.currentHourlyValues[i];
        cumulative += mForecastChart.actualWattsPerHour[i];
        mForecastChart.actualCumulativeWh[i] = cumulative;
    }

    #ifdef PLUGIN_FORECAST_DEBUG
    Log.info(DebugPrint::Function::Display, "ePaper: Forecast: Updated actual values from HourlyChart - Current hour: %d",
              mForecastChart.currentHour);
    #endif
}

// Neue Funktion: Forecast Update Ticker
void DisplayEPaper579::tickForecastUpdate() {
    // Nur wenn Netzwerk da ist
    if (!mPendingNetworkConnected) return;

    // Noch nicht initialisiert? Nicht hier abfragen, das macht LOGO_TRANSITION
    static bool initialFetchDone = false;
    if (!initialFetchDone && !mForecastChart.isInitialized) return;
    initialFetchDone = true;

    // Noch nicht Zeit?
    if (millis() < mForecastNextUpdate) return;

    // API-Call durchführen
    bool success = fetchForecastData();

    if (success) {
        // Erfolg: Nächster regulärer Update in ~15 Minuten
        // Berechne nächste :01, :16, :31, :46 Minute
        time_t now = Timer.getTimestamp();
        if (now < 946684800) {
            // NTP noch nicht synced, versuche in 1 Minute nochmal
            mForecastNextUpdate = millis() + 60000;
            return;
        }

        time_t localTime = gTimezone.toLocal(now);
        struct tm* timeinfo = localtime(&localTime);

        // Aktuelle Minute
        int currentMinute = timeinfo->tm_min;

        // Nächste Ziel-Minute (01, 16, 31, 46)
        int nextTargetMinute;
        if (currentMinute < 1) nextTargetMinute = 1;
        else if (currentMinute < 16) nextTargetMinute = 16;
        else if (currentMinute < 31) nextTargetMinute = 31;
        else if (currentMinute < 46) nextTargetMinute = 46;
        else nextTargetMinute = 1;  // Nächste Stunde

        // Berechne Differenz in Minuten
        int minutesUntilNext;
        if (nextTargetMinute > currentMinute) {
            minutesUntilNext = nextTargetMinute - currentMinute;
        } else {
            minutesUntilNext = (60 - currentMinute) + nextTargetMinute;
        }

        mForecastNextUpdate = millis() + (minutesUntilNext * 60000);
        mForecastRetryMode = false;

        #ifdef PLUGIN_FORECAST_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: Forecast: Update successful, next in %d minutes", minutesUntilNext);
        #endif
    } else {
        // Fehler: Retry in 5 Minuten
        mForecastNextUpdate = millis() + 300000;  // 5 Minuten
        mForecastRetryMode = true;

        #ifdef PLUGIN_FORECAST_DEBUG
        Log.warn(DebugPrint::Function::Display, "ePaper: Forecast: Update failed, retry in 5 minutes");
        #endif
    }
}

// ============================================================================
// RTC MEMORY MANAGEMENT
// ============================================================================

void DisplayEPaper579::loadChartsFromRTC() {
    // HourlyChart von RTC laden
    for (int i = 0; i < 24; i++) {
        mHourlyChart.currentHourlyValues[i] = rtc_hourlyCurrentValues[i];
        mHourlyChart.previousHourlyValues[i] = rtc_hourlyPreviousValues[i];
    }
    mHourlyChart.maxValue = rtc_hourlyMaxValue;
    mHourlyChart.lastYieldDay = rtc_hourlyLastYieldDay;
    mHourlyChart.currentHour = rtc_hourlyCurrentHour;
    mHourlyChart.isInitialized = rtc_hourlyInitialized;
    mHourlyChart.lastMidnightCheck = 0;  // Runtime-Variable, nicht persistent

    // ForecastChart von RTC laden
    for (int i = 0; i < 24; i++) {
        mForecastChart.forecastWattsPerHour[i] = rtc_forecastWattsPerHour[i];
        mForecastChart.actualWattsPerHour[i] = rtc_actualWattsPerHour[i];
        mForecastChart.forecastCumulativeWh[i] = rtc_forecastCumulativeWh[i];
        mForecastChart.actualCumulativeWh[i] = rtc_actualCumulativeWh[i];
    }
    mForecastChart.maxWattsPerHour = rtc_forecastMaxWattsPerHour;
    mForecastChart.maxCumulativeWh = rtc_forecastMaxCumulativeWh;

    // NEU: Aktuelle Stunde IMMER aktualisieren (könnte sich seit letztem Boot geändert haben)
    time_t now = Timer.getTimestamp();
    if (now >= 946684800) {  // NTP synced?
        time_t localTime = gTimezone.toLocal(now);
        struct tm* timeinfo = localtime(&localTime);
        mForecastChart.currentHour = static_cast<uint8_t>(timeinfo->tm_hour);
    } else {
        mForecastChart.currentHour = rtc_forecastCurrentHour;  // Fallback: RTC-Wert
    }

    mForecastChart.isInitialized = rtc_forecastInitialized;
    mForecastChart.lastApiUpdate = rtc_forecastLastApiUpdate;
    mForecastChart.apiUrl = FORECAST_API_URL;
}

void DisplayEPaper579::saveChartsToRTC() {
    // HourlyChart in RTC speichern
    for (int i = 0; i < 24; i++) {
        rtc_hourlyCurrentValues[i] = mHourlyChart.currentHourlyValues[i];
        rtc_hourlyPreviousValues[i] = mHourlyChart.previousHourlyValues[i];
    }
    rtc_hourlyMaxValue = mHourlyChart.maxValue;
    rtc_hourlyLastYieldDay = mHourlyChart.lastYieldDay;
    rtc_hourlyCurrentHour = mHourlyChart.currentHour;
    rtc_hourlyInitialized = mHourlyChart.isInitialized;

    // ForecastChart in RTC speichern
    for (int i = 0; i < 24; i++) {
        rtc_forecastWattsPerHour[i] = mForecastChart.forecastWattsPerHour[i];
        rtc_actualWattsPerHour[i] = mForecastChart.actualWattsPerHour[i];
        rtc_forecastCumulativeWh[i] = mForecastChart.forecastCumulativeWh[i];
        rtc_actualCumulativeWh[i] = mForecastChart.actualCumulativeWh[i];
    }
    rtc_forecastMaxWattsPerHour = mForecastChart.maxWattsPerHour;
    rtc_forecastMaxCumulativeWh = mForecastChart.maxCumulativeWh;
    rtc_forecastCurrentHour = mForecastChart.currentHour;
    rtc_forecastInitialized = mForecastChart.isInitialized;
    rtc_forecastLastApiUpdate = mForecastChart.lastApiUpdate;

    rtc_dataValid = true;  // Markiere Daten als gültig
}

#endif  // ESP32

#endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_579*/