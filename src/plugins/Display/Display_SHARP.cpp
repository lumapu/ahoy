// Display_SHARP.cpp

#include "Display_SHARP.h"

#if defined(ESP32)
#include "../../utils/helper.h"
#include "../../utils/Scheduler.hpp"
#include "imagedata.h"
#include "../../defines.h"
#include "../../version.h"
#include "../plugin_lang.h"
#include "../../appInterface.h"

// LANDSCAPE Layout (400x240)
const DisplaySHARP::DisplayRegion DisplaySHARP::HEADER_REGION_LANDSCAPE = {0, 0, 400, 30};
const DisplaySHARP::DisplayRegion DisplaySHARP::MQTT_REGION_LANDSCAPE = {0, 30, 50, 60};
const DisplaySHARP::DisplayRegion DisplaySHARP::POWER_REGION_LANDSCAPE = {50, 30, 300, 60};
const DisplaySHARP::DisplayRegion DisplaySHARP::WIFI_REGION_LANDSCAPE = {350, 30, 50, 60};
const DisplaySHARP::DisplayRegion DisplaySHARP::DAILY_REGION_LANDSCAPE = {0, 90, 400, 40};
const DisplaySHARP::DisplayRegion DisplaySHARP::TOTAL_REGION_LANDSCAPE = {0, 130, 400, 40};
const DisplaySHARP::DisplayRegion DisplaySHARP::STATUS_REGION_LANDSCAPE = {0, 170, 400, 40};
const DisplaySHARP::DisplayRegion DisplaySHARP::FOOTER_REGION_LANDSCAPE = {0, 210, 400, 30};

// PORTRAIT Layout (240x400)
const DisplaySHARP::DisplayRegion DisplaySHARP::HEADER_REGION_PORTRAIT = {0, 0, 240, 25};
const DisplaySHARP::DisplayRegion DisplaySHARP::POWER_REGION_PORTRAIT = {0, 25, 240, 70};
const DisplaySHARP::DisplayRegion DisplaySHARP::DAILY_REGION_PORTRAIT = {0, 98, 240, 45};
const DisplaySHARP::DisplayRegion DisplaySHARP::TOTAL_REGION_PORTRAIT = {0, 143, 240, 45};
const DisplaySHARP::DisplayRegion DisplaySHARP::STATUS_REGION_PORTRAIT = {0, 188, 240, 45};
const DisplaySHARP::DisplayRegion DisplaySHARP::EXTRA_REGION_PORTRAIT = {0, 233, 240, 108};
const DisplaySHARP::DisplayRegion DisplaySHARP::WIFI_REGION_PORTRAIT = {0, 341, 240, 34};
const DisplaySHARP::DisplayRegion DisplaySHARP::FOOTER_REGION_PORTRAIT = {0, 375, 240, 25};

// Symbol positions
const int16_t DisplaySHARP::SYMBOL_X_LANDSCAPE = 10;
const int16_t DisplaySHARP::SYMBOL_X_PORTRAIT = 5;

DisplaySHARP::DisplaySHARP()
    : mApp{nullptr}
    , mDisplayRotation{0}
    , _display{nullptr}
    , mEnPowerSave{false}
    , mRefreshState{RefreshStatus::READY}
    , mFirstDisplayAfterBoot{true}
    , mShowDeviceName{false}
    , mLastHeaderToggle{0}
    , mAsyncStep{AsyncDisplayStep::IDLE}
    , mAsyncStartTime{0}
    , mPendingTotalPower{0}
    , mPendingTotalYieldDay{0}
    , mPendingTotalYieldTotal{0}
    , mPendingIsprod{0}
    , mPendingNetworkConnected{false}
    , mAsyncUpdateRequested{false}
    , mCachedNetworkConnected{false}
    , mCachedTotalPower{-1}
    , mCachedTotalYieldDay{-1}
    , mCachedTotalYieldTotal{-1}
    , mCachedIsprod{255}
    , mStaticSymbolsDrawn{false}
    , mCachedHasProduction{false}
    , mNeedCompleteUpdate{false}
    , mLastDisplayUpdate{0}
    , mCurrentOrientation{DisplayOrientation::LANDSCAPE}
    , mSymbolX{SYMBOL_X_LANDSCAPE}
{
    memset(_fmtText, 0, SHARP_MAX_TEXT_LEN);

    // Initialize Extra-Info
    mExtraInfo.weeklyYield = 0;
    mExtraInfo.monthlyYield = 0;
    mExtraInfo.yearlyYield = 0;
    mExtraInfo.wifiSignal = -999;
    mExtraInfo.hasExtraData = false;

    // Initialize Hourly Chart
    initializeHourlyChart();
}

void DisplaySHARP::init(uint8_t _SCK, uint8_t _MOSI, uint8_t _CS) {
    _display = new Adafruit_SharpMem(_SCK, _MOSI, _CS, 400, 240);
    _display->begin();
    _display->setRotation(mDisplayRotation);
    _display->clearDisplay();

    // Set layout for initial rotation
    detectOrientation();
    updateLayoutRegions();

    // Show boot logo
    renderBootLogo();
}

void DisplaySHARP::config(uint8_t rotation, bool enPowerSave) {
    mDisplayRotation = rotation;
    mEnPowerSave = enPowerSave;
    if (_display) {
        _display->setRotation(mDisplayRotation);
    }

    // Update layout regions based on new rotation
    detectOrientation();
    updateLayoutRegions();
}

void DisplaySHARP::setApp(IApp* appPtr) {
    mApp = appPtr;
}

