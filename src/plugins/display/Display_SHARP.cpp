//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_DISPLAY)

#if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SHARP)

#include "Display_SHARP.h"

#if defined(ESP32)
#include "../../utils/helper.h"
#include "../../utils/Scheduler.hpp"
#include "imagedata.h"
#include "../../defines.h"
#include "../../version.h"
#include "../plugin_lang.h"
// Für IApp-Interface Zugriff
#include "../../appInterface.h"

// LANDSCAPE Layout (400x240) - Wie bisher
const DisplaySHARP::DisplayRegion DisplaySHARP::HEADER_REGION_LANDSCAPE = {0, 0, 400, 30};
const DisplaySHARP::DisplayRegion DisplaySHARP::MQTT_REGION_LANDSCAPE = {0, 30, 50, 60};
const DisplaySHARP::DisplayRegion DisplaySHARP::POWER_REGION_LANDSCAPE = {50, 30, 300, 60};
const DisplaySHARP::DisplayRegion DisplaySHARP::WIFI_REGION_LANDSCAPE = {350, 30, 50, 60};
const DisplaySHARP::DisplayRegion DisplaySHARP::DAILY_REGION_LANDSCAPE = {0, 90, 400, 40};
const DisplaySHARP::DisplayRegion DisplaySHARP::TOTAL_REGION_LANDSCAPE = {0, 130, 400, 40};
const DisplaySHARP::DisplayRegion DisplaySHARP::STATUS_REGION_LANDSCAPE = {0, 170, 400, 40};
const DisplaySHARP::DisplayRegion DisplaySHARP::FOOTER_REGION_LANDSCAPE = {0, 210, 400, 30};

// PORTRAIT Layout (240x400) - Neues Layout!
const DisplaySHARP::DisplayRegion DisplaySHARP::HEADER_REGION_PORTRAIT = {0, 0, 240, 25};
const DisplaySHARP::DisplayRegion DisplaySHARP::POWER_REGION_PORTRAIT = {0, 25, 240, 70};
// dawischen 3 Pixel Platz für dünnen Balken (wird mit renderExtraInfo() gezeichnet
const DisplaySHARP::DisplayRegion DisplaySHARP::DAILY_REGION_PORTRAIT = {0, 98, 240, 45};
const DisplaySHARP::DisplayRegion DisplaySHARP::TOTAL_REGION_PORTRAIT = {0, 143, 240, 45};
const DisplaySHARP::DisplayRegion DisplaySHARP::STATUS_REGION_PORTRAIT = {0, 188, 240, 45};
const DisplaySHARP::DisplayRegion DisplaySHARP::EXTRA_REGION_PORTRAIT = {0, 233, 240, 108};
const DisplaySHARP::DisplayRegion DisplaySHARP::WIFI_REGION_PORTRAIT = {0, 341, 240, 34};
const DisplaySHARP::DisplayRegion DisplaySHARP::FOOTER_REGION_PORTRAIT = {0, 375, 240, 25};

// Symbol-Positionen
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
    , mPendingWifiSignal{-99}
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

    // Extra-Info initialisieren
    mExtraInfo.weeklyYield = 0;
    mExtraInfo.monthlyYield = 0;
    mExtraInfo.yearlyYield = 0;
    mExtraInfo.wifiSignal = -99;
    mExtraInfo.hasExtraData = false;

    // Hourly Chart initialisieren
    initializeHourlyChart();
}

void DisplaySHARP::init(uint8_t _SCK, uint8_t _MOSI, uint8_t _CS) {
    _display = new Adafruit_SharpMem(_SCK, _MOSI, _CS, 400, 240);
    _display->begin();
    _display->setRotation(mDisplayRotation);
    _display->clearDisplay();

    // Layout für initiale Rotation setzen
    detectOrientation();
    updateLayoutRegions();

    // Boot-Logo anzeigen
    renderBootLogo();
}

void DisplaySHARP::config(uint8_t rotation, bool enPowerSave) {
    mDisplayRotation = rotation;
    mEnPowerSave = enPowerSave;
    if (_display) {
        _display->setRotation(mDisplayRotation);
    }

    // Layout-Regions basierend auf neuer Rotation aktualisieren
    detectOrientation();
    updateLayoutRegions();
}

void DisplaySHARP::setApp(IApp* appPtr) {
    mApp = appPtr;
}

