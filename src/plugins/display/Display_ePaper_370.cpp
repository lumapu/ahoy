//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_DISPLAY)

#if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_370)

#include "Display_ePaper_370.h"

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

#if defined(ESP32) && defined(USE_HSPI_FOR_EPD)
#if !defined(SPI_HAL)
SPIClass hspi(HSPI);
#endif
#endif

// LANDSCAPE (480x280)
const DisplayEPaper370::DisplayRegion DisplayEPaper370::HEADER_REGION_LANDSCAPE = {0, 0, 480, 30};
const DisplayEPaper370::DisplayRegion DisplayEPaper370::MQTT_REGION_LANDSCAPE  = {0, 35, 60, 70};
const DisplayEPaper370::DisplayRegion DisplayEPaper370::POWER_REGION_LANDSCAPE = {60, 35, 360, 70};
const DisplayEPaper370::DisplayRegion DisplayEPaper370::WIFI_REGION_LANDSCAPE  = {420, 35, 60, 70};
const DisplayEPaper370::DisplayRegion DisplayEPaper370::DAILY_REGION_LANDSCAPE = {0, 105, 480, 50};
const DisplayEPaper370::DisplayRegion DisplayEPaper370::TOTAL_REGION_LANDSCAPE = {0, 155, 480, 50};
const DisplayEPaper370::DisplayRegion DisplayEPaper370::STATUS_REGION_LANDSCAPE= {0, 205, 480, 45};
const DisplayEPaper370::DisplayRegion DisplayEPaper370::FOOTER_REGION_LANDSCAPE= {0, 250, 480, 30};

// PORTRAIT (280x480)
const DisplayEPaper370::DisplayRegion DisplayEPaper370::HEADER_REGION_PORTRAIT = {0, 0, 280, 30};
const DisplayEPaper370::DisplayRegion DisplayEPaper370::POWER_REGION_PORTRAIT  = {0, 30, 280, 75};
// 3 Pixel Platz für schwarzer Balken
const DisplayEPaper370::DisplayRegion DisplayEPaper370::DAILY_REGION_PORTRAIT  = {0, 110, 280, 50};
const DisplayEPaper370::DisplayRegion DisplayEPaper370::TOTAL_REGION_PORTRAIT  = {0, 160, 280, 50};
const DisplayEPaper370::DisplayRegion DisplayEPaper370::STATUS_REGION_PORTRAIT = {0, 210, 280, 50};
const DisplayEPaper370::DisplayRegion DisplayEPaper370::EXTRA_REGION_PORTRAIT  = {0, 260, 280, 120};
const DisplayEPaper370::DisplayRegion DisplayEPaper370::WIFI_REGION_PORTRAIT   = {0, 380, 280, 35};
const DisplayEPaper370::DisplayRegion DisplayEPaper370::RADIO_REGION_PORTRAIT  = {0, 415, 280, 35};
const DisplayEPaper370::DisplayRegion DisplayEPaper370::FOOTER_REGION_PORTRAIT = {0, 450, 280, 30};

const int16_t DisplayEPaper370::SYMBOL_X_LANDSCAPE = 12;
const int16_t DisplayEPaper370::SYMBOL_X_PORTRAIT  = 8;

// BUSYCALLBACK SYSTEM
static volatile bool display_busy_active = false;
static volatile uint32_t busy_start_time = 0;
static volatile uint32_t total_busy_time = 0;
static volatile uint32_t busy_yield_count = 0;

uint32_t DisplayEPaper370::mTotalDisplayUpdates = 0;
uint32_t DisplayEPaper370::mTotalBusyTime = 0;
uint32_t DisplayEPaper370::mMaxBusyTime = 0;
uint32_t DisplayEPaper370::mMinBusyTime = UINT32_MAX;

DisplayEPaper370::DisplayEPaper370()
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
{
    memset(_fmtText, 0, EPAPER_MAX_TEXT_LEN);

    mExtraInfo.weeklyYield = 0;
    mExtraInfo.monthlyYield = 0;
    mExtraInfo.yearlyYield = 0;
    mExtraInfo.wifiSignal = -99;
    mExtraInfo.RadioSignal = -99;
    mExtraInfo.hasExtraData = false;
    mExtraInfoChanged = false;

    initializeHourlyChart();
}

void DisplayEPaper370::initializeHourlyChart() {
    for (int i = 0; i < 24; i++) {
        mHourlyChart.currentHourlyValues[i] = 0.0f;
        mHourlyChart.previousHourlyValues[i] = 0.0f;
    }
    mHourlyChart.maxValue = 10.0f;
    mHourlyChart.currentHour = 0;
    mHourlyChart.lastYieldDay = 0.0f;
    mHourlyChart.isInitialized = false;
    mHourlyChart.lastMidnightCheck = 0;
    mHourlyChart.chartDisplayMode = false;
    mHourlyChart.lastModeSwitch = millis();
}