void DisplaySHARP::initializeHourlyChart() {
    // CRITICAL: Explicitly zero-initialize all arrays to prevent garbage values
    memset(mHourlyChart.currentHourlyValues, 0, sizeof(mHourlyChart.currentHourlyValues));
    memset(mHourlyChart.previousHourlyValues, 0, sizeof(mHourlyChart.previousHourlyValues));

    mHourlyChart.maxValue = 10.0f;
    mHourlyChart.currentHour = 0;
    mHourlyChart.lastYieldDay = 0.0f;
    mHourlyChart.isInitialized = false; // Wait for NTP sync
    mHourlyChart.lastMidnightCheck = 0;
    mHourlyChart.chartDisplayMode = false;
    mHourlyChart.lastModeSwitch = millis();

    // SAFETY: Initialize OptimizedChart to prevent garbage coordinate calculations
    mOptimizedChart.isCalculated = false;
    mOptimizedChart.lastCalculation = 0;
    mOptimizedChart.scale = 1.0f;
    mOptimizedChart.currentHour = 0;

    // TODO: Remove test data in production - add GUI toggle
    #ifdef PLUGIN_DISPLAY_DEBUG
    // Test data for development
    mHourlyChart.maxValue = 350.0f;

    float testCurrentData[] = {188.0f, 191.0f, 182.0f, 198.0f, 188.0f, 196.0f,
                               170.0f, 134.0f, 115.0f, 104.0f, 57.0f, 63.0f,
                               55.0f, 45.0f, 16.0f, 29.0f, 71.0f, 75.0f,
                               0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    float testPreviousData[] = {178.0f, 197.0f, 192.0f, 186.0f, 196.0f, 179.0f,
                                112.0f, 111.0f, 64.0f, 58.0f, 125.0f, 79.0f,
                                65.0f, 49.0f, 54.0f, 79.0f, 38.0f, 19.0f,
                                50.0f, 128.0f, 312.0f, 325.0f, 312.0f, 207.0f};

    memcpy(mHourlyChart.currentHourlyValues, testCurrentData, sizeof(testCurrentData));
    memcpy(mHourlyChart.previousHourlyValues, testPreviousData, sizeof(testPreviousData));
    mHourlyChart.lastYieldDay = 2200.0f;
    #endif
}

void DisplaySHARP::detectOrientation() {
    DisplayOrientation oldOrientation = mCurrentOrientation;

    // Rotation 0° (0) and 180° (2) = Landscape
    // Rotation 90° (1) and 270° (3) = Portrait
    if (mDisplayRotation == 1 || mDisplayRotation == 3) {
        mCurrentOrientation = DisplayOrientation::PORTRAIT;
    } else {
        mCurrentOrientation = DisplayOrientation::LANDSCAPE;
    }

    if (oldOrientation != mCurrentOrientation) {
        #ifdef PLUGIN_DISPLAY_DEBUG
        Log.info("DEBUG: Display orientation changed to: %s\n",
                 (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? "PORTRAIT" : "LANDSCAPE");
        #endif
        mNeedCompleteUpdate = true;
        mFirstDisplayAfterBoot = true; // Complete rebuild on orientation change
    }
}

void DisplaySHARP::updateLayoutRegions() {
    if (mCurrentOrientation == DisplayOrientation::PORTRAIT) {
        // Use Portrait Layout (240x400)
        mHeaderRegion = HEADER_REGION_PORTRAIT;
        mPowerRegion = POWER_REGION_PORTRAIT;
        mDailyRegion = DAILY_REGION_PORTRAIT;
        mTotalRegion = TOTAL_REGION_PORTRAIT;
        mStatusRegion = STATUS_REGION_PORTRAIT;
        mExtraRegion = EXTRA_REGION_PORTRAIT;
        mWifiRegion = WIFI_REGION_PORTRAIT;
        mFooterRegion = FOOTER_REGION_PORTRAIT;
        mSymbolX = SYMBOL_X_PORTRAIT;
    } else {
        // Use Landscape Layout (400x240)
        mHeaderRegion = HEADER_REGION_LANDSCAPE;
        mPowerRegion = POWER_REGION_LANDSCAPE;
        mDailyRegion = DAILY_REGION_LANDSCAPE;
        mTotalRegion = TOTAL_REGION_LANDSCAPE;
        mStatusRegion = STATUS_REGION_LANDSCAPE;
        mExtraRegion = {0, 0, 0, 0};  // Not available in Landscape
        mWifiRegion = WIFI_REGION_LANDSCAPE;
        mMqttRegion = MQTT_REGION_LANDSCAPE;
        mFooterRegion = FOOTER_REGION_LANDSCAPE;
        mSymbolX = SYMBOL_X_LANDSCAPE;
    }

    // Reset cache for layout changes
    mStaticSymbolsDrawn = false;
}

// Font selection based on orientation
const GFXfont* DisplaySHARP::getPowerFont() {
    return &FreeSansBold24pt7b;
}

const GFXfont* DisplaySHARP::getEnergyFont() {
    return &FreeSans18pt7b;
}

const GFXfont* DisplaySHARP::getHeaderFont() {
    return (mCurrentOrientation == DisplayOrientation::PORTRAIT) ?
           &FreeSansBold9pt7b : &FreeSans12pt7b;
}

const GFXfont* DisplaySHARP::getStatusFont() {
    return (mCurrentOrientation == DisplayOrientation::PORTRAIT) ?
           &FreeSans12pt7b : &FreeSans18pt7b;
}

const GFXfont* DisplaySHARP::getFooterFont() {
    return (mCurrentOrientation == DisplayOrientation::PORTRAIT) ?
           &FreeSansBold9pt7b : &FreeSans12pt7b;
}

const GFXfont* DisplaySHARP::getExtraFont() {
    return &FreeSans12pt7b;
}

const GFXfont* DisplaySHARP::getExtraUnitFont() {
    return &FreeSans9pt7b;
}

void DisplaySHARP::requestAsyncUpdate(float totalPower, float totalYieldDay, float totalYieldTotal,
                                     uint8_t isprod, String ip, bool networkConnected, String deviceName) {
    if (mAsyncStep != AsyncDisplayStep::IDLE) {
        // Store parameters for next update
        mPendingTotalPower = totalPower;
        mPendingTotalYieldDay = totalYieldDay;
        mPendingTotalYieldTotal = totalYieldTotal;
        mPendingIsprod = isprod;
        mPendingIp = ip;
        mPendingNetworkConnected = networkConnected;
        mPendingDeviceName = deviceName;
        return;
    }

    // Store parameters
    mPendingTotalPower = totalPower;
    mPendingTotalYieldDay = totalYieldDay;
    mPendingTotalYieldTotal = totalYieldTotal;
    mPendingIsprod = isprod;
    mPendingIp = ip;
    mPendingNetworkConnected = networkConnected;
    mPendingDeviceName = deviceName;
    mAsyncUpdateRequested = true;
    mAsyncStep = AsyncDisplayStep::CHECK_CHANGES;
    mAsyncStartTime = millis();
}

void DisplaySHARP::processAsyncUpdate() {
    if (!mAsyncUpdateRequested || mAsyncStep == AsyncDisplayStep::IDLE) {
        return;
    }

    switch(mAsyncStep) {
        case AsyncDisplayStep::IDLE:
            break;

        case AsyncDisplayStep::CHECK_CHANGES:
            if (checkForChanges()) {
                mAsyncStep = AsyncDisplayStep::CONTENT_RENDER;
            } else {
                resetAsyncState();
            }
            break;

        case AsyncDisplayStep::CONTENT_RENDER:
            renderContentOnly();
            mAsyncStep = AsyncDisplayStep::REFRESH_DISPLAY;
            break;

        case AsyncDisplayStep::REFRESH_DISPLAY: {
            #ifdef PLUGIN_DISPLAY_DEBUG
            Log.info("DEBUG: Starting blocking refresh...");
            #endif
            uint32_t refresh_start = millis();
            _display->refresh();
            uint32_t refresh_time = millis() - refresh_start;
            #ifdef PLUGIN_DISPLAY_DEBUG
            Log.info("DEBUG: Refresh took %lu ms\n", refresh_time);
            #endif
            mAsyncStep = AsyncDisplayStep::COMPLETE;
            break;
        }

        case AsyncDisplayStep::COMPLETE:
            resetAsyncState();
            break;
    }
}

bool DisplaySHARP::isAsyncUpdateActive() const {
    return mAsyncUpdateRequested && (mAsyncStep != AsyncDisplayStep::IDLE);
}

bool DisplaySHARP::checkForChanges() {
    bool hasChanges = false;

    // Get Energy Stats from App
    updateExtraInfoFromApp();

    // Update Hourly Chart Data
    updateHourlyData(mPendingTotalYieldDay);

    bool forceAll = mFirstDisplayAfterBoot ||
                   (mCachedTotalPower < 0) ||
                   (mCachedIp.length() == 0) ||
                   (mCachedIsprod == 255);

    // Rate Limiting: Minimum 500ms between updates
    uint32_t timeSinceLastUpdate = millis() - mLastDisplayUpdate;
    if (!forceAll && timeSinceLastUpdate < 500) {
        return false;
    }

    // Check header toggle (every 60 seconds)
    bool headerToggleTime = mPendingNetworkConnected && (millis() - mLastHeaderToggle > 60000);

    // Check header
    if (forceAll || hasStringChanged(mPendingIp, mCachedIp) ||
        (mPendingNetworkConnected != mCachedNetworkConnected) || headerToggleTime) {
        hasChanges = true;
        if (headerToggleTime) {
            mShowDeviceName = !mShowDeviceName;
            mLastHeaderToggle = millis();
        }
    }

    // Check power (1W tolerance)
    if (forceAll || hasValueChanged(mPendingTotalPower, mCachedTotalPower, 0.5f)) {
        hasChanges = true;
    }

    // Check daily energy (1Wh tolerance)
    if (forceAll || hasValueChanged(mPendingTotalYieldDay, mCachedTotalYieldDay, 0.5f)) {
        hasChanges = true;
    }

    // Check total energy (1kWh tolerance)
    if (forceAll || hasValueChanged(mPendingTotalYieldTotal, mCachedTotalYieldTotal, 0.5f)) {
        hasChanges = true;
    }

    // Check status
    if (forceAll || (mPendingIsprod != mCachedIsprod)) {
        hasChanges = true;
    }

    if (hasChanges) {
        _changed = true;
        mNeedCompleteUpdate = true;
        mLastDisplayUpdate = millis();
    }

    return hasChanges;
}

bool DisplaySHARP::shouldShowChart() const {
    uint32_t now = static_cast<uint32_t>(Timer.getTimestamp());
    if (now < 946684800) {  // Before year 2000? Then NTP is not synced yet
        return false;  // No chart mode with wrong time
    }

    // Switch every 10 seconds, but only when chart data is available
    #ifdef PLUGIN_DISPLAY_DEBUG
    Log.info("DEBUG: chartDisplayMode=%d, isInitialized=%d\n",
             mHourlyChart.chartDisplayMode, mHourlyChart.isInitialized);

    // Additionally: output values
    for (int i = 0; i < 24; i++) {
        if (mHourlyChart.currentHourlyValues[i] > 0) {
            Log.info("DEBUG: Hour %d has %.1f Wh\n", i, mHourlyChart.currentHourlyValues[i]);
        }
    }
    #endif

    uint32_t timeSinceSwitch = millis() - mHourlyChart.lastModeSwitch;
    bool timeToSwitch = (timeSinceSwitch > 10000);

    if (timeToSwitch) {
        const_cast<DisplaySHARP*>(this)->mHourlyChart.chartDisplayMode = !mHourlyChart.chartDisplayMode;
        const_cast<DisplaySHARP*>(this)->mHourlyChart.lastModeSwitch = millis();
    }

    return mHourlyChart.chartDisplayMode && mHourlyChart.isInitialized;
}

void DisplaySHARP::renderContentOnly() {
    if (!_display || !mNeedCompleteUpdate) return;

    // Update layout if rotation changed
    detectOrientation();
    updateLayoutRegions();

    // Logo mode for power saving
    if ((mPendingTotalPower == 0) && mEnPowerSave) {
        if (mRefreshState != RefreshStatus::LOGO_DISPLAYED) {
            renderLogoContentOnly();
            mRefreshState = RefreshStatus::LOGO_DISPLAYED;
            mCachedTotalPower = 0;
            mNeedCompleteUpdate = false;
        }
        return;
    }

    // Check if we have real data
    bool hasRealData = (mPendingTotalPower > 0) ||
                      (mPendingIsprod > 0) ||
                      (mPendingNetworkConnected) ||
                      (mPendingIp.length() > 0);

    bool needsFullRedraw = false;

    // Switch from logo to normal display OR first update after boot
    if (mRefreshState == RefreshStatus::LOGO_DISPLAYED || mFirstDisplayAfterBoot) {
        if (!hasRealData) {
            // No real data yet - keep logo, abort update
            mNeedCompleteUpdate = false;
            return;
        }

        // Real data available - complete rebuild
        _display->clearDisplay();
        mRefreshState = RefreshStatus::READY;
        mFirstDisplayAfterBoot = false;
        mStaticSymbolsDrawn = false;
        needsFullRedraw = true;
        mExtraInfoChanged = true;

    } else {
        // ANTI-FLICKER: Only clear areas that have changed
        if (hasValueChanged(mPendingTotalPower, mCachedTotalPower, 1.0f)) {
            _display->fillRect(mPowerRegion.x, mPowerRegion.y, mPowerRegion.width, mPowerRegion.height, WHITE);
        }
        if (hasValueChanged(mPendingTotalYieldDay, mCachedTotalYieldDay, 1.0f)) {
            uint16_t clearX = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 35 : 80;
            uint16_t clearW = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 205 : 300;
            _display->fillRect(clearX, mDailyRegion.y, clearW, mDailyRegion.height, WHITE);
        }
        if (hasValueChanged(mPendingTotalYieldTotal, mCachedTotalYieldTotal, 1.0f)) {
            uint16_t clearX = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 35 : 80;
            uint16_t clearW = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 205 : 300;
            _display->fillRect(clearX, mTotalRegion.y, clearW, mTotalRegion.height, WHITE);
        }
        if (mPendingIsprod != mCachedIsprod) {
            uint16_t clearX = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 35 : 80;
            uint16_t clearW = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 205 : 300;
            _display->fillRect(clearX, mStatusRegion.y, clearW, mStatusRegion.height, WHITE);
        }
        // Header and Footer have black background - always clear on changes
        if (hasStringChanged(mPendingIp, mCachedIp) || (mPendingNetworkConnected != mCachedNetworkConnected)) {
            _display->fillRect(mHeaderRegion.x, mHeaderRegion.y, mHeaderRegion.width, mHeaderRegion.height, WHITE);
        }
        // Clear footer on changes
        _display->fillRect(mFooterRegion.x, mFooterRegion.y, mFooterRegion.width, mFooterRegion.height, WHITE);
    }

    // ONE-TIME: Render all standard components (with adaptive regions)
    renderHeader();
    renderStaticSymbols();
    renderPower();
    renderDailyEnergy();
    renderTotalEnergy();
    renderStatus();

    // EXTRA: Only in Portrait Mode and only when needed
    if (mCurrentOrientation == DisplayOrientation::PORTRAIT) {
        // Check if chart mode changed or other changes are present
        static bool lastChartMode = false;
        bool chartModeChanged = (shouldShowChart() != lastChartMode);
        lastChartMode = shouldShowChart();

        if (mExtraInfoChanged || needsFullRedraw || chartModeChanged) {
            _display->fillRect(mExtraRegion.x, mExtraRegion.y, mExtraRegion.width, mExtraRegion.height, WHITE);
            renderExtraInfo();
            mExtraInfoChanged = false;
        }
    }

    // WiFi Signal automatically determined
    if (mPendingNetworkConnected) {
        mExtraInfo.wifiSignal = WiFi.RSSI();
    } else {
        mExtraInfo.wifiSignal = -999; // Offline marker
    }

    renderWifi();
    renderMqtt();
    renderFooter();

    // For first build with real data: Immediate refresh to avoid blank screen
    if (needsFullRedraw) {
        #ifdef PLUGIN_DISPLAY_DEBUG
        Log.info("DEBUG: First real data - immediate refresh to avoid blank screen");
        #endif
        _display->refresh();
        // Reset async state since we already refreshed
        mAsyncStep = AsyncDisplayStep::COMPLETE;
    }

    mNeedCompleteUpdate = false;
}

void DisplaySHARP::renderLogoContentOnly() {
    _display->clearDisplay();

    // Center logo (adaptive size based on orientation)
    uint16_t displayWidth = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 240 : 400;
    uint16_t displayHeight = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 400 : 240;

    int16_t logo_x = static_cast<int16_t>((displayWidth - 200) / 2);
    int16_t logo_y = static_cast<int16_t>((displayHeight - 200) / 2);

    drawInvertedBitmap(logo_x, logo_y, logo, 200, 200, BLACK);
}

void DisplaySHARP::renderBootLogo() {
    renderLogoContentOnly();
    _display->refresh(); // Blocking is OK at boot
}

void DisplaySHARP::renderHeader() {
    // Adaptive header with correct regions and fonts
    _display->fillRect(mHeaderRegion.x, mHeaderRegion.y, mHeaderRegion.width, mHeaderRegion.height, BLACK);

    _display->setTextColor(WHITE);
    _display->setFont(getHeaderFont());

    String headerText;
    if (!mPendingNetworkConnected) {
        headerText = STR_NO_WIFI;
    } else if (mShowDeviceName && mPendingDeviceName.length() > 0) {
        headerText = mPendingDeviceName;
    } else {
        headerText = mPendingIp;
    }

    snprintf(_fmtText, SHARP_MAX_TEXT_LEN, "%s", headerText.c_str());

    int16_t x1, y1;
    uint16_t w, h;
    _display->getTextBounds(_fmtText, 0, 0, &x1, &y1, &w, &h);

    int16_t text_x = static_cast<int16_t>((mHeaderRegion.width - w) / 2);
    int16_t text_y = static_cast<int16_t>(mHeaderRegion.y + mHeaderRegion.height - 7);

    _display->setCursor(text_x, text_y);
    _display->print(_fmtText);

    mCachedIp = mPendingIp;
    mCachedNetworkConnected = mPendingNetworkConnected;
}

void DisplaySHARP::renderStaticSymbols() {
    _display->setTextColor(BLACK);

    // Clear symbol area if needed
    if (!mStaticSymbolsDrawn) {
        uint16_t symbolAreaWidth = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 35 : 70;
        int16_t symbol_height = static_cast<int16_t>(mStatusRegion.y - mDailyRegion.y + 25);
        _display->fillRect(0, mDailyRegion.y, symbolAreaWidth, symbol_height, WHITE);
    }

    // Symbols with adaptive positions
    uint16_t symbol_y = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 7 : 3;
    int16_t daily_y = static_cast<int16_t>(mDailyRegion.y + symbol_y);
    int16_t total_y = static_cast<int16_t>(mTotalRegion.y + symbol_y);
    int16_t status_y = static_cast<int16_t>(mStatusRegion.y + symbol_y);

    // Smaller symbols in Portrait Mode
    drawInvertedBitmap(mSymbolX, daily_y, myToday, 30, 30, BLACK);
    drawInvertedBitmap(mSymbolX, total_y, mySigma, 30, 30, BLACK);
    drawInvertedBitmap(mSymbolX, status_y, mySun, 30, 30, BLACK);

    mStaticSymbolsDrawn = true;
}

void DisplaySHARP::renderPower() {
    formatPowerText(mPendingTotalPower, _fmtText, SHARP_MAX_TEXT_LEN);

    _display->setTextColor(BLACK);
    _display->setFont(getPowerFont());

    int16_t x1, y1;
    uint16_t w, h;
    _display->getTextBounds(_fmtText, 0, 0, &x1, &y1, &w, &h);

    int16_t text_x = static_cast<int16_t>(mPowerRegion.x + (mPowerRegion.width - w) / 2);
    int16_t text_y = static_cast<int16_t>(mPowerRegion.y +
                     ((mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 52 : 46));

    _display->setCursor(text_x, text_y);
    _display->print(_fmtText);

    mCachedTotalPower = mPendingTotalPower;
}

void DisplaySHARP::renderDailyEnergy() {
    bool useKilo;
    char energyText[20];
    formatEnergyText(mPendingTotalYieldDay, energyText, sizeof(energyText), useKilo);
    String unit = useKilo ? "kWh" : "Wh";

    _display->setTextColor(BLACK);
    _display->setFont(getEnergyFont());

    int16_t x1, y1;
    uint16_t w, h;
    _display->getTextBounds(energyText, 0, 0, &x1, &y1, &w, &h);

    int16_t number_x = static_cast<int16_t>((mDailyRegion.width - w) / 2);
    int16_t number_y = static_cast<int16_t>(mDailyRegion.y + mDailyRegion.height - 10);
    _display->setCursor(number_x, number_y);
    _display->print(energyText);

    // Right-aligned unit
    _display->setFont(getExtraUnitFont());
    _display->getTextBounds(unit.c_str(), 0, 0, &x1, &y1, &w, &h);
    int16_t unit_x = static_cast<int16_t>(mDailyRegion.width - w - mSymbolX - 2);
    int16_t unit_y = static_cast<int16_t>(mDailyRegion.y + mDailyRegion.height - 12);
    _display->setCursor(unit_x, unit_y);
    _display->print(unit);

    mCachedTotalYieldDay = mPendingTotalYieldDay;
}

void DisplaySHARP::renderTotalEnergy() {
    bool useMega = (mPendingTotalYieldTotal >= 10000);
    char energyText[20];
    if (useMega) {
        snprintf(energyText, sizeof(energyText), "%.2f", mPendingTotalYieldTotal / 1000.0f);
    } else {
        snprintf(energyText, sizeof(energyText), "%.0f", mPendingTotalYieldTotal);
    }
    String unit = useMega ? "MWh" : "kWh";

    _display->setTextColor(BLACK);
    _display->setFont(getEnergyFont());

    int16_t x1, y1;
    uint16_t w, h;
    _display->getTextBounds(energyText, 0, 0, &x1, &y1, &w, &h);

    int16_t number_x = static_cast<int16_t>((mTotalRegion.width - w) / 2);
    int16_t number_y = static_cast<int16_t>(mTotalRegion.y + mTotalRegion.height - 10);
    _display->setCursor(number_x, number_y);
    _display->print(energyText);

    // Right-aligned unit
    _display->setFont(getExtraUnitFont());
    _display->getTextBounds(unit.c_str(), 0, 0, &x1, &y1, &w, &h);
    int16_t unit_x = static_cast<int16_t>(mTotalRegion.width - w - mSymbolX - 2);
    int16_t unit_y = static_cast<int16_t>(mTotalRegion.y + mTotalRegion.height - 12);
    _display->setCursor(unit_x, unit_y);
    _display->print(unit);

    mCachedTotalYieldTotal = mPendingTotalYieldTotal;
}

void DisplaySHARP::renderStatus() {
    _display->setTextColor(BLACK);
    _display->setFont(getStatusFont());

    if (mPendingIsprod == 0) {
        snprintf(_fmtText, SHARP_MAX_TEXT_LEN, "Inverter %s", STR_OFFLINE);
    } else {
        snprintf(_fmtText, SHARP_MAX_TEXT_LEN, "%d Inverter %s", mPendingIsprod, STR_ONLINE);
    }

    int16_t x1, y1;
    uint16_t w, h;
    _display->getTextBounds(_fmtText, 0, 0, &x1, &y1, &w, &h);

    int16_t text_x = static_cast<int16_t>(15 + ((mStatusRegion.width - w) / 2));
    int16_t text_y = static_cast<int16_t>(mStatusRegion.y + 30);
    _display->setCursor(text_x, text_y);
    _display->print(_fmtText);

    mCachedIsprod = mPendingIsprod;
}

void DisplaySHARP::renderExtraInfo() {
    if (mCurrentOrientation != DisplayOrientation::PORTRAIT) {
        return; // Only available in Portrait
    }

    _display->setTextColor(BLACK);

    // Bar between Power and YieldDay
    int16_t balken_y = static_cast<int16_t>(mPowerRegion.y + mPowerRegion.height);
    _display->fillRect(mPowerRegion.x, balken_y, mPowerRegion.width, 3, BLACK);

    // Bar above Energy statistics
    _display->fillRect(mExtraRegion.x, mExtraRegion.y, mExtraRegion.width, 3, BLACK);

    // Switch between chart and normal display every 30 seconds
    if (shouldShowChart()) {
        renderHourlyChart();
    } else {
        renderNormalExtraInfo();  // Existing code in separate method
    }
}

void DisplaySHARP::renderNormalExtraInfo() {
    uint16_t lineHeight = 34;

    const uint16_t labelX = mSymbolX;
    const uint16_t centerX = 130;
    const uint16_t unitX = static_cast<uint16_t>(238 - mSymbolX);

    int16_t x1, y1;
    uint16_t w, h;

    // === WEEK ROW ===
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
    int16_t weekValueX = static_cast<int16_t>(centerX - w/2);
    _display->setCursor(weekValueX, weekY);
    _display->print(weekValue);

    _display->setFont(getExtraUnitFont());
    _display->getTextBounds("kWh", 0, 0, &x1, &y1, &w, &h);
    int16_t weekUnitX = static_cast<int16_t>(unitX - w);
    int16_t weekUnitY = static_cast<int16_t>(weekY - 2);
    _display->setCursor(weekUnitX, weekUnitY);
    _display->print("kWh");

    // === MONTH ROW ===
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
    int16_t monthValueX = static_cast<int16_t>(centerX - w/2);
    _display->setCursor(monthValueX, monthY);
    _display->print(monthValue);

    _display->setFont(getExtraUnitFont());
    _display->getTextBounds("kWh", 0, 0, &x1, &y1, &w, &h);
    int16_t monthUnitX = static_cast<int16_t>(unitX - w);
    int16_t monthUnitY = static_cast<int16_t>(monthY - 2);
    _display->setCursor(monthUnitX, monthUnitY);
    _display->print("kWh");

    // === YEAR ROW ===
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
    int16_t yearValueX = static_cast<int16_t>(centerX - w/2);
    _display->setCursor(yearValueX, yearY);
    _display->print(yearValue);

    _display->setFont(getExtraUnitFont());
    _display->getTextBounds("kWh", 0, 0, &x1, &y1, &w, &h);
    int16_t yearUnitX = static_cast<int16_t>(unitX - w);
    int16_t yearUnitY = static_cast<int16_t>(yearY - 2);
    _display->setCursor(yearUnitX, yearUnitY);
    _display->print("kWh");
}

// MAIN FUNCTION
void DisplaySHARP::renderHourlyChart() {
    // Early exit if chart mode not active
    if (!shouldShowChart()) {
        return;
    }

    // Set layout parameters
    mOptimizedChart.chartX = static_cast<uint16_t>(mSymbolX + 8);
    mOptimizedChart.chartY = static_cast<uint16_t>(mExtraRegion.y + 30);
    mOptimizedChart.chartWidth = static_cast<uint16_t>(mExtraRegion.width - 2 * mSymbolX);
    mOptimizedChart.chartHeight = OptimizedChartData::CHART_HEIGHT;

    // Get current hour
    time_t localTime = gTimezone.toLocal(Timer.getTimestamp());
    struct tm* timeinfo = localtime(&localTime);
    mOptimizedChart.currentHour = static_cast<uint8_t>(timeinfo->tm_hour);

    // Only recalculate when needed (Performance!)
    if (needsChartRecalculation()) {
        calculateChartData();
    }

    // Render in two phases
    renderChartBarsOnly();        // Fast bar rendering
    renderChartLabelsOptimized(); // Optimized text rendering without rotation
}

// CALCULATION: Pre-calculate all coordinates (non-blocking)
void DisplaySHARP::calculateChartData() {
    // SAFETY CHECK: Ensure we have valid chart dimensions
    if (mOptimizedChart.chartWidth == 0 || mOptimizedChart.chartHeight == 0) {
        #ifdef PLUGIN_DISPLAY_DEBUG
        Log.info("DEBUG: calculateChartData - Invalid chart dimensions, skipping");
        #endif
        return;
    }

    // Calculate bar width
    const uint16_t totalBarWidth = mOptimizedChart.chartWidth / OptimizedChartData::MAX_HOURS;
    const uint16_t barWidth = (totalBarWidth > OptimizedChartData::BAR_SPACING) ?
                             totalBarWidth - OptimizedChartData::BAR_SPACING : 1;

    // Calculate scaling - Protection against division by 0 AND garbage values
    if (mHourlyChart.maxValue <= 0.0f || mHourlyChart.maxValue > 100000.0f) {
        // Fallback: Calculate maxValue from actual data
        mHourlyChart.maxValue = 100.0f; // Reasonable default
        for (uint8_t i = 0; i < 24; i++) {
            if (mHourlyChart.currentHourlyValues[i] > mHourlyChart.maxValue) {
                mHourlyChart.maxValue = mHourlyChart.currentHourlyValues[i] * 1.1f;
            }
            if (mHourlyChart.previousHourlyValues[i] > mHourlyChart.maxValue) {
                mHourlyChart.maxValue = mHourlyChart.previousHourlyValues[i] * 1.1f;
            }
        }
        #ifdef PLUGIN_DISPLAY_DEBUG
        Log.info("DEBUG: calculateChartData - Recalculated maxValue to %.1f", mHourlyChart.maxValue);
        #endif
    }

    mOptimizedChart.scale = static_cast<float>(mOptimizedChart.chartHeight - 2) / mHourlyChart.maxValue;

    // Calculate all bars in one pass
    for (uint8_t hour = 0; hour < OptimizedChartData::MAX_HOURS; ++hour) {
        OptimizedChartData::BarData& bar = mOptimizedChart.bars[hour];

        // Base coordinates
        bar.x = mOptimizedChart.chartX + hour * (barWidth + OptimizedChartData::BAR_SPACING);
        bar.baseY = mOptimizedChart.chartY + mOptimizedChart.chartHeight - 1;
        bar.barWidth = barWidth;

        // Copy data values
        bar.value = mHourlyChart.currentHourlyValues[hour];
        bar.prevValue = mHourlyChart.previousHourlyValues[hour];
        bar.hasValue = (bar.value > 0.0f);
        bar.hasPrevValue = (bar.prevValue > 0.0f);
        bar.needsRedraw = true;  // For selective updates later

        // Calculate current values
        if (bar.hasValue) {
            bar.currentHeight = static_cast<uint16_t>(bar.value * mOptimizedChart.scale);
            // Bounds checking
            if (bar.currentHeight > mOptimizedChart.chartHeight - 2) {
                bar.currentHeight = mOptimizedChart.chartHeight - 2;
            }
            if (bar.currentHeight < 1) {
                bar.currentHeight = 1;
            }
            bar.currentY = mOptimizedChart.chartY + mOptimizedChart.chartHeight - bar.currentHeight;
        } else {
            bar.currentHeight = 0;
            bar.currentY = bar.baseY;
        }

        // Calculate previous day values
        if (bar.hasPrevValue) {
            bar.prevHeight = static_cast<uint16_t>(bar.prevValue * mOptimizedChart.scale);
            // Bounds checking
            if (bar.prevHeight > mOptimizedChart.chartHeight - 2) {
                bar.prevHeight = mOptimizedChart.chartHeight - 2;
            }
            if (bar.prevHeight < 1) {
                bar.prevHeight = 1;
            }
            bar.prevY = mOptimizedChart.chartY + mOptimizedChart.chartHeight - bar.prevHeight;
        } else {
            bar.prevHeight = 0;
            bar.prevY = bar.baseY;
        }
    }

    mOptimizedChart.isCalculated = true;
    mOptimizedChart.lastCalculation = millis();
}

// RENDERING: Only draw bars (very fast)
void DisplaySHARP::renderChartBarsOnly() {
    if (!mOptimizedChart.isCalculated) {
        return;
    }

    for (uint8_t hour = 0; hour < OptimizedChartData::MAX_HOURS; ++hour) {
        const OptimizedChartData::BarData& bar = mOptimizedChart.bars[hour];

        // Base bar for all hours (1 pixel high)
        _display->drawRect(bar.x, bar.baseY, bar.barWidth, 1, BLACK);

        // Previous day bar (unfilled/outline)
        if (bar.hasPrevValue) {
            _display->drawRect(bar.x, bar.prevY, bar.barWidth, bar.prevHeight, BLACK);
        }

        // Current bar (filled)
        if (bar.hasValue) {
            if (bar.hasPrevValue) {
                // Fill previous day area with white
                _display->fillRect(bar.x + 1, bar.prevY + 1,
                                 bar.barWidth - 2, bar.prevHeight - 2, WHITE);
            }
            // Draw current value on top
            _display->fillRect(bar.x, bar.currentY, bar.barWidth, bar.currentHeight, BLACK);
        }

        // Highlight current hour
        if (hour == mOptimizedChart.currentHour) {
            _display->fillTriangle(bar.x, bar.baseY + 7,
                                 bar.x + 6, bar.baseY + 7,
                                 bar.x + 3, bar.baseY + 4, BLACK);
        }
    }
}

// TEXT-RENDERING: Without display rotation (PERFORMANCE BOOST!)
void DisplaySHARP::renderChartLabelsOptimized() {
    if (!mOptimizedChart.isCalculated) {
        return;
    }

    _display->setFont(nullptr);  // System font
    _display->setTextSize(1);
    _display->setTextColor(BLACK);

    // Text for all bars - WITHOUT rotation calls!
    for (uint8_t hour = 0; hour < OptimizedChartData::MAX_HOURS; ++hour) {
        const OptimizedChartData::BarData& bar = mOptimizedChart.bars[hour];

        // Only if value present
        if (!bar.hasValue && !bar.hasPrevValue) {
            continue;
        }

        // Determine value for display
        float displayValue = bar.hasValue ? bar.value : bar.prevValue;

        // Format in local buffer (stack, not heap!)
        char valueText[6];  // Max: "9999\0"
        snprintf(valueText, sizeof(valueText), "%4.0f", displayValue);

        // Coordinate transformation WITHOUT display rotation
        // Portrait-Mode transformation: x_new = displayHeight - originalY, y_new = originalX
        int16_t transformedX = 400 - (bar.baseY - 65);  // Above the chart
        int16_t transformedY = bar.x;                   // Bar X position

        // Bounds checking for transformed coordinates
        if (transformedX >= 0 && transformedX < 240 &&
            transformedY >= 0 && transformedY < 400 - 24) {  // -24 for text width

            // IMPORTANT: Temporary rotation only for this text block
            uint8_t oldRotation = _display->getRotation();
            _display->setRotation((oldRotation + 3) % 4);

            _display->setCursor(transformedX, transformedY);
            _display->print(valueText);

            _display->setRotation(oldRotation);
        }
    }
}

// HELPER FUNCTION: Check if recalculation is needed
bool DisplaySHARP::needsChartRecalculation() const {
    // First calculation
    if (!mOptimizedChart.isCalculated) {
        return true;
    }

    // After layout changes
    if (mNeedCompleteUpdate) {
        return true;
    }

    // On data changes (check max every 5 seconds)
    uint32_t timeSinceLastCalc = millis() - mOptimizedChart.lastCalculation;
    if (timeSinceLastCalc > 5000) {
        return true;
    }

    return false;
}

void DisplaySHARP::updateHourlyData(float currentYieldDay) {
    // Check NTP synchronization - Use uint32_t for Year 2038 safety
    uint32_t now = static_cast<uint32_t>(Timer.getTimestamp());
    if (now < 946684800) {  // Before year 2000? Then NTP is not synced yet
        #ifdef PLUGIN_DISPLAY_DEBUG
        Log.info("DEBUG: Waiting for NTP sync before collecting hourly data (timestamp: %lu)", now);
        #endif
        return;
    }

    if (!mHourlyChart.isInitialized) {
        mHourlyChart.lastYieldDay = currentYieldDay;
        mHourlyChart.isInitialized = true;
        Log.info("DEBUG: HourlyChart initialized after NTP sync");
        return;
    }

    #ifdef PLUGIN_DISPLAY_DEBUG
    Log.info("DEBUG: updateHourlyData called with YieldDay=%.1f, lastYieldDay=%.1f, initialized=%d",
             currentYieldDay, mHourlyChart.lastYieldDay, mHourlyChart.isInitialized);
    #endif

    // Get current hour via real RTC
    time_t localTime = gTimezone.toLocal(Timer.getTimestamp());
    struct tm* timeinfo = localtime(&localTime);
    uint8_t currentHour = static_cast<uint8_t>(timeinfo->tm_hour);

    // Calculate hourly difference
    float hourlyDiff = currentYieldDay - mHourlyChart.lastYieldDay;

    if (hourlyDiff > 0 && hourlyDiff < 10000) {  // Plausibility check
        mHourlyChart.currentHourlyValues[currentHour] += hourlyDiff;

        // Update maximum value for scaling
        for (int i = 0; i < 24; i++) {
            if (mHourlyChart.currentHourlyValues[i] > mHourlyChart.maxValue) {
                mHourlyChart.maxValue = mHourlyChart.currentHourlyValues[i] * 1.1f;  // 10% buffer
            }
            if (mHourlyChart.previousHourlyValues[i] > mHourlyChart.maxValue) {
                mHourlyChart.maxValue = mHourlyChart.previousHourlyValues[i] * 1.1f;
            }
        }

        #ifdef PLUGIN_DISPLAY_DEBUG
        Log.info("DEBUG: Added %.1f Wh to current hour %d", hourlyDiff, currentHour);
        #endif
    }

    mHourlyChart.lastYieldDay = currentYieldDay;
    mHourlyChart.currentHour = currentHour;

    // Midnight check (delayed)
    checkMidnightReset();
}

void DisplaySHARP::checkMidnightReset() {
    // Real time check for midnight reset
    time_t localTime = gTimezone.toLocal(Timer.getTimestamp());
    struct tm* timeinfo = localtime(&localTime);

    // Check if it's just after midnight (00:00 - 00:02)
    bool isAfterMidnight = (timeinfo->tm_hour == 0 && timeinfo->tm_min <= 2);

    static bool midnightResetDone = false;

    if (isAfterMidnight && !midnightResetDone) {
        // Additionally wait 60 seconds to ensure other midnight tickers are through
        static uint32_t midnightDetectedTime = 0;
        if (midnightDetectedTime == 0) {
            midnightDetectedTime = millis();
        } else if (millis() - midnightDetectedTime > 60000) {
            // Perform reset
            #ifdef PLUGIN_DISPLAY_DEBUG
            Log.info("DEBUG: HourlyChart - Performing midnight reset");
            #endif

            for (int i = 0; i < 24; i++) {
                mHourlyChart.previousHourlyValues[i] = mHourlyChart.currentHourlyValues[i];
                mHourlyChart.currentHourlyValues[i] = 0.0f;
            }
            mHourlyChart.lastYieldDay = 0.0f;  // YieldDay should also be 0 at midnight
            midnightResetDone = true;
            midnightDetectedTime = 0;
            mExtraInfoChanged = true;  // Request chart update
        }
    } else if (!isAfterMidnight) {
        // Reset flag when we're no longer in the midnight zone
        midnightResetDone = false;
    }
}

void DisplaySHARP::renderWifi() {
    uint16_t wifiY = static_cast<uint16_t>(mWifiRegion.y + 24);

    // Helper variables for text positioning
    int16_t x1, y1;
    uint16_t w, h;

    // Layout parameters for 3-column arrangement
    const uint16_t labelX = mSymbolX;                               // Left aligned
    const uint16_t centerX = 130;                                   // Center for values
    const uint16_t unitX =  static_cast<uint16_t>(238 - mSymbolX);  // Right aligned for units

    if (mCurrentOrientation == DisplayOrientation::PORTRAIT) {
        _display->fillRect(mWifiRegion.x, mWifiRegion.y, mWifiRegion.width, mWifiRegion.height, WHITE);

        // Label "WiFi:" left aligned
        _display->setFont(getExtraFont());
        _display->setCursor(labelX, wifiY);
        _display->print("WiFi:");

        // Draw graphical signal bars
        int16_t barsX = static_cast<int16_t>(centerX - 45);  // left centered
        int16_t barsY = static_cast<int16_t>(wifiY - 16);    // Above baseline
        drawWifiSignalBars(barsX, barsY, mExtraInfo.wifiSignal);

        // Value right centered
        char wifiValue[16];
        if (mExtraInfo.wifiSignal != -999) {
            snprintf(wifiValue, sizeof(wifiValue), "%d", mExtraInfo.wifiSignal);
        } else {
            snprintf(wifiValue, sizeof(wifiValue), "---");
        }

        _display->getTextBounds(wifiValue, 0, 0, &x1, &y1, &w, &h);
        int16_t wifiValueX = static_cast<int16_t>(centerX - w/2 + 20);
        _display->setCursor(wifiValueX, wifiY);
        _display->print(wifiValue);

        // Unit "dBm" right aligned
        _display->setFont(getExtraUnitFont());
        _display->getTextBounds("dBm", 0, 0, &x1, &y1, &w, &h);
        int16_t wifiUnitX = static_cast<int16_t>(unitX - w);
        int16_t wifiUnitY = static_cast<int16_t>(wifiY - 3);
        _display->setCursor(wifiUnitX, wifiUnitY);
        _display->print("dBm");
    } else {
        // Draw graphical signal bars
        int16_t barsX = static_cast<int16_t>(mWifiRegion.x + 12);  // Left aligned next to Power
        int16_t barsY = static_cast<int16_t>(mWifiRegion.y + 10);  // Above baseline
        drawWifiSignalBars(barsX, barsY, mExtraInfo.wifiSignal);
    }
}

void DisplaySHARP::renderMqtt() {
    if (mCurrentOrientation != DisplayOrientation::LANDSCAPE) {
        return; // Nur im Landscape verfügbar
    }

    // MQTT Status über App Interface abrufen
    bool mqttConnected = mApp ? mApp->getMqttIsConnected() : false;

    int16_t mqttX = static_cast<int16_t>(mMqttRegion.x + 10);  // Links positioniert
    int16_t mqttY = static_cast<int16_t>(mMqttRegion.y + 10);
    int16_t textX = static_cast<int16_t>(mMqttRegion.x + 13);
    int16_t textY = static_cast<int16_t>(mMqttRegion.y + 13);

    if (mqttConnected) {
        _display->drawRect(mqttX, mqttY, 29, 13, BLACK);
        _display->setFont(nullptr);
        _display->setTextSize(1);
        _display->setTextColor(BLACK);
        _display->setCursor(textX, textY);
        _display->print("MQTT");
    } else {
        _display->fillRect(mqttX, mqttY, 29, 13, WHITE);
    }
}

void DisplaySHARP::renderFooter() {
    bool currentHasProduction = (mPendingIsprod > 0) && (mPendingTotalPower > 0);

    // Inverted footer
    _display->fillRect(mFooterRegion.x, mFooterRegion.y, mFooterRegion.width, mFooterRegion.height, BLACK);

    _display->setTextColor(WHITE);
    _display->setFont(getFooterFont());

    uint32_t now = static_cast<uint32_t>(Timer.getTimestamp());
    bool ntpSynced = (now >= 946684800); // After year 2000

    // Footer logic with NTP check
    if (currentHasProduction && ntpSynced) {
        // Priority 1: Timestamp when active production AND time is synced
        snprintf(_fmtText, SHARP_MAX_TEXT_LEN, "%s", ah::getDateTimeStr(gTimezone.toLocal(Timer.getTimestamp())).c_str());
    } else if (_changed && ntpSynced) {
        // Priority 2: Timestamp when data changed AND time is synced
        snprintf(_fmtText, SHARP_MAX_TEXT_LEN, "%s", ah::getDateTimeStr(gTimezone.toLocal(Timer.getTimestamp())).c_str());
    } else {
        // Priority 3: Version when no production/changes OR time not synced
        snprintf(_fmtText, SHARP_MAX_TEXT_LEN, "%s: %s", STR_VERSION, VERSION_STRING);
    }

    int16_t x1, y1;
    uint16_t w, h;
    _display->getTextBounds(_fmtText, 0, 0, &x1, &y1, &w, &h);

    int16_t text_x = static_cast<int16_t>((mFooterRegion.width - w) / 2);
    int16_t text_y = static_cast<int16_t>(mFooterRegion.y + mFooterRegion.height - 7);

    _display->setCursor(text_x, text_y);
    _display->print(_fmtText);

    mCachedHasProduction = currentHasProduction;
}

// Helper functions
void DisplaySHARP::drawInvertedBitmap(int16_t x, int16_t y, const uint8_t bitmap[], int16_t w, int16_t h, uint16_t color) {
    int16_t byteWidth = static_cast<int16_t>((w + 7) / 8);
    uint8_t byte = 0;

    for (int16_t j = 0; j < h; j++) {
        for (int16_t i = 0; i < w; i++) {
            if (i & 7) {
                byte = static_cast<uint8_t>(byte << 1);
            } else {
                byte = pgm_read_byte(&bitmap[j * byteWidth + i / 8]);
            }
            if (!(byte & 0x80)) {
                int16_t pixel_x = static_cast<int16_t>(x + i);
                int16_t pixel_y = static_cast<int16_t>(y + j);
                _display->drawPixel(pixel_x, pixel_y, color);
            }
        }
    }
}

bool DisplaySHARP::hasValueChanged(float newValue, float& cachedValue, float threshold) {
    if (cachedValue < 0) {
        cachedValue = newValue;
        return true;
    }

    if (fabs(newValue - cachedValue) >= threshold) {
        return true;
    }

    return false;
}

bool DisplaySHARP::hasStringChanged(const String& newValue, String& cachedValue) {
    if (cachedValue.length() == 0) {
        cachedValue = newValue;
        return true;
    }

    if (newValue != cachedValue) {
        return true;
    }
    return false;
}

void DisplaySHARP::formatPowerText(float power, char* buffer, size_t bufferSize) {
    if (power >= 10000) {
        snprintf(buffer, bufferSize, "%.1f kW", power / 1000.0f);
    } else {
        snprintf(buffer, bufferSize, "%.0f W", power);
    }
}

void DisplaySHARP::formatEnergyText(float energy, char* buffer, size_t bufferSize, bool& useKilo) {
    useKilo = (energy >= 10000);
    if (useKilo) {
        snprintf(buffer, bufferSize, "%.1f", energy / 1000.0f);
    } else {
        snprintf(buffer, bufferSize, "%.0f", energy);
    }
}

void DisplaySHARP::resetAsyncState() {
    mAsyncStep = AsyncDisplayStep::IDLE;
    mAsyncUpdateRequested = false;
    _changed = false;
    mNeedCompleteUpdate = false;
}

// NEW METHOD: Get Energy Stats from App via IApp Interface
void DisplaySHARP::updateExtraInfoFromApp() {
    if (!mApp) {
        // Fallback: No App reference available
        mExtraInfo.hasExtraData = false;
        return;
    }

    // Get Energy Stats via IApp Interface
    mExtraInfo.weeklyYield = 0; //mApp->getWeeklyEnergy();
    mExtraInfo.monthlyYield = 0; //mApp->getMonthlyEnergy();
    mExtraInfo.yearlyYield = 0; //mApp->getYearlyEnergy();
    mExtraInfo.hasExtraData = 0; //mApp->isEnergyStatsInitialized();

    // Check if something has changed
    static float lastWeekly = -1;
    static float lastMonthly = -1;
    static float lastYearly = -1;

    if (lastWeekly != mExtraInfo.weeklyYield ||
        lastMonthly != mExtraInfo.monthlyYield ||
        lastYearly != mExtraInfo.yearlyYield) {
        mExtraInfoChanged = true;
        lastWeekly = mExtraInfo.weeklyYield;
        lastMonthly = mExtraInfo.monthlyYield;
        lastYearly = mExtraInfo.yearlyYield;
    }
}

// Implementation of graphical WiFi bars
void DisplaySHARP::drawWifiSignalBars(int16_t x, int16_t y, int16_t rssi) {
    const uint16_t barWidth = 6;    // Width of a bar
    const uint16_t barSpacing = 1;  // Space between bars
    const uint16_t maxHeight = 16;  // Maximum height

    // 4 bars with different heights
    uint16_t heights[4] = {4, 8, 12, 16};  // Ascending heights

    // Determine how many bars should be filled
    uint8_t activeBars = 0;
    if (rssi >= -50) activeBars = 4;      // Excellent
    else if (rssi >= -60) activeBars = 3; // Good
    else if (rssi >= -70) activeBars = 2; // Fair
    else if (rssi >= -80) activeBars = 1; // Poor
    else activeBars = 0;                  // No signal

    // Draw bars
    for (uint8_t i = 0; i < 4; i++) {
        int16_t barX = static_cast<int16_t>(x + i * (barWidth + barSpacing));
        int16_t barY = static_cast<int16_t>(y + maxHeight - heights[i]);  // From bottom to top

        if (i < activeBars) {
            // Active bar - filled
            _display->fillRect(barX, barY, barWidth, heights[i], BLACK);
        } else {
            // Inactive bar - outline only
            _display->drawRect(barX, barY, barWidth, heights[i], BLACK);
        }
    }
}

#endif  // ESP32