void DisplaySHARP::initializeHourlyChart() {
    // Alle Werte auf 0 setzen
    for (int i = 0; i < 24; i++) {
        mHourlyChart.currentHourlyValues[i] = 0.0f;
        mHourlyChart.previousHourlyValues[i] = 0.0f;
    }
    mHourlyChart.maxValue = 10.0f;  // Startwert 10Wh
    mHourlyChart.currentHour = 0;
    mHourlyChart.lastYieldDay = 0.0f;
    mHourlyChart.isInitialized = false;
    mHourlyChart.lastMidnightCheck = 0;
    mHourlyChart.chartDisplayMode = false;
    mHourlyChart.lastModeSwitch = millis();
}

void DisplaySHARP::detectOrientation() {
    DisplayOrientation oldOrientation = mCurrentOrientation;

    // Rotation 0° (0) und 180° (2) = Landscape
    // Rotation 90° (1) und 270° (3) = Portrait
    if (mDisplayRotation == 1 || mDisplayRotation == 3) {
        mCurrentOrientation = DisplayOrientation::PORTRAIT;
    } else {
        mCurrentOrientation = DisplayOrientation::LANDSCAPE;
    }

    if (oldOrientation != mCurrentOrientation) {
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "SHARP: Display orientation changed to: %s\n",
                      (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? "PORTRAIT" : "LANDSCAPE");
        #endif
        mNeedCompleteUpdate = true;
        mFirstDisplayAfterBoot = true; // Kompletter Neuaufbau bei Orientation-Wechsel
    }
}

void DisplaySHARP::updateLayoutRegions() {
    if (mCurrentOrientation == DisplayOrientation::PORTRAIT) {
        // Portrait Layout verwenden (240x400)
        mHeaderRegion = HEADER_REGION_PORTRAIT;
        mPowerRegion = POWER_REGION_PORTRAIT;
        mDailyRegion = DAILY_REGION_PORTRAIT;
        mTotalRegion = TOTAL_REGION_PORTRAIT;
        mStatusRegion = STATUS_REGION_PORTRAIT;
        mExtraRegion = EXTRA_REGION_PORTRAIT;
        mMqttRegion = {0, 0, 0, 0};  // Nicht verfügbar im Portrait
        mWifiRegion = WIFI_REGION_PORTRAIT;
        mFooterRegion = FOOTER_REGION_PORTRAIT;
        mSymbolX = SYMBOL_X_PORTRAIT;
    } else {
        // Landscape Layout verwenden (400x240)
        mHeaderRegion = HEADER_REGION_LANDSCAPE;
        mPowerRegion = POWER_REGION_LANDSCAPE;
        mDailyRegion = DAILY_REGION_LANDSCAPE;
        mTotalRegion = TOTAL_REGION_LANDSCAPE;
        mStatusRegion = STATUS_REGION_LANDSCAPE;
        mExtraRegion = {0, 0, 0, 0};  // Nicht verfügbar im Landscape
        mMqttRegion = MQTT_REGION_LANDSCAPE;
        mWifiRegion = WIFI_REGION_LANDSCAPE;
        mFooterRegion = FOOTER_REGION_LANDSCAPE;
        mSymbolX = SYMBOL_X_LANDSCAPE;
    }

    // Cache zurücksetzen für Layout-Wechsel
    mStaticSymbolsDrawn = false;
}

// Font-Auswahl je nach Orientation
const GFXfont* DisplaySHARP::getPowerFont() {
    return &FreeSansBold24pt7b; // Gleich groß in beiden Modi
}

const GFXfont* DisplaySHARP::getEnergyFont() {
    return &FreeSans18pt7b; // Gleich groß in beiden Modi
}

const GFXfont* DisplaySHARP::getHeaderFont() {
    return (mCurrentOrientation == DisplayOrientation::PORTRAIT) ?
           &FreeSansBold9pt7b : &FreeSans12pt7b; // Kleiner im Portrait
}

const GFXfont* DisplaySHARP::getStatusFont() {
    return (mCurrentOrientation == DisplayOrientation::PORTRAIT) ?
           &FreeSans12pt7b : &FreeSans18pt7b; // kleiner im Portrait
}

const GFXfont* DisplaySHARP::getFooterFont() {
    return (mCurrentOrientation == DisplayOrientation::PORTRAIT) ?
           &FreeSansBold9pt7b : &FreeSans12pt7b; // Kleiner im Portrait
}

const GFXfont* DisplaySHARP::getExtraFont() {
    return &FreeSans12pt7b; // Mittlere Schrift für Extra-Infos
}

const GFXfont* DisplaySHARP::getExtraUnitFont() {
    return &FreeSans9pt7b; // Kleine Schrift für Einheiten
}