void IRAM_ATTR displayBusyCallback370([[maybe_unused]] const void* p) {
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

void resetBusyStats370() {
    if (display_busy_active) {
        total_busy_time = millis() - busy_start_time;
        display_busy_active = false;

        DisplayEPaper370::mTotalDisplayUpdates++;
        DisplayEPaper370::mTotalBusyTime += total_busy_time;
        if (total_busy_time > DisplayEPaper370::mMaxBusyTime) {
            DisplayEPaper370::mMaxBusyTime = total_busy_time;
        }
        if (total_busy_time < DisplayEPaper370::mMinBusyTime) {
            DisplayEPaper370::mMinBusyTime = total_busy_time;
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

void DisplayEPaper370::init(uint8_t type, uint8_t _CS, uint8_t _DC, uint8_t _RST, uint8_t _BUSY, uint8_t _SCK, uint8_t _MOSI) {
    mRefreshState = RefreshStatus::LOGO;
    mSecondCnt = 0;
    mLogoDisplayed = false;
    vTaskPrioritySet(NULL, 1);

    if (DISP_TYPE_T9_EPAPER == type) {
        #if defined(SPI_HAL)
            hal.init(_MOSI, _DC, _SCK, _CS, _RST, _BUSY);
            _display = new GxEPD2_BW<GxEPD2_370_TC1, GxEPD2_370_TC1::HEIGHT>(GxEPD2_370_TC1(&hal));
        #else
            _display = new GxEPD2_BW<GxEPD2_370_TC1, GxEPD2_370_TC1::HEIGHT>(GxEPD2_370_TC1(_CS, _DC, _RST, _BUSY));
            #if defined(USE_HSPI_FOR_EPD)
            hspi.begin(_SCK, _BUSY, _MOSI, _CS);
            _display->epd2.selectSPI(hspi, SPISettings(spiClk, MSBFIRST, SPI_MODE0));
            #elif defined(ENABLE_PLUGIN_DISPLAY)
            _display->epd2.init(_SCK, _MOSI, 115200, true, 20, false);
            #endif
        #endif

        _display->epd2.setBusyCallback(displayBusyCallback370);
        _display->init(0, true, 20, false);
    }
}

void DisplayEPaper370::config(uint8_t rotation, bool enPowerSave) {
    mDisplayRotation = rotation;
    mEnPowerSave = enPowerSave;
    detectOrientation();
    updateLayoutRegions();
}

void DisplayEPaper370::detectOrientation() {
    DisplayOrientation oldOrientation = mCurrentOrientation;

    if (mDisplayRotation == 1 || mDisplayRotation == 3) {
        mCurrentOrientation = DisplayOrientation::LANDSCAPE;
    } else {
        mCurrentOrientation = DisplayOrientation::PORTRAIT;
    }

    if (oldOrientation != mCurrentOrientation) {
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: Orientation changed to: %s",
                  (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? "PORTRAIT" : "LANDSCAPE");
        #endif
        mFirstDisplayAfterBoot = true;
    }
}

void DisplayEPaper370::updateLayoutRegions() {
    if (mCurrentOrientation == DisplayOrientation::PORTRAIT) {
        mHeaderRegion = HEADER_REGION_PORTRAIT;
        mPowerRegion  = POWER_REGION_PORTRAIT;
        mDailyRegion  = DAILY_REGION_PORTRAIT;
        mTotalRegion  = TOTAL_REGION_PORTRAIT;
        mStatusRegion = STATUS_REGION_PORTRAIT;
        mExtraRegion  = EXTRA_REGION_PORTRAIT;
        mWifiRegion   = WIFI_REGION_PORTRAIT;
        mRadioRegion  = RADIO_REGION_PORTRAIT;
        mFooterRegion = FOOTER_REGION_PORTRAIT;
        mMqttRegion   = {0, 0, 0, 0};
        mSymbolX      = SYMBOL_X_PORTRAIT;
    } else {
        mHeaderRegion = HEADER_REGION_LANDSCAPE;
        mPowerRegion  = POWER_REGION_LANDSCAPE;
        mDailyRegion  = DAILY_REGION_LANDSCAPE;
        mTotalRegion  = TOTAL_REGION_LANDSCAPE;
        mStatusRegion = STATUS_REGION_LANDSCAPE;
        mWifiRegion   = WIFI_REGION_LANDSCAPE;
        mRadioRegion  = {0, 0, 0, 0};  // Nicht im Landscape
        mMqttRegion   = MQTT_REGION_LANDSCAPE;
        mFooterRegion = FOOTER_REGION_LANDSCAPE;
        mExtraRegion  = {0, 0, 0, 0};  // Nicht im Landscape
        mSymbolX      = SYMBOL_X_LANDSCAPE;
    }

    mStaticSymbolsDrawn = false;
}

const GFXfont* DisplayEPaper370::getPowerFont() { return &FreeSansBold24pt7b; }
const GFXfont* DisplayEPaper370::getEnergyFont() { return &FreeSans18pt7b; }
const GFXfont* DisplayEPaper370::getHeaderFont() {
    return (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? &FreeSansBold9pt7b : &FreeSans12pt7b;
}
const GFXfont* DisplayEPaper370::getStatusFont() {
    return (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? &FreeSans12pt7b : &FreeSans18pt7b;
}
const GFXfont* DisplayEPaper370::getFooterFont() {
    return (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? &FreeSansBold9pt7b : &FreeSans12pt7b;
}
const GFXfont* DisplayEPaper370::getExtraFont() { return &FreeSans12pt7b; }
const GFXfont* DisplayEPaper370::getExtraUnitFont() { return &FreeSans9pt7b; }

void DisplayEPaper370::fullRefresh() {
    if(RefreshStatus::DONE != mRefreshState) return;
    if(mLogoDisplayed) return;

    if (_display) {
        _display->powerOff();
        vTaskDelay(pdMS_TO_TICKS(100));
    }

    if (_display) {
        _display->init(0, true, 20, false);
        _display->epd2.setBusyCallback(displayBusyCallback370);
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

void DisplayEPaper370::refreshLoop() {
    switch(mRefreshState) {
        case RefreshStatus::LOGO:
            _display->setFullWindow();
            _display->setRotation(mDisplayRotation);
            _display->firstPage();
            renderBootLogo();
            if(_display->nextPage()) { resetBusyStats370(); return; }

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
            if(_display->nextPage()) { resetBusyStats370(); break; }
            mRefreshState = RefreshStatus::WHITE;
            _display->firstPage();
            break;

        case RefreshStatus::WHITE:
            _display->setRotation(0);
            _display->setFullWindow();
            _display->firstPage();
            _display->fillScreen(GxEPD_WHITE);
            if(_display->nextPage()) { resetBusyStats370(); break; }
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

void DisplayEPaper370::tickerSecond() {
    if(RefreshStatus::LOGO_WAIT == mRefreshState) {
        if(mSecondCnt != 0) mSecondCnt--;
    }
}

void DisplayEPaper370::renderBootLogo() {
    if (!_display) return;

    uint16_t displayWidth = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 280 : 480;
    uint16_t displayHeight = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 480 : 280;

    int16_t logo_x = static_cast<int16_t>((displayWidth - 200) / 2);
    int16_t logo_y = static_cast<int16_t>((displayHeight - 200) / 2);

    _display->drawInvertedBitmap(logo_x, logo_y, logo, 200, 200, GxEPD_BLACK);
}

void DisplayEPaper370::renderHeader() {
    static bool showDeviceName = false;
    static uint32_t lastToggle = 0;

    if (mPendingNetworkConnected && (millis() - lastToggle > 60000)) {
        showDeviceName = !showDeviceName;
        lastToggle = millis();
    }

    _display->fillRect(mHeaderRegion.x, mHeaderRegion.y, mHeaderRegion.width, mHeaderRegion.height, GxEPD_BLACK);
    _display->setFont(getHeaderFont());
    _display->setTextColor(GxEPD_WHITE);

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

    int16_t text_x = static_cast<int16_t>((mHeaderRegion.width - w) / 2);
    int16_t text_y = static_cast<int16_t>(mHeaderRegion.y + mHeaderRegion.height -
                     ((mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 9 : 7));

    _display->setCursor(text_x, text_y);
    _display->print(_fmtText);

    mCachedIP = mPendingIp;
    mCachedNetworkConnected = mPendingNetworkConnected;
}

void DisplayEPaper370::renderStaticSymbols() {
    _display->setTextColor(GxEPD_BLACK);

    if (!mStaticSymbolsDrawn) {
        uint16_t symbolAreaWidth = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 40 : 70;
        int16_t symbol_height = static_cast<int16_t>(mStatusRegion.y - mDailyRegion.y + 30);
        _display->fillRect(0, mDailyRegion.y, symbolAreaWidth, symbol_height, GxEPD_WHITE);
    }

    uint16_t symbol_y = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 7 : 3;
    int16_t daily_y = static_cast<int16_t>(mDailyRegion.y + symbol_y);
    int16_t total_y = static_cast<int16_t>(mTotalRegion.y + symbol_y);
    int16_t status_y = static_cast<int16_t>(mStatusRegion.y + symbol_y);

    _display->drawInvertedBitmap(mSymbolX, daily_y, myToday, 30, 30, GxEPD_BLACK);
    _display->drawInvertedBitmap(mSymbolX, total_y, mySigma, 30, 30, GxEPD_BLACK);
    _display->drawInvertedBitmap(mSymbolX, status_y, mySun, 30, 30, GxEPD_BLACK);

    mStaticSymbolsDrawn = true;
}

void DisplayEPaper370::renderPower() {
    _display->fillRect(mPowerRegion.x, mPowerRegion.y, mPowerRegion.width, mPowerRegion.height, GxEPD_WHITE);

    formatPowerText(mPendingTotalPower, _fmtText, EPAPER_MAX_TEXT_LEN);

    _display->setTextColor(GxEPD_BLACK);
    _display->setFont(getPowerFont());

    int16_t x1, y1;
    uint16_t w, h;
    _display->getTextBounds(_fmtText, 0, 0, &x1, &y1, &w, &h);

    int16_t text_x = static_cast<int16_t>(mPowerRegion.x + (mPowerRegion.width - w) / 2);
    int16_t text_y = static_cast<int16_t>(mPowerRegion.y + 55);

    _display->setCursor(text_x, text_y);
    _display->print(_fmtText);

    mCachedTotalPower = mPendingTotalPower;
}

void DisplayEPaper370::renderDailyEnergy() {
    uint16_t clearX = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 40 : 80;
    uint16_t clearW = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 240 : 400;
    _display->fillRect(clearX, mDailyRegion.y, clearW, mDailyRegion.height, GxEPD_WHITE);

    bool useKilo;
    char energyText[20];
    formatEnergyText(mPendingTotalYieldDay, energyText, sizeof(energyText), useKilo);
    String unit = useKilo ? "kWh" : "Wh";

    _display->setTextColor(GxEPD_BLACK);
    _display->setFont(getEnergyFont());

    int16_t x1, y1;
    uint16_t w, h;
    _display->getTextBounds(energyText, 0, 0, &x1, &y1, &w, &h);

    int16_t number_x = static_cast<int16_t>((mDailyRegion.width - w) / 2);
    int16_t number_y = static_cast<int16_t>(mDailyRegion.y + mDailyRegion.height - 15);
    _display->setCursor(number_x, number_y);
    _display->print(energyText);

    _display->setFont(getExtraUnitFont());
    _display->getTextBounds(unit.c_str(), 0, 0, &x1, &y1, &w, &h);
    int16_t unit_x = static_cast<int16_t>(mDailyRegion.width - w - mSymbolX - 2);
    int16_t unit_y = static_cast<int16_t>(mDailyRegion.y + mDailyRegion.height - 17);
    _display->setCursor(unit_x, unit_y);
    _display->print(unit);

    mCachedTotalYieldDay = mPendingTotalYieldDay;
    mCachedDailyUnit = unit;
}

void DisplayEPaper370::renderTotalEnergy() {
    uint16_t clearX = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 40 : 80;
    uint16_t clearW = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 240 : 400;
    _display->fillRect(clearX, mTotalRegion.y, clearW, mTotalRegion.height, GxEPD_WHITE);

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

    int16_t number_x = static_cast<int16_t>((mTotalRegion.width - w) / 2);
    int16_t number_y = static_cast<int16_t>(mTotalRegion.y + mTotalRegion.height - 15);
    _display->setCursor(number_x, number_y);
    _display->print(energyText);

    _display->setFont(getExtraUnitFont());
    _display->getTextBounds(unit.c_str(), 0, 0, &x1, &y1, &w, &h);
    int16_t unit_x = static_cast<int16_t>(mTotalRegion.width - w - mSymbolX - 2);
    int16_t unit_y = static_cast<int16_t>(mTotalRegion.y + mTotalRegion.height - 17);
    _display->setCursor(unit_x, unit_y);
    _display->print(unit);

    mCachedTotalYieldTotal = mPendingTotalYieldTotal;
    mCachedTotalUnit = unit;
}

void DisplayEPaper370::renderStatus() {
    uint16_t clearX = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 40 : 80;
    uint16_t clearW = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 240 : 400;
    _display->fillRect(clearX, mStatusRegion.y, clearW, mStatusRegion.height, GxEPD_WHITE);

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

    int16_t text_x = static_cast<int16_t>(15 + ((mStatusRegion.width - w) / 2));
    int16_t text_y = static_cast<int16_t>(mStatusRegion.y + 32);
    _display->setCursor(text_x, text_y);
    _display->print(_fmtText);

    mCachedIsprod = mPendingIsprod;
}

void DisplayEPaper370::renderFooter() {
    bool currentHasProduction = (mPendingIsprod > 0) && (mPendingTotalPower > 0);

    _display->fillRect(mFooterRegion.x, mFooterRegion.y, mFooterRegion.width, mFooterRegion.height, GxEPD_BLACK);
    _display->setFont(getFooterFont());
    _display->setTextColor(GxEPD_WHITE);

    time_t now = Timer.getTimestamp();
    bool ntpSynced = (now >= 946684800);

    if (!mPendingNetworkConnected) {
        snprintf(_fmtText, EPAPER_MAX_TEXT_LEN, STR_NO_WIFI);
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: Footer showing WiFi status (no connection)");
        #endif
    } else if (currentHasProduction && ntpSynced) {
        snprintf(_fmtText, EPAPER_MAX_TEXT_LEN, "%s", ah::getDateTimeStr(gTimezone.toLocal(Timer.getTimestamp())).c_str());
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: Footer showing timestamp (production active, NTP synced)");
        #endif
    } else if (_changed && ntpSynced) {
        snprintf(_fmtText, EPAPER_MAX_TEXT_LEN, "%s", ah::getDateTimeStr(gTimezone.toLocal(Timer.getTimestamp())).c_str());
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: Footer showing timestamp (data changed, NTP synced)");
        #endif
    } else {
        snprintf(_fmtText, EPAPER_MAX_TEXT_LEN, "%s: %s", STR_VERSION, VERSION_STRING);
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: Footer showing version (no changes/production OR NTP not synced)");
        #endif
    }

    int16_t x1, y1;
    uint16_t w, h;
    _display->getTextBounds(_fmtText, 0, 0, &x1, &y1, &w, &h);

    int16_t text_x = static_cast<int16_t>((mFooterRegion.width - w) / 2);
    int16_t text_y = static_cast<int16_t>(mFooterRegion.y + mFooterRegion.height -
                     ((mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 9 : 7));

    _display->setCursor(text_x, text_y);
    _display->print(_fmtText);

    mCachedHasProduction = currentHasProduction;

    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
    Log.info(DebugPrint::Function::Display, "ePaper: Footer rendered - Production=%s, Network=%s, Changed=%s, NTP=%s, Text='%s'",
              currentHasProduction ? "YES" : "NO",
              mPendingNetworkConnected ? "YES" : "NO",
              _changed ? "YES" : "NO",
              ntpSynced ? "YES" : "NO",
              _fmtText);
    #endif
}

void DisplayEPaper370::renderMqtt() {
    if (mCurrentOrientation != DisplayOrientation::LANDSCAPE) return;

    bool mqttConnected = mApp ? mApp->getMqttIsConnected() : false;

    _display->fillRect(mMqttRegion.x, mMqttRegion.y, mMqttRegion.width, mMqttRegion.height, GxEPD_WHITE);

    int16_t mqttX = static_cast<int16_t>(mMqttRegion.x + 12);
    int16_t mqttY = static_cast<int16_t>(mMqttRegion.y + 12);
    int16_t textX = static_cast<int16_t>(mMqttRegion.x + 15);
    int16_t textY = static_cast<int16_t>(mMqttRegion.y + 15);

    if (mqttConnected) {
        _display->drawRect(mqttX, mqttY, 29, 13, GxEPD_BLACK);
        _display->setFont(nullptr);
        _display->setTextSize(1);
        _display->setTextColor(GxEPD_BLACK);
        _display->setCursor(textX, textY);
        _display->print("MQTT");
    }
}

void DisplayEPaper370::renderWifi() {
    uint16_t wifiY = static_cast<uint16_t>(mWifiRegion.y + 24);
    int16_t x1, y1;
    uint16_t w, h;

    const uint16_t labelX = mSymbolX;
    const uint16_t centerX = 140;
    const uint16_t unitX = static_cast<uint16_t>(278 - mSymbolX);

    if (mCurrentOrientation == DisplayOrientation::PORTRAIT) {
        _display->fillRect(mWifiRegion.x, mWifiRegion.y, mWifiRegion.width, mWifiRegion.height, GxEPD_WHITE);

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
        int16_t wifiValueX = static_cast<int16_t>(centerX - w/2 + 40);
        _display->setCursor(wifiValueX, wifiY);
        _display->print(wifiValue);

        _display->setFont(getExtraUnitFont());
        _display->getTextBounds("dBm", 0, 0, &x1, &y1, &w, &h);
        int16_t wifiUnitX = static_cast<int16_t>(unitX - w);
        int16_t wifiUnitY = static_cast<int16_t>(wifiY - 3);
        _display->setCursor(wifiUnitX, wifiUnitY);
        _display->print("dBm");
    } else {
        int16_t barsX = static_cast<int16_t>(mWifiRegion.x + 20);
        int16_t barsY = static_cast<int16_t>(mWifiRegion.y + 10);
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

void DisplayEPaper370::drawWifiSignalBars(int16_t x, int16_t y, int16_t rssi) {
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

void DisplayEPaper370::renderRadio() {
    if (mCurrentOrientation != DisplayOrientation::PORTRAIT) return;

    uint16_t radioY = static_cast<uint16_t>(mRadioRegion.y + 24);
    int16_t x1, y1;
    uint16_t w, h;

    const uint16_t labelX = mSymbolX;
    const uint16_t centerX = 140;
    const uint16_t unitX = static_cast<uint16_t>(278 - mSymbolX);

    _display->fillRect(mRadioRegion.x, mRadioRegion.y, mRadioRegion.width, mRadioRegion.height, GxEPD_WHITE);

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
    int16_t radioValueX = static_cast<int16_t>(centerX - w/2 + 40);
    _display->setCursor(radioValueX, radioY);
    _display->print(radioValue);

    _display->setFont(getExtraUnitFont());
    _display->getTextBounds("dBm", 0, 0, &x1, &y1, &w, &h);
    int16_t radioUnitX = static_cast<int16_t>(unitX - w);
    int16_t radioUnitY = static_cast<int16_t>(radioY - 3);
    _display->setCursor(radioUnitX, radioUnitY);
    _display->print("dBm");
}

void DisplayEPaper370::drawRadioSignalBars(int16_t x, int16_t y, int16_t rssi) {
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

void DisplayEPaper370::renderExtraInfo() {
    if (mCurrentOrientation != DisplayOrientation::PORTRAIT) return;

    _display->setTextColor(GxEPD_BLACK);

//    int16_t balken_y = static_cast<int16_t>(mPowerRegion.y + mPowerRegion.height);
//    _display->fillRect(mPowerRegion.x, balken_y, mPowerRegion.width, 3, GxEPD_BLACK);
    _display->fillRect(mExtraRegion.x, mExtraRegion.y, mExtraRegion.width, 3, GxEPD_BLACK);

    if (shouldShowChart()) {
        renderHourlyChart();
    } else {
        renderNormalExtraInfo();
    }
}

void DisplayEPaper370::renderNormalExtraInfo() {
    uint16_t lineHeight = 35;
    const uint16_t labelX = mSymbolX;
    const uint16_t centerX = 150;
    const uint16_t unitX = static_cast<uint16_t>(278 - mSymbolX);

    int16_t x1, y1;
    uint16_t w, h;

    uint16_t weekY = static_cast<uint16_t>(mExtraRegion.y + 32);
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

void DisplayEPaper370::requestAsyncUpdate(float totalPower, float totalYieldDay, float totalYieldTotal,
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

bool DisplayEPaper370::checkForChanges() {
    bool hasChanges = false;

    updateExtraInfoFromApp();
    updateHourlyData(mPendingTotalYieldDay);

    if (mPendingNetworkConnected) {
        mExtraInfo.wifiSignal = mPendingWifiSignal;
    } else {
        mExtraInfo.wifiSignal = -99;
    }

    bool forceAll = mFirstDisplayAfterBoot || (mCachedTotalPower < 0) ||
                   (mCachedIP.length() == 0) || (mCachedIsprod == 255);

    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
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

    if (mCurrentOrientation == DisplayOrientation::PORTRAIT) {
        static bool lastChartMode = false;
        bool chartModeChanged = (shouldShowChart() != lastChartMode);
        lastChartMode = shouldShowChart();

        if (mExtraInfoChanged || forceAll || chartModeChanged) {
            mNeedExtraUpdate = true;
            hasChanges = true;
            mUpdateStats.extraUpdates++;
            mExtraInfoChanged = false;
            #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
            Log.info(DebugPrint::Function::Display, "ePaper: ✓ Extra info needs update (changed=%s, chartMode=%s)",
                      mExtraInfoChanged ? "YES" : "NO", chartModeChanged ? "YES" : "NO");
            #endif
        }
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

    if (mCurrentOrientation == DisplayOrientation::PORTRAIT) {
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

    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
    Log.info(DebugPrint::Function::Display, "ePaper: Check result: %s (H:%s S:%s P:%s D:%s T:%s St:%s E:%s W:%s M:%s F:%s)",
              hasChanges ? "CHANGES" : "NO_CHANGES",
              mNeedHeaderUpdate ? "Y" : "N", mNeedSymbolsUpdate ? "Y" : "N",
              mNeedPowerUpdate ? "Y" : "N", mNeedDailyUpdate ? "Y" : "N",
              mNeedTotalUpdate ? "Y" : "N", mNeedStatusUpdate ? "Y" : "N",
              mNeedExtraUpdate ? "Y" : "N", mNeedWifiUpdate ? "Y" : "N",
              mNeedMqttUpdate ? "Y" : "N", mNeedFooterUpdate ? "Y" : "N");
    #endif

    return hasChanges;
}

void DisplayEPaper370::processAsyncUpdate() {
    if (!mAsyncUpdateRequested || mAsyncStep == AsyncDisplayStep::IDLE) return;

    static uint32_t lastStepTime = 0;
    uint32_t currentTime = millis();

    if (currentTime - lastStepTime < 200) return;

    bool workDone = false;
    int maxSteps = 16;  // Sicherheitsnetz gegen Endlosschleife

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
                        resetBusyStats370();
                        return;
                    }
                    resetBusyStats370();
                    mLogoDisplayed = false;
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Logo cleared - transition complete");
                    #endif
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

                    if (mCurrentOrientation == DisplayOrientation::PORTRAIT) {
                        renderExtraInfo();
                    }

                    if (mCurrentOrientation == DisplayOrientation::LANDSCAPE) {
                        renderMqtt();
                    }

                    renderWifi();

                    if (mCurrentOrientation == DisplayOrientation::PORTRAIT) {
                        renderRadio();
                    }

                    renderFooter();

                    if (_display->nextPage()) {
                        resetBusyStats370();
                        return;
                    }

                    resetBusyStats370();

                    mNeedSymbolsUpdate = false;
                    mNeedHeaderUpdate = false;
                    mNeedPowerUpdate = false;
                    mNeedDailyUpdate = false;
                    mNeedDailyUnitUpdate = false;
                    mNeedTotalUpdate = false;
                    mNeedTotalUnitUpdate = false;
                    mNeedStatusUpdate = false;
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
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 1/11: Rendering symbols");
                    uint32_t renderStart = millis();
                    #endif

                    uint16_t symbolAreaWidth = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 40 : 70;
                    int16_t symbol_height = static_cast<int16_t>(mStatusRegion.y - mDailyRegion.y + mStatusRegion.height);
                    _display->setPartialWindow(0, mDailyRegion.y, symbolAreaWidth, symbol_height);
                    _display->firstPage();
                    renderStaticSymbols();
                    if (_display->nextPage()) {
                        resetBusyStats370();
                        return;
                    }
                    resetBusyStats370();
                    mNeedSymbolsUpdate = false;
                    workDone = true;  // Arbeit erledigt!

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Symbols rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 1/11: Symbols skipped (no update needed)");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::STEP_HEADER;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_HEADER:
                if (mNeedHeaderUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 2/11: Rendering header");
                    uint32_t renderStart = millis();
                    #endif

                    _display->setPartialWindow(mHeaderRegion.x, mHeaderRegion.y, mHeaderRegion.width, mHeaderRegion.height);
                    _display->firstPage();
                    renderHeader();
                    if (_display->nextPage()) {
                        resetBusyStats370();
                        return;
                    }
                    resetBusyStats370();
                    mNeedHeaderUpdate = false;
                    workDone = true;  // Arbeit erledigt!

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Header rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 2/11: Header skipped (no update needed)");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::STEP_MQTT;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_MQTT:
                if (mCurrentOrientation == DisplayOrientation::LANDSCAPE && mNeedMqttUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 3/11: Rendering MQTT");
                    uint32_t renderStart = millis();
                    #endif

                    _display->setPartialWindow(mMqttRegion.x, mMqttRegion.y, mMqttRegion.width, mMqttRegion.height);
                    _display->firstPage();
                    renderMqtt();
                    if (_display->nextPage()) {
                        resetBusyStats370();
                        return;
                    }
                    resetBusyStats370();
                    mNeedMqttUpdate = false;
                    workDone = true;  // Arbeit erledigt!

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: MQTT rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 3/11: MQTT skipped (no update needed or portrait mode)");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::STEP_WIFI;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_WIFI:
                if (mNeedWifiUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 4/11: Rendering WiFi");
                    uint32_t renderStart = millis();
                    #endif

                    _display->setPartialWindow(mWifiRegion.x, mWifiRegion.y, mWifiRegion.width, mWifiRegion.height);
                    _display->firstPage();
                    renderWifi();
                    if (_display->nextPage()) {
                        resetBusyStats370();
                        return;
                    }
                    resetBusyStats370();
                    mNeedWifiUpdate = false;
                    workDone = true;  // Arbeit erledigt!

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: WiFi rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 4/11: WiFi skipped (no update needed)");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::STEP_RADIO;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_RADIO:
                if (mCurrentOrientation == DisplayOrientation::PORTRAIT && mNeedRadioUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 5/11: Rendering Radio");
                    uint32_t renderStart = millis();
                    #endif

                    _display->setPartialWindow(mRadioRegion.x, mRadioRegion.y, mRadioRegion.width, mRadioRegion.height);
                    _display->firstPage();
                    renderRadio();
                    if (_display->nextPage()) {
                        resetBusyStats370();
                        return;
                    }
                    resetBusyStats370();
                    mNeedRadioUpdate = false;
                    workDone = true;  // Arbeit erledigt!

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Radio rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 5/11: Radio skipped (no update needed or landscape mode)");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::STEP_POWER;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_POWER:
                if (mNeedPowerUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 6/11: Rendering power (%.0fW)", mPendingTotalPower);
                    uint32_t renderStart = millis();
                    #endif

                    _display->setPartialWindow(mPowerRegion.x, mPowerRegion.y, mPowerRegion.width, mPowerRegion.height);
                    _display->firstPage();
                    renderPower();
                    if (_display->nextPage()) {
                        resetBusyStats370();
                        return;
                    }
                    resetBusyStats370();
                    mNeedPowerUpdate = false;
                    workDone = true;  // Arbeit erledigt!

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Power rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 6/11: Power skipped (no update needed)");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::STEP_DAILY;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_DAILY:
                if (mNeedDailyUpdate || mNeedDailyUnitUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 7/11: Rendering daily energy (%.0fWh)", mPendingTotalYieldDay);
                    uint32_t renderStart = millis();
                    #endif

                    uint16_t clearX = static_cast<uint16_t>(mSymbolX + 35);
                    uint16_t clearW = static_cast<uint16_t>(mDailyRegion.width - clearX);
                    _display->setPartialWindow(clearX, mDailyRegion.y, clearW, mDailyRegion.height);
                    _display->firstPage();
                    renderDailyEnergy();
                    if (_display->nextPage()) {
                        resetBusyStats370();
                        return;
                    }
                    resetBusyStats370();
                    mNeedDailyUpdate = false;
                    mNeedDailyUnitUpdate = false;
                    workDone = true;  // Arbeit erledigt!

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Daily rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 7/11: Daily energy skipped (no update needed)");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::STEP_TOTAL;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_TOTAL:
                if (mNeedTotalUpdate || mNeedTotalUnitUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 8/11: Rendering total energy (%.0fkWh)", mPendingTotalYieldTotal);
                    uint32_t renderStart = millis();
                    #endif

                    uint16_t clearX = static_cast<uint16_t>(mSymbolX + 35);
                    uint16_t clearW = static_cast<uint16_t>(mTotalRegion.width - clearX);
                    _display->setPartialWindow(clearX, mTotalRegion.y, clearW, mTotalRegion.height);
                    _display->firstPage();
                    renderTotalEnergy();
                    if (_display->nextPage()) {
                        resetBusyStats370();
                        return;
                    }
                    resetBusyStats370();
                    mNeedTotalUpdate = false;
                    mNeedTotalUnitUpdate = false;
                    workDone = true;  // Arbeit erledigt!

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Total rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 8/11: Total energy skipped (no update needed)");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::STEP_STATUS;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_STATUS:
                if (mNeedStatusUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 9/11: Rendering status");
                    uint32_t renderStart = millis();
                    #endif

                    uint16_t clearX = static_cast<uint16_t>(mSymbolX + 35);
                    uint16_t clearW = static_cast<uint16_t>(mStatusRegion.width - clearX);
                    _display->setPartialWindow(clearX, mStatusRegion.y, clearW, mStatusRegion.height);
                    _display->firstPage();
                    renderStatus();
                    if (_display->nextPage()) {
                        resetBusyStats370();
                        return;
                    }
                    resetBusyStats370();
                    mNeedStatusUpdate = false;
                    workDone = true;  // Arbeit erledigt!

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Status rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 9/11: Status skipped (no update needed)");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::STEP_EXTRA;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_EXTRA:
                if (mCurrentOrientation == DisplayOrientation::PORTRAIT && mNeedExtraUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 10/11: Rendering extra region");
                    uint32_t renderStart = millis();
                    #endif

                    _display->setPartialWindow(mExtraRegion.x, mExtraRegion.y, mExtraRegion.width, mExtraRegion.height);
                    _display->firstPage();
                    renderExtraInfo();
                    if (_display->nextPage()) {
                        resetBusyStats370();
                        return;
                    }
                    resetBusyStats370();
                    mNeedExtraUpdate = false;
                    workDone = true;  // Arbeit erledigt!

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Extra rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 10/11: Extra region skipped (no update needed or landscape mode)");
                }
                #endif
                mAsyncStep = AsyncDisplayStep::STEP_FOOTER;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_FOOTER:
                if (mNeedFooterUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 11/11: Rendering footer");
                    uint32_t renderStart = millis();
                    #endif

                    _display->setPartialWindow(mFooterRegion.x, mFooterRegion.y, mFooterRegion.width, mFooterRegion.height);
                    _display->firstPage();
                    renderFooter();
                    if (_display->nextPage()) {
                        resetBusyStats370();
                        return;
                    }
                    resetBusyStats370();
                    mNeedFooterUpdate = false;
                    workDone = true;  // Arbeit erledigt!

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Footer rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                else {
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 11/11: Footer skipped (no update needed)");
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

bool DisplayEPaper370::isAsyncUpdateActive() const {
    return mAsyncUpdateRequested && (mAsyncStep != AsyncDisplayStep::IDLE);
}

void DisplayEPaper370::renderHourlyChart() {
    const uint16_t chartX = static_cast<uint16_t>(mSymbolX + 1);
    const uint16_t chartY = static_cast<uint16_t>(mExtraRegion.y + 35);
    const uint16_t chartWidth = static_cast<uint16_t>(mExtraRegion.width - 2 * mSymbolX);
    const uint16_t chartHeight = 70;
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
                _display->fillRect(static_cast<int16_t>(barX + 1), static_cast<int16_t>(prevBarY + 1), static_cast<int16_t>(barWidth - 2), static_cast<int16_t>(prevHeight - 2), GxEPD_WHITE);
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
            _display->fillTriangle(static_cast<int16_t>(barX + 1), static_cast<int16_t>(chartY + chartHeight + 5), static_cast<int16_t>(barX + 7), static_cast<int16_t>(chartY + chartHeight + 5),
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
            int16_t rotatedX = static_cast<int16_t>(480 - chartY - 5);
            int16_t rotatedY = static_cast<int16_t>(barX + 1);
            _display->setCursor(rotatedX, rotatedY);
            _display->print(valueText);
            _display->setRotation(oldRotation);
        }
    }
}

bool DisplayEPaper370::shouldShowChart() const {
    time_t now = Timer.getTimestamp();
    if (now < 946684800) return false;

    uint32_t timeSinceSwitch = millis() - mHourlyChart.lastModeSwitch;
    bool timeToSwitch = (timeSinceSwitch > 30000);  // 30 Sekunden

    if (timeToSwitch) {
        const_cast<DisplayEPaper370*>(this)->mHourlyChart.chartDisplayMode = !mHourlyChart.chartDisplayMode;
        const_cast<DisplayEPaper370*>(this)->mHourlyChart.lastModeSwitch = millis();
    }

    return mHourlyChart.chartDisplayMode && mHourlyChart.isInitialized;
}

void DisplayEPaper370::updateHourlyData(float currentYieldDay) {
    time_t now = Timer.getTimestamp();
    if (now < 946684800) return;

    time_t localTime = gTimezone.toLocal(Timer.getTimestamp());
    struct tm* timeinfo = localtime(&localTime);
    uint8_t currentHour = static_cast<uint8_t>(timeinfo->tm_hour);

    if (!mHourlyChart.isInitialized) {
        mHourlyChart.lastYieldDay = currentYieldDay;
        mHourlyChart.currentHour = currentHour;
        mHourlyChart.isInitialized = true;
        return;
    }

    // NEU: Stunde IMMER aktualisieren und bei Änderung Update triggern
    if (currentHour != mHourlyChart.currentHour) {
        mHourlyChart.currentHour = currentHour;
        mNeedExtraUpdate = true;

        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "HourlyChart: Hour changed to %d - triggering chart update", currentHour);
        #endif
    }

    float hourlyDiff = currentYieldDay - mHourlyChart.lastYieldDay;

    if (hourlyDiff > 0 && hourlyDiff < 10000) {
        mHourlyChart.currentHourlyValues[currentHour] += hourlyDiff;

        for (int i = 0; i < 24; i++) {
            if (mHourlyChart.currentHourlyValues[i] > mHourlyChart.maxValue) {
                mHourlyChart.maxValue = mHourlyChart.currentHourlyValues[i] * 1.1f;
            }
            if (mHourlyChart.previousHourlyValues[i] > mHourlyChart.maxValue) {
                mHourlyChart.maxValue = mHourlyChart.previousHourlyValues[i] * 1.1f;
            }
        }
    }

    mHourlyChart.lastYieldDay = currentYieldDay;
//    mHourlyChart.currentHour = currentHour;
    checkMidnightReset();
}

void DisplayEPaper370::checkMidnightReset() {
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

void DisplayEPaper370::updateExtraInfoFromApp() {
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

void DisplayEPaper370::setExtraInfo(float weekly, float monthly, float yearly, int8_t wifiSignal) {
    mExtraInfo.weeklyYield = weekly;
    mExtraInfo.monthlyYield = monthly;
    mExtraInfo.yearlyYield = yearly;
    mExtraInfo.wifiSignal = wifiSignal;
    mExtraInfo.hasExtraData = true;
    mExtraInfoChanged = true;
}

bool DisplayEPaper370::hasValueChanged(float newValue, float& cachedValue, float threshold) {
    if (cachedValue < 0) {
        cachedValue = newValue;
        return true;
    }
    return (fabs(newValue - cachedValue) >= threshold);
}

bool DisplayEPaper370::hasStringChanged(const String& newValue, String& cachedValue) {
    if (cachedValue.length() == 0) {
        cachedValue = newValue;
        return true;
    }
    return (newValue != cachedValue);
}

void DisplayEPaper370::formatPowerText(float power, char* buffer, size_t bufferSize) {
    if (power >= 10000) {
        snprintf(buffer, bufferSize, "%.1f kW", power / 1000.0f);
    } else {
        snprintf(buffer, bufferSize, "%.0f W", power);
    }
}

void DisplayEPaper370::formatEnergyText(float energy, char* buffer, size_t bufferSize, bool& useKilo) {
    useKilo = (energy >= 10000);
    if (useKilo) {
        snprintf(buffer, bufferSize, "%.1f", energy / 1000.0f);
    } else {
        snprintf(buffer, bufferSize, "%.0f", energy);
    }
}

void DisplayEPaper370::resetAsyncState() {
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
    mNeedFooterUpdate = false;
    mNeedWifiUpdate = false;
    mNeedRadioUpdate = false;
    mNeedMqttUpdate = false;
    mNeedExtraUpdate = false;
}

void DisplayEPaper370::printBusyStatistics() const {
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

void DisplayEPaper370::printUpdateStatistics() const {
    if (mUpdateStats.totalRequests == 0) return;

    #ifdef DISPLAY_UPDATE_STATS
    Log.info(DebugPrint::Function::Display, "========== ePaper Update Statistics (nach %lu Requests) ==========",
              mUpdateStats.totalRequests);

    auto printStat = [this](const char* name, uint32_t count) {
        float percent = (float)count / (float)mUpdateStats.totalRequests * 100.0f;
        Log.info(DebugPrint::Function::Display, "  %-12s: %4lu updates (%5.1f%%)", name, count, percent);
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
    printStat("Extra", mUpdateStats.extraUpdates);
    printStat("Footer", mUpdateStats.footerUpdates);

    Log.info(DebugPrint::Function::Display, "==================================================================");
    #endif
}

#endif  // ESP32

#endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_370*/

#endif /*ENABLE_PLUGIN_DISPLAY*/