void DisplaySHARP::setExtraInfo(float weekly, float monthly, float yearly, int16_t wifiSignal) {
    mExtraInfo.weeklyYield = weekly;
    mExtraInfo.monthlyYield = monthly;
    mExtraInfo.yearlyYield = yearly;
    mExtraInfo.wifiSignal = wifiSignal;
    mExtraInfo.hasExtraData = true;
    mExtraInfoChanged = true; // Update anfordern
}

void DisplaySHARP::requestAsyncUpdate(float totalPower, float totalYieldDay, float totalYieldTotal,
                                     uint8_t isprod, String ip, bool networkConnected, String deviceName, int8_t wifiRssi) {
    if (mAsyncStep != AsyncDisplayStep::IDLE) {
        // Parameter für nächstes Update speichern
        mPendingTotalPower = totalPower;
        mPendingTotalYieldDay = totalYieldDay;
        mPendingTotalYieldTotal = totalYieldTotal;
        mPendingIsprod = isprod;
        mPendingIp = ip;
        mPendingNetworkConnected = networkConnected;
        mPendingDeviceName = deviceName;
        mPendingWifiSignal = wifiRssi;
        return;
    }

    // Parameter speichern
    mPendingTotalPower = totalPower;
    mPendingTotalYieldDay = totalYieldDay;
    mPendingTotalYieldTotal = totalYieldTotal;
    mPendingIsprod = isprod;
    mPendingIp = ip;
    mPendingNetworkConnected = networkConnected;
    mPendingDeviceName = deviceName;
    mPendingWifiSignal = wifiRssi;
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
            #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
            Log.info(DebugPrint::Function::Display, "SHARP: Starting blocking refresh...");
            unsigned long refresh_start = millis();
            #endif

            _display->refresh();

            #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
            unsigned long refresh_time = millis() - refresh_start;
            Log.info(DebugPrint::Function::Display, "SHARP: Refresh took %lu ms\n", refresh_time);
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

    // Energy Stats von App abrufen
    updateExtraInfoFromApp();

    // Hourly Chart Data aktualisieren
    updateHourlyData(mPendingTotalYieldDay);

    if (mPendingNetworkConnected) {
        mExtraInfo.wifiSignal = mPendingWifiSignal;
    } else {
        mExtraInfo.wifiSignal = -99;
    }

    bool forceAll = mFirstDisplayAfterBoot ||
                   (mCachedTotalPower < 0) ||
                   (mCachedIp.length() == 0) ||
                   (mCachedIsprod == 255);

    // Rate Limiting: Mindestens 500ms zwischen Updates
    uint32_t timeSinceLastUpdate = millis() - mLastDisplayUpdate;
    if (!forceAll && timeSinceLastUpdate < 500) {
        return false;
    }

    // Header-Toggle prüfen (alle 60 Sekunden)
    bool headerToggleTime = mPendingNetworkConnected && (millis() - mLastHeaderToggle > 60000);

    // Header prüfen
    if (forceAll || hasStringChanged(mPendingIp, mCachedIp) ||
        (mPendingNetworkConnected != mCachedNetworkConnected) || headerToggleTime) {
        hasChanges = true;
        if (headerToggleTime) {
            mShowDeviceName = !mShowDeviceName;
            mLastHeaderToggle = millis();
        }
    }

    // Power prüfen (1W Toleranz)
    if (forceAll || hasValueChanged(mPendingTotalPower, mCachedTotalPower, 1.0f)) {
        hasChanges = true;
    }

    // Daily Energy prüfen (1Wh Toleranz)
    if (forceAll || hasValueChanged(mPendingTotalYieldDay, mCachedTotalYieldDay, 1.0f)) {
        hasChanges = true;
    }

    // Total Energy prüfen (1kWh Toleranz)
    if (forceAll || hasValueChanged(mPendingTotalYieldTotal, mCachedTotalYieldTotal, 1.0f)) {
        hasChanges = true;
    }

    // Status prüfen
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
    // NTP-Synchronisation prüfen
    time_t now = Timer.getTimestamp();
    if (now < 946684800) {  // Vor Jahr 2000? Dann ist NTP noch nicht sync
        return false;  // Kein Chart-Modus bei falscher Zeit
    }

    // Alle 10 Sekunden wechseln, aber nur wenn Chart-Daten verfügbar sind

    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
    Log.info(DebugPrint::Function::Display, "SHARP: chartDisplayMode=%d, isInitialized=%d\n",
                  mHourlyChart.chartDisplayMode, mHourlyChart.isInitialized);

    // Zusätzlich: Werte ausgeben
    for (int i = 0; i < 24; i++) {
        if (mHourlyChart.currentHourlyValues[i] > 0) {
            Log.info(DebugPrint::Function::Display, "SHARP: Hour %d has %.1f Wh\n", i, mHourlyChart.currentHourlyValues[i]);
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

    // Layout aktualisieren falls Rotation geändert wurde
    detectOrientation();
    updateLayoutRegions();

    // Logo-Modus für Energiesparen
    if ((mPendingTotalPower == 0) && mEnPowerSave) {
        if (mRefreshState != RefreshStatus::LOGO_DISPLAYED) {
            renderLogoContentOnly();
            mRefreshState = RefreshStatus::LOGO_DISPLAYED;
            mCachedTotalPower = 0;
            mNeedCompleteUpdate = false;
        }
        return;
    }

    // Prüfung ob wir echte Daten haben
    bool hasRealData = (mPendingTotalPower > 0) ||
                      (mPendingIsprod > 0) ||
                      (mPendingNetworkConnected) ||
                      (mPendingIp.length() > 0);

    bool needsFullRedraw = false;

    // Von Logo zu normaler Anzeige wechseln ODER erstes Update nach Boot
    if (mRefreshState == RefreshStatus::LOGO_DISPLAYED || mFirstDisplayAfterBoot) {
        if (!hasRealData) {
            // Noch keine echten Daten - Logo behalten, Update abbrechen
            mNeedCompleteUpdate = false;
            return;
        }

        // Echte Daten da - kompletter Neuaufbau
        _display->clearDisplay();
        mRefreshState = RefreshStatus::READY;
        mFirstDisplayAfterBoot = false;
        mStaticSymbolsDrawn = false;
        needsFullRedraw = true;
        mExtraInfoChanged = true;

    } else {
        // ANTI-FLICKER: Nur die Bereiche löschen die sich geändert haben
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
        // Header und Footer haben schwarzen Hintergrund - immer löschen bei Änderungen
        if (hasStringChanged(mPendingIp, mCachedIp) || (mPendingNetworkConnected != mCachedNetworkConnected)) {
            _display->fillRect(mHeaderRegion.x, mHeaderRegion.y, mHeaderRegion.width, mHeaderRegion.height, WHITE);
        }
        // Footer bei Änderungen löschen
        _display->fillRect(mFooterRegion.x, mFooterRegion.y, mFooterRegion.width, mFooterRegion.height, WHITE);
    }

    // EINMALIG: Alle Standard-Komponenten rendern (mit adaptiven Regions)
    renderHeader();
    renderStaticSymbols();
    renderPower();
    renderDailyEnergy();
    renderTotalEnergy();
    renderStatus();

    // EXTRA: Nur im Portrait Mode und nur wenn nötig
    if (mCurrentOrientation == DisplayOrientation::PORTRAIT) {
        // Prüfe ob Chart-Mode gewechselt hat oder andere Änderungen vorliegen
        static bool lastChartMode = false;
        bool chartModeChanged = (shouldShowChart() != lastChartMode);
        lastChartMode = shouldShowChart();

        if (mExtraInfoChanged || needsFullRedraw || chartModeChanged) {
            _display->fillRect(mExtraRegion.x, mExtraRegion.y, mExtraRegion.width, mExtraRegion.height, WHITE);
            renderExtraInfo();
            mExtraInfoChanged = false;
        }
    }

    renderMqtt();
    renderWifi();
    renderFooter();

    // Bei erstem Aufbau mit echten Daten: Sofortiger Refresh um Blank Screen zu vermeiden
    if (needsFullRedraw) {
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "SHARP: First real data - immediate refresh to avoid blank screen");
        #endif
        _display->refresh();
        // Reset async state da wir schon refreshed haben
        mAsyncStep = AsyncDisplayStep::COMPLETE;
    }

    mNeedCompleteUpdate = false;
}

void DisplaySHARP::renderLogoContentOnly() {
    _display->clearDisplay();

    // Logo zentriert anzeigen (adaptive Größe je nach Orientation)
    uint16_t displayWidth = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 240 : 400;
    uint16_t displayHeight = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 400 : 240;

    int16_t logo_x = static_cast<int16_t>((displayWidth - 200) / 2);
    int16_t logo_y = static_cast<int16_t>((displayHeight - 200) / 2);

    drawInvertedBitmap(logo_x, logo_y, logo, 200, 200, BLACK);
}

void DisplaySHARP::renderBootLogo() {
    renderLogoContentOnly();
    _display->refresh(); // Beim Boot ist blocking OK
}

void DisplaySHARP::renderHeader() {
    // Adaptiver Header mit korrekten Regions und Fonts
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

    // Bereich für Symbole löschen falls nötig
    if (!mStaticSymbolsDrawn) {
        uint16_t symbolAreaWidth = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 35 : 70;
        int16_t symbol_height = static_cast<int16_t>(mStatusRegion.y - mDailyRegion.y + 25);
        _display->fillRect(0, mDailyRegion.y, symbolAreaWidth, symbol_height, WHITE);
    }

    // Symbole mit adaptiven Positionen
    uint16_t symbol_y = (mCurrentOrientation == DisplayOrientation::PORTRAIT) ? 7 : 3;
    int16_t daily_y = static_cast<int16_t>(mDailyRegion.y + symbol_y);
    int16_t total_y = static_cast<int16_t>(mTotalRegion.y + symbol_y);
    int16_t status_y = static_cast<int16_t>(mStatusRegion.y + symbol_y);

    // Kleinere Symbole im Portrait Mode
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

    // Einheit rechtsbündig
    _display->setFont(getExtraUnitFont());
    _display->getTextBounds(unit.c_str(), 0, 0, &x1, &y1, &w, &h);
    int16_t unit_x = static_cast<int16_t>(mDailyRegion.width - w - mSymbolX -2);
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

    // Einheit rechtsbündig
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
        return; // Nur im Portrait verfügbar
    }

    _display->setTextColor(BLACK);

    // Balken zwischen Power und YieldDay
    int16_t balken_y = static_cast<int16_t>(mPowerRegion.y + mPowerRegion.height);
    _display->fillRect(mPowerRegion.x, balken_y, mPowerRegion.width, 3, BLACK);

    // Balken oberhalb Energy-Statistik
    _display->fillRect(mExtraRegion.x, mExtraRegion.y, mExtraRegion.width, 3, BLACK);

    // Alle 30 Sekunden zwischen Chart und normaler Anzeige wechseln
    if (shouldShowChart()) {
        renderHourlyChart();
    } else {
        renderNormalExtraInfo();  // Bestehender Code in separate Methode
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

void DisplaySHARP::renderHourlyChart() {
    // Chart-Bereich definieren
    const uint16_t chartX = static_cast<uint16_t>(mSymbolX + 8);
    const uint16_t chartY = static_cast<uint16_t>(mExtraRegion.y + 28);
    const uint16_t chartWidth = static_cast<uint16_t>(mExtraRegion.width - 2 * mSymbolX);
    const uint16_t chartHeight = 70;

    // Balkenbreite berechnen (24 Stunden)
    const uint16_t barSpacing = 2;
    const uint16_t barWidth = static_cast<uint16_t>(chartWidth / 24 - barSpacing);

    // Skalierung berechnen
    float scale = static_cast<float>(chartHeight - 2) / mHourlyChart.maxValue;  // -2 für Basis-Balken

    // Aktuelle Stunde markieren
    time_t localTime = gTimezone.toLocal(Timer.getTimestamp());
    struct tm* timeinfo = localtime(&localTime);
    uint8_t currentHour = static_cast<uint8_t>(timeinfo->tm_hour);

    // Balken für jede Stunde zeichnen
    for (uint8_t hour = 0; hour < 24; hour++) {
        uint16_t barX = static_cast<uint16_t>(chartX + hour * (barWidth + barSpacing));

        // NEUE FEATURE: Basis-Balken für alle Stunden (1 Pixel hoch)
        uint16_t baseBarY = static_cast<uint16_t>(chartY + chartHeight - 1);
        _display->drawRect(barX, baseBarY, barWidth, 1, BLACK);

        // Vortagesbalken (ungefüllt)
        float prevValue = mHourlyChart.previousHourlyValues[hour];
        if (prevValue > 0) {
            uint16_t prevHeight = static_cast<uint16_t>(prevValue * scale);
            if (prevHeight > chartHeight - 2) prevHeight = chartHeight - 2;  // Platz für Basis-Balken lassen
            if (prevHeight < 1) prevHeight = 1;  // Mindesthöhe

            uint16_t prevBarY = static_cast<uint16_t>(chartY + chartHeight - prevHeight);
            _display->drawRect(barX, prevBarY, barWidth, prevHeight, BLACK);
        }

        // Aktueller Balken (Umriss für Vortag, gefüllt für aktuellen Wert)
        float currentValue = mHourlyChart.currentHourlyValues[hour];
        if (currentValue > 0) {
            uint16_t currentHeight = static_cast<uint16_t>(currentValue * scale);
            if (currentHeight > chartHeight - 2) currentHeight = chartHeight - 2;
            if (currentHeight < 1) currentHeight = 1;  // Mindesthöhe

            uint16_t currentBarY = static_cast<uint16_t>(chartY + chartHeight - currentHeight);

            // Wenn Vortageswert vorhanden: nur den Unterschied füllen
            if (prevValue > 0) {
                // Vortagesbereich als Umriss zeichnen (überschreibt die Füllung teilweise)
                uint16_t prevHeight = static_cast<uint16_t>(prevValue * scale);
                if (prevHeight > chartHeight - 2) prevHeight = chartHeight - 2;
                if (prevHeight < 1) prevHeight = 1;
                uint16_t prevBarY = static_cast<uint16_t>(chartY + chartHeight - prevHeight);

                _display->drawRect(barX, prevBarY, barWidth, prevHeight, BLACK);
                _display->fillRect(static_cast<int16_t>(barX + 1),
                   static_cast<int16_t>(prevBarY + 1),
                   static_cast<int16_t>(barWidth - 2),
                   static_cast<int16_t>(prevHeight - 2), WHITE);

                // Neuen Wert darüber zeichnen
                _display->fillRect(barX, currentBarY, barWidth, currentHeight, BLACK);
            } else {
                // Nur aktueller Wert
                _display->fillRect(barX, currentBarY, barWidth, currentHeight, BLACK);
            }
        } else if (prevValue > 0) {
            // Nur Vortageswert als Umriss
            uint16_t prevHeight = static_cast<uint16_t>(prevValue * scale);
            if (prevHeight > chartHeight - 2) prevHeight = chartHeight - 2;
            if (prevHeight < 1) prevHeight = 1;
            uint16_t prevBarY = static_cast<uint16_t>(chartY + chartHeight - prevHeight);

            _display->drawRect(barX, prevBarY, barWidth, prevHeight, BLACK);
        }

        // Aktuelle Stunde hervorheben
        if (hour == currentHour) {
            _display->fillTriangle(barX,
                      static_cast<int16_t>(chartY + chartHeight + 5),
                      static_cast<int16_t>(barX + 6),
                      static_cast<int16_t>(chartY + chartHeight + 5),
                      static_cast<int16_t>(barX + 3),
                      static_cast<int16_t>(chartY + chartHeight + 2), BLACK);
        }
    }

    // Energiewerte vertikal über Balken
    _display->setFont(NULL);  // System-Font
    _display->setTextSize(1);
    _display->setTextColor(BLACK);

    for (uint8_t hour = 0; hour < 24; hour++) {
        uint16_t barX = static_cast<uint16_t>(chartX + hour * (barWidth + barSpacing));
        float value = mHourlyChart.currentHourlyValues[hour];
        float prevValue = mHourlyChart.previousHourlyValues[hour];

        if (value > 0) {  // Nur echte Werte amzeigen
            char valueText[5];
            snprintf(valueText, sizeof(valueText), "%4.0f", value);

            // Display temporär drehen für vertikalen Text
            uint8_t oldRotation = _display->getRotation();
            _display->setRotation(static_cast<uint8_t>((oldRotation + 3) % 4));  // 270°

            // Koordinaten für gedrehtes Display transformieren
            // Bei 90° Drehung: x_neu = originalY, y_neu = displayWidth - originalX
            // Bei 270° Drehung: x_neu = displayWidth - originalY, y_neu = originalX
            int16_t rotatedX, rotatedY;
            rotatedX = static_cast<int16_t>(400 - chartY - 5);  // Über dem Chart
            rotatedY = barX;  // Transformierte X-Position

            _display->setCursor(rotatedX, rotatedY);
            _display->print(valueText);

            // Rotation zurücksetzen
            _display->setRotation(oldRotation);
        } else if (prevValue > 0) {  // falls keine aktuellen Werte die vom Vortag anzeigen
            char valueText[5];
            snprintf(valueText, sizeof(valueText), "%4.0f", prevValue);

            // Display temporär drehen für vertikalen Text
            uint8_t oldRotation = _display->getRotation();
            _display->setRotation(static_cast<uint8_t>((oldRotation + 3) % 4));  // 270°

            // Koordinaten für gedrehtes Display transformieren
            // Bei 90° Drehung: x_neu = originalY, y_neu = displayWidth - originalX
            // Bei 270° Drehung: x_neu = displayWidth - originalY, y_neu = originalX
            int16_t rotatedX, rotatedY;
            rotatedX = static_cast<int16_t>(400 - chartY - 5);  // Über dem Chart
            rotatedY = barX;  // Transformierte X-Position

            _display->setCursor(rotatedX, rotatedY);
            _display->print(valueText);

            // Rotation zurücksetzen
            _display->setRotation(oldRotation);
        }
    }
}

void DisplaySHARP::updateHourlyData(float currentYieldDay) {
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
        mNeedCompleteUpdate = true;

        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "HourlyChart: Hour changed to %d - triggering chart update", currentHour);
        #endif
    }

    float hourlyDiff = currentYieldDay - mHourlyChart.lastYieldDay;

    if (hourlyDiff > 0 && hourlyDiff < 10000) {
        mHourlyChart.currentHourlyValues[currentHour] += hourlyDiff;

        // Maximalen Wert für Skalierung aktualisieren
        for (int i = 0; i < 24; i++) {
            if (mHourlyChart.currentHourlyValues[i] > mHourlyChart.maxValue) {
                mHourlyChart.maxValue = mHourlyChart.currentHourlyValues[i] * 1.1f;  // 10% Puffer
            }
            if (mHourlyChart.previousHourlyValues[i] > mHourlyChart.maxValue) {
                mHourlyChart.maxValue = mHourlyChart.previousHourlyValues[i] * 1.1f;
            }
        }

        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "SHARP: Added %.1f Wh to current hour %d", hourlyDiff, currentHour);
        #endif
    }

    mHourlyChart.lastYieldDay = currentYieldDay;
//    mHourlyChart.currentHour = currentHour;

    // Midnight-Check (verzögert)
    checkMidnightReset();
}

void DisplaySHARP::checkMidnightReset() {
    // Echte Zeitprüfung für Midnight-Reset
    time_t localTime = gTimezone.toLocal(Timer.getTimestamp());
    struct tm* timeinfo = localtime(&localTime);

    // Prüfen ob es gerade nach Mitternacht ist (00:00 - 00:02)
    bool isAfterMidnight = (timeinfo->tm_hour == 0 && timeinfo->tm_min <= 2);

    static bool midnightResetDone = false;

    if (isAfterMidnight && !midnightResetDone) {
        // Zusätzlich 60 Sekunden warten um sicherzugehen dass andere Midnight-Ticker durch sind
        static uint32_t midnightDetectedTime = 0;
        if (midnightDetectedTime == 0) {
            midnightDetectedTime = millis();
        } else if (millis() - midnightDetectedTime > 60000) {
            // Reset durchführen
            #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
            Log.info(DebugPrint::Function::Display, "SHARP: HourlyChart - Performing midnight reset");
            #endif

            for (int i = 0; i < 24; i++) {
                mHourlyChart.previousHourlyValues[i] = mHourlyChart.currentHourlyValues[i];
                mHourlyChart.currentHourlyValues[i] = 0.0f;
            }
            mHourlyChart.lastYieldDay = 0.0f;  // YieldDay sollte um Mitternacht auch 0 sein
            midnightResetDone = true;
            midnightDetectedTime = 0;
            mExtraInfoChanged = true;  // Chart-Update anfordern
        }
    } else if (!isAfterMidnight) {
        // Reset-Flag zurücksetzen wenn wir nicht mehr in der Midnight-Zone sind
        midnightResetDone = false;
    }
}

void DisplaySHARP::renderMqtt() {
    if (mCurrentOrientation != DisplayOrientation::LANDSCAPE) {
        return; // Nur im Landscape verfügbar
    }

    // MQTT Status über App Interface abrufen
    #if defined(ENABLE_MQTT)
        bool mqttConnected = mApp ? mApp->getMqttIsConnected() : false;
    #else
        bool mqttConnected = false;
    #endif
#warning("@Knickohr: Abhängigkeit von MQTT korrigiert! Das Display Plugin sollte keine direkte Abhängigkeit zu anderen Komponenten haben. Stattdessen werden Funktionen gebraucht die die Daten im Display korrigieren.")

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

void DisplaySHARP::renderWifi() {
    uint16_t wifiY = static_cast<uint16_t>(mWifiRegion.y + 24);

    // Hilfsvariablen für Text-Positionierung
    int16_t x1, y1;
    uint16_t w, h;

    // Layout-Parameter für 3-spaltige Anordnung
    const uint16_t labelX = mSymbolX;                               // Linksbündig
    const uint16_t centerX = 130;                                   // Mitte für Werte
    const uint16_t unitX =  static_cast<uint16_t>(238 - mSymbolX);  // Rechtsbündig für Einheiten

    if (mCurrentOrientation == DisplayOrientation::PORTRAIT) {
        _display->fillRect(mWifiRegion.x, mWifiRegion.y, mWifiRegion.width, mWifiRegion.height, WHITE);

        // Label "WiFi:" linksbündig
        _display->setFont(getExtraFont());
        _display->setCursor(labelX, wifiY);
        _display->print("WiFi:");

        // Grafische Signalbalken zeichnen
        int16_t barsX = static_cast<int16_t>(centerX - 45);  // links zentriert
        int16_t barsY = static_cast<int16_t>(wifiY - 16);    // Über der Grundlinie
        drawWifiSignalBars(barsX, barsY, mExtraInfo.wifiSignal);

        // Wert rechts zentriert
        char wifiValue[16];
        if (mExtraInfo.hasExtraData && mExtraInfo.wifiSignal != -99) {
            snprintf(wifiValue, sizeof(wifiValue), "%d", mExtraInfo.wifiSignal);
        } else {
            snprintf(wifiValue, sizeof(wifiValue), "---");
        }

        _display->getTextBounds(wifiValue, 0, 0, &x1, &y1, &w, &h);
        int16_t wifiValueX = static_cast<int16_t>(centerX - w/2 + 20);
        _display->setCursor(wifiValueX, wifiY);
        _display->print(wifiValue);

        // Einheit "dBm" rechtsbündig
        _display->setFont(getExtraUnitFont());
        _display->getTextBounds("dBm", 0, 0, &x1, &y1, &w, &h);
        int16_t wifiUnitX = static_cast<int16_t>(unitX - w);
        int16_t wifiUnitY = static_cast<int16_t>(wifiY - 3);
        _display->setCursor(wifiUnitX, wifiUnitY);
        _display->print("dBm");
    } else {
        // Grafische Signalbalken zeichnen
        int16_t barsX = static_cast<int16_t>(mWifiRegion.x + 12);  // Linksbündig neben Power
        int16_t barsY = static_cast<int16_t>(mWifiRegion.y + 10);  // Über der Grundlinie
        drawWifiSignalBars(barsX, barsY, mExtraInfo.wifiSignal);
    }
}

void DisplaySHARP::renderFooter() {
    bool currentHasProduction = (mPendingIsprod > 0) && (mPendingTotalPower > 0);

    // Invertierter Footer
    _display->fillRect(mFooterRegion.x, mFooterRegion.y, mFooterRegion.width, mFooterRegion.height, BLACK);

    _display->setTextColor(WHITE);
    _display->setFont(getFooterFont());

    // FIXED: Check NTP synchronization before showing timestamp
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

// Hilfsfunktionen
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

// Implementation der grafischen WiFi-Balken
void DisplaySHARP::drawWifiSignalBars(int16_t x, int16_t y, int16_t rssi) {
    const uint16_t barWidth = 6;    // Breite eines Balkens
    const uint16_t barSpacing = 1;  // Abstand zwischen Balken
    const uint16_t maxHeight = 16;  // Maximale Höhe

    // 4 Balken in verschiedenen Höhen
    uint16_t heights[4] = {4, 8, 12, 16};  // Ansteigende Höhen

    // Bestimme wie viele Balken gefüllt werden sollen
    uint8_t activeBars = 0;
    if (rssi > -50) activeBars = 4;      // Excellent
    else if (rssi > -60) activeBars = 3; // Good
    else if (rssi > -70) activeBars = 2; // Fair
    else if (rssi > -80) activeBars = 1; // Poor
    else activeBars = 0;                  // No signal

    // Balken zeichnen
    for (uint8_t i = 0; i < 4; i++) {
        int16_t barX = static_cast<int16_t>(x + i * (barWidth + barSpacing));
        int16_t barY = static_cast<int16_t>(y + maxHeight - heights[i]);  // Von unten nach oben

        if (i < activeBars) {
            // Aktiver Balken - gefüllt
            _display->fillRect(barX, barY, barWidth, heights[i], BLACK);
        } else {
            // Inaktiver Balken - nur Umriss
            _display->drawRect(barX, barY, barWidth, heights[i], BLACK);
        }
    }
}

#endif  // ESP32

#endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SHARP*/

#endif /*ENABLE_PLUGIN_DISPLAY*/
