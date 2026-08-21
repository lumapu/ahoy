//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_DISPLAY)

#if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154)

#include "plugins/display/Display_ePaper_154.h"

#if defined(ESP32)
#include "utils/helper.h"
#include "utils/Scheduler.hpp"
#include "plugins/display/imagedata.h"
#include "defines.h"
#include "version.h"
#include "plugins/plugin_lang.h"
#include <esp_task_wdt.h>

static const uint32_t spiClk = 4000000;  // 4 MHz

#if defined(ESP32) && defined(USE_HSPI_FOR_EPD)
#if !defined(SPI_HAL)
SPIClass hspi(HSPI);
#endif
#endif

// Display-Bereiche Definitionen (200x200 Display)
const DisplayEPaper154::DisplayRegion DisplayEPaper154::HEADER_REGION = {0, 0, 200, 19};
const DisplayEPaper154::DisplayRegion DisplayEPaper154::POWER_REGION = {0, 25, 200, 50};
const DisplayEPaper154::DisplayRegion DisplayEPaper154::DAILY_REGION = {0, 78, 200, 30};
const DisplayEPaper154::DisplayRegion DisplayEPaper154::TOTAL_REGION = {0, 115, 200, 30};
const DisplayEPaper154::DisplayRegion DisplayEPaper154::STATUS_REGION = {0, 150, 200, 20};
const DisplayEPaper154::DisplayRegion DisplayEPaper154::FOOTER_REGION = {0, 181, 200, 19};

// Symbol x-Position
const int16_t DisplayEPaper154::SYMBOL_X = 5;

// ========================================================================================
// BUSYCALLBACK SYSTEM - Globale Variablen und Funktionen
// ========================================================================================

// Globale Variablen für busyCallback-System
static volatile bool display_busy_active = false;
static volatile uint32_t busy_start_time = 0;
static volatile uint32_t total_busy_time = 0;
static volatile uint32_t busy_yield_count = 0;

// Statische Variablen für Performance-Monitoring
uint32_t DisplayEPaper154::mTotalDisplayUpdates = 0;
uint32_t DisplayEPaper154::mTotalBusyTime = 0;
uint32_t DisplayEPaper154::mMaxBusyTime = 0;
uint32_t DisplayEPaper154::mMinBusyTime = UINT32_MAX;

DisplayEPaper154::DisplayEPaper154()
    : mDisplayRotation{2}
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
    , mAsyncUpdateRequested{false}
    , mCachedNetworkConnected{false}
    , mCachedTotalPower{-1}
    , mCachedTotalYieldDay{-1}
    , mCachedTotalYieldTotal{-1}
    , mCachedIsprod{255}
    , mStaticSymbolsDrawn{false}
    , mCachedHasProduction{false}
    , mFirstDisplayAfterBoot{true}
    , mNeedSymbolsUpdate{false}
    , mNeedHeaderUpdate{false}
    , mNeedPowerUpdate{false}
    , mNeedDailyUpdate{false}
    , mNeedDailyUnitUpdate{false}
    , mNeedTotalUpdate{false}
    , mNeedTotalUnitUpdate{false}
    , mNeedStatusUpdate{false}
    , mNeedFooterUpdate{false}
{
    memset(_fmtText, 0, EPAPER_MAX_TEXT_LEN);
}

// BusyCallback-Funktion (MUSS IRAM_ATTR haben für ESP32!)
void IRAM_ATTR displayBusyCallback154([[maybe_unused]] const void* p) {
    static uint32_t last_yield = 0;
    uint32_t current_time = millis();

    // Busy-Status tracking
    if (!display_busy_active) {
        display_busy_active = true;
        busy_start_time = current_time;
        busy_yield_count = 0;
    }

    // CPU an andere Tasks freigeben alle 10ms
    if (current_time - last_yield >= 10) {
        taskYIELD();  // Ermöglicht andere FreeRTOS Tasks
        esp_task_wdt_reset();  // Watchdog beruhigen
        last_yield = current_time;
        busy_yield_count++;
    }

    // Kurzer Delay um CPU nicht zu überlasten
    delayMicroseconds(100);
}

// Busy-Status zurücksetzen (wird nach nextPage() aufgerufen)
// Erweiterte Funktion mit detaillierter Analyse
void resetBusyStats154() {
    if (display_busy_active) {
        total_busy_time = millis() - busy_start_time;
        display_busy_active = false;

        // Performance-Statistiken aktualisieren
        DisplayEPaper154::mTotalDisplayUpdates++;
        DisplayEPaper154::mTotalBusyTime += total_busy_time;
        if (total_busy_time > DisplayEPaper154::mMaxBusyTime) {
            DisplayEPaper154::mMaxBusyTime = total_busy_time;
        }
        if (total_busy_time < DisplayEPaper154::mMinBusyTime) {
            DisplayEPaper154::mMinBusyTime = total_busy_time;
        }

        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        // Detaillierte Analyse
        float msPerYield = (busy_yield_count > 0) ? static_cast<float>(total_busy_time) / static_cast<float>(busy_yield_count) : 0.0f;
        uint32_t expectedYields = total_busy_time / 10;  // Alle 10ms ein Yield
        float yieldEfficiency = (expectedYields > 0) ? static_cast<float>(busy_yield_count) / static_cast<float>(expectedYields) * 100.0f : 0.0f;
        uint32_t nonBlockingTime = busy_yield_count * 10;  // Zeit in der andere Tasks laufen konnten
        float nonBlockingPercent = (total_busy_time > 0) ? static_cast<float>(nonBlockingTime) / static_cast<float>(total_busy_time) * 100.0f : 0.0f;

        Log.info(DebugPrint::Function::Display, "ePaper: Duration: %lums | Yields: %lu | Per Yield: %.1fms",
                  total_busy_time, busy_yield_count, msPerYield);
        Log.info(DebugPrint::Function::Display, "ePaper: Non-blocking: %lums (%.1f%%) | Yield efficiency: %.1f%%",
                  nonBlockingTime, nonBlockingPercent, yieldEfficiency);
        Log.info(DebugPrint::Function::Display, "ePaper: CPU freed for other tasks: %lu times à 10ms = %lums",
                  busy_yield_count, nonBlockingTime);
        #endif
    }
}

void DisplayEPaper154::init(uint8_t type, uint8_t _CS, uint8_t _DC, uint8_t _RST, uint8_t _BUSY, uint8_t _SCK, uint8_t _MOSI) {
    mRefreshState = RefreshStatus::LOGO;
    mSecondCnt = 0;
    mLogoDisplayed = false;

    // Display-Priorität setzen
    vTaskPrioritySet(NULL, 1); // LOW

    if (DISP_TYPE_T10_EPAPER == type) {
        #if defined(SPI_HAL)
            hal.init(_MOSI, _DC, _SCK, _CS, _RST, _BUSY);
//          _display = new GxEPD2_BW<GxEPD2_154, GxEPD2_154::HEIGHT>(GxEPD2_154(&hal));              // IL3829
            _display = new GxEPD2_BW<GxEPD2_150_BN, GxEPD2_150_BN::HEIGHT>(GxEPD2_150_BN(&hal));     // SSD1681 - alter Treiber mit Ghosting
//          _display = new GxEPD2_BW<GxEPD2_154_D67, GxEPD2_154_D67::HEIGHT>(GxEPD2_154_D67(&hal));  // SSD1681 - kann kein Partial Refresh
//          _display = new GxEPD2_BW<GxEPD2_154_M09, GxEPD2_154_M09::HEIGHT>(GxEPD2_154_M09(&hal));  // JD79653 - full Partial Refresh, on Chip LUT
        #else
//          _display = new GxEPD2_BW<GxEPD2_154_, GxEPD2_154::HEIGHT>(GxEPD2_154(_CS, _DC, _RST, _BUSY));             // IL3829
            _display = new GxEPD2_BW<GxEPD2_150_BN, GxEPD2_150_BN::HEIGHT>(GxEPD2_150_BN(_CS, _DC, _RST, _BUSY));     // SSD1681 - alter Treiber mit Ghosting
//          _display = new GxEPD2_BW<GxEPD2_154_D67, GxEPD2_154_D67::HEIGHT>(GxEPD2_154_D67(_CS, _DC, _RST, _BUSY));  // SSD1681 - kann kein Partial Refresh
//          _display = new GxEPD2_BW<GxEPD2_154_M09, GxEPD2_154_M09::HEIGHT>(GxEPD2_154_M09(_CS, _DC, _RST, _BUSY));  // JD79653 - full Partial Refresh, on Chip LUT
            #if defined(USE_HSPI_FOR_EPD)
            hspi.begin(_SCK, _BUSY, _MOSI, _CS);
            _display->epd2.selectSPI(hspi, SPISettings(spiClk, MSBFIRST, SPI_MODE0));
            #elif defined(ENABLE_PLUGIN_DISPLAY)
            _display->epd2.init(_SCK, _MOSI, 115200, true, 20, false);
            #endif
        #endif

        // WICHTIG: BusyCallback NACH der Display-Erstellung setzen!
        _display->epd2.setBusyCallback(displayBusyCallback154);

        _display->init(0, true, 20, false);

        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: BusyCallback installed successfully");
        #endif
    }
}

void DisplayEPaper154::config(uint8_t rotation, bool enPowerSave) {
    mDisplayRotation = rotation;
    mEnPowerSave = enPowerSave;
}

void DisplayEPaper154::fullRefresh() {
    if(RefreshStatus::DONE != mRefreshState)
        return;

    if(mLogoDisplayed)
        return;

    if (_display) {
        _display->powerOff();
        vTaskDelay(pdMS_TO_TICKS(100));  // kurze Pause für Hardware Shutdown in der andere Tasks aktiv werden können
    }

    if (_display) {
        _display->init(0, true, 20, false);  // komplette Re-Initialisierung
        _display->epd2.setBusyCallback(displayBusyCallback154);  // Busy-Callback nicht vergessen !
    }

    mRefreshState = RefreshStatus::BLACK;

    // Cache zurücksetzen für kompletten Neuaufbau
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

void DisplayEPaper154::refreshLoop() {
    switch(mRefreshState) {
        case RefreshStatus::LOGO:
            // erst Geisterbilder eliminieren so gut noch möglich
            _display->setRotation(0);  // bei Rotation explizit nochmal setzen !
            _display->setFullWindow();
            _display->firstPage();
            _display->fillScreen(GxEPD_BLACK);
            if(_display->nextPage()) {
                resetBusyStats154();
                return;
            }

            // dann weißer Hintergund
            _display->setFullWindow();
            _display->firstPage();
            _display->fillScreen(GxEPD_WHITE);
            if(_display->nextPage()) {
                resetBusyStats154();
                return;
            }

            // dann erst Logo zeichnen
            _display->setFullWindow();
            _display->setRotation(mDisplayRotation);  // zurück zur gewünschten Orientation
            _display->firstPage();
            _display->drawInvertedBitmap(0, 0, logo, 200, 200, GxEPD_BLACK);
            if(_display->nextPage()) {
                resetBusyStats154();
                return;
            }
            #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
            Log.info(DebugPrint::Function::Display, "ePaper: Logo update starting (non-blocking)...");
            #endif

            mSecondCnt = 10;
            mRefreshState = RefreshStatus::LOGO_WAIT;
            break;

        case RefreshStatus::LOGO_WAIT:
            if(mSecondCnt != 0)
                break;
            mRefreshState = RefreshStatus::WHITE;
            _display->firstPage();
            break;

        case RefreshStatus::BLACK:
            _display->setRotation(0);  // bei Rotation explizit nochmal setzen !
            _display->setFullWindow();
            _display->firstPage();
            _display->fillScreen(GxEPD_BLACK);
            if(_display->nextPage()) {
                resetBusyStats154();
                break;
            }
            mRefreshState = RefreshStatus::WHITE;
            _display->firstPage();
            break;

        case RefreshStatus::WHITE:
            _display->setRotation(0);  // bei Rotation explizit nochmal setzen !
            _display->setFullWindow();
            _display->firstPage();
            _display->fillScreen(GxEPD_WHITE);
            if(_display->nextPage()) {
                resetBusyStats154();
                break;
            }
            mRefreshState = RefreshStatus::PARTITIALS;
            break;

        case RefreshStatus::PARTITIALS:
            // Bereit für normale Updates
            _display->setRotation(mDisplayRotation);  // zurück zur gewünschten Orientation
            mRefreshState = RefreshStatus::DONE;
            break;

        default: // RefreshStatus::DONE
            break;
    }

    vTaskDelay(pdMS_TO_TICKS(10));
}

void DisplayEPaper154::tickerSecond() {
    if(RefreshStatus::LOGO_WAIT == mRefreshState) {
        if(mSecondCnt != 0)
            mSecondCnt--;
    }
}

// ePaper Statistikausgabe
void DisplayEPaper154::printBusyStatistics() const {
    #ifdef ENABLE_PLUGIN_DISPLAY_STATS
    if (mTotalDisplayUpdates > 0) {
        uint32_t avgDuration = mTotalBusyTime / mTotalDisplayUpdates;

        Log.info(DebugPrint::Function::Display, "ePaper: ============ ePaper Performance Statistics ============");
        Log.info(DebugPrint::Function::Display, "ePaper: Total Updates: %lu", mTotalDisplayUpdates);
        Log.info(DebugPrint::Function::Display, "ePaper: Total Display Time: %lu.%02lus",
                  mTotalBusyTime / 1000, (mTotalBusyTime % 1000) / 10);
        Log.info(DebugPrint::Function::Display, "ePaper: Average Duration: %lums | Min: %lums | Max: %lums",
                  avgDuration, mMinBusyTime, mMaxBusyTime);

        // Geschätzte Energieeinsparung
        uint32_t estimatedYields = (avgDuration / 10) * mTotalDisplayUpdates;
        uint32_t savedEnergy = estimatedYields * 10; // ms wo CPU frei war

        Log.info(DebugPrint::Function::Display, "ePaper: Estimated CPU time freed: %lu.%02lus",
                  savedEnergy / 1000, (savedEnergy % 1000) / 10);

        // Gesamt-Yield-Effizienz berechnen
        uint32_t totalExpectedYields = mTotalBusyTime / 10;  // Alle 10ms ein Yield erwartet
        uint32_t totalActualYields = 0;

        // Schätzung basierend auf durchschnittlicher Yield-Rate
        totalActualYields = (avgDuration / 10) * mTotalDisplayUpdates;
        float overallYieldEfficiency = (totalExpectedYields > 0) ?
            static_cast<float>(totalActualYields) / static_cast<float>(totalExpectedYields) * 100.0f : 0.0f;
        uint32_t totalNonBlockingTime = totalActualYields * 10;
        float overallNonBlockingPercent = (mTotalBusyTime > 0) ?
            static_cast<float>(totalNonBlockingTime) / static_cast<float>(mTotalBusyTime) * 100.0f : 0.0f;

        Log.info(DebugPrint::Function::Display, "ePaper: Overall Yield Efficiency: %.1f%% | Non-blocking: %.1f%%",
                  overallYieldEfficiency, overallNonBlockingPercent);
        Log.info(DebugPrint::Function::Display, "ePaper: =======================================================");
    }
    #endif
}

void DisplayEPaper154::printUpdateStatistics() const {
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
    printStat("Power", mUpdateStats.powerUpdates);
    printStat("Daily", mUpdateStats.dailyUpdates);
    printStat("Total", mUpdateStats.totalUpdates);
    printStat("Status", mUpdateStats.statusUpdates);
    printStat("Footer", mUpdateStats.footerUpdates);

    Log.info(DebugPrint::Function::Display, "==================================================================");
    #endif
}

// ===============================================================================
// ASYNC UPDATE SYSTEM - Intelligente Änderungserkennung + Schneller Single-Render
// ===============================================================================

void DisplayEPaper154::requestAsyncUpdate(float totalPower, float totalYieldDay, float totalYieldTotal, uint8_t isprod, String ip, bool networkConnected, String deviceName) {

    // Statistik-Zähler
    mUpdateStats.totalRequests++;
    if (mUpdateStats.totalRequests % 100 == 0) {
        printUpdateStatistics();
    }

    if(mAsyncStep != AsyncDisplayStep::IDLE) {
        // Parameter speichern
        mPendingTotalPower = totalPower;
        mPendingTotalYieldDay = totalYieldDay;
        mPendingTotalYieldTotal = totalYieldTotal;
        mPendingIsprod = isprod;
        mPendingIp = ip;
        mPendingNetworkConnected = networkConnected;
        mPendingDeviceName = deviceName;

        return; // Update bereits aktiv
    }

    if(RefreshStatus::DONE != mRefreshState) {
        return; // Display noch nicht bereit
    }

    // Parameter speichern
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

void DisplayEPaper154::processAsyncUpdate() {
    if(!mAsyncUpdateRequested || mAsyncStep == AsyncDisplayStep::IDLE) {
        return;
    }

    static uint32_t lastStepTime = 0;
    uint32_t currentTime = millis();

    if (currentTime - lastStepTime < 200) {
        return;
    }

    bool workDone = false;
    int maxSteps = 12;  // Sicherheitsnetz gegen Endlosschleife

    while (!workDone && maxSteps > 0) {
        maxSteps--;

        switch(mAsyncStep) {
            case AsyncDisplayStep::IDLE:
                workDone = true;  // nichts zu tun !
                break;

            case AsyncDisplayStep::CHECK_CHANGES:
                if(checkForChanges()) {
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
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step: Logo transition (clearing screen)");
                    #endif
                    _display->setFullWindow();
                    _display->firstPage();
                    _display->fillScreen(GxEPD_WHITE);
                    if(_display->nextPage()) {
                        resetBusyStats154();
                        return;
                    }
                    resetBusyStats154();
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
                    renderFooter();
                    if(_display->nextPage()) {
                        resetBusyStats154();
                        return; // Warten
                    }
                    resetBusyStats154();

                    // Alle Update-Flags zurücksetzen nach Boot
                    mNeedSymbolsUpdate = false;
                    mNeedHeaderUpdate = false;
                    mNeedPowerUpdate = false;
                    mNeedDailyUpdate = false;
                    mNeedDailyUnitUpdate = false;
                    mNeedTotalUpdate = false;
                    mNeedTotalUnitUpdate = false;
                    mNeedStatusUpdate = false;
                    mNeedFooterUpdate = false;
                    mFirstDisplayAfterBoot = false;

                    mAsyncStep = AsyncDisplayStep::POWER_OFF;

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Boot render completed in %lu ms", millis() - renderStart);
                    #endif
                } else {
                    // Step-by-Step Modus
                    mAsyncStep = AsyncDisplayStep::STEP_SYMBOLS;
                    workDone = true;  // Full Refresh ist Arbeit!

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Starting step-by-step render sequence");
                    #endif
                }
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_SYMBOLS:
                if (mNeedSymbolsUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 1/7: Rendering symbols");
                    uint32_t renderStart = millis();
                    #endif

                    _display->setPartialWindow(0, DAILY_REGION.y, 40, (uint16_t)(STATUS_REGION.y - DAILY_REGION.y + 22));
                    _display->firstPage();
                    renderStaticSymbols();
                    if(_display->nextPage()) {
                        resetBusyStats154();
                        return;
                    }
                    resetBusyStats154();
                    mNeedSymbolsUpdate = false;
                    workDone = true;  // Arbeit erledigt!

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Symbols rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                mAsyncStep = AsyncDisplayStep::STEP_HEADER;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_HEADER:
                if (mNeedHeaderUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 2/7: Rendering header");
                    uint32_t renderStart = millis();
                    #endif

                    _display->setPartialWindow(HEADER_REGION.x, HEADER_REGION.y, HEADER_REGION.width, HEADER_REGION.height);
                    _display->firstPage();
                    renderHeader();
                    if(_display->nextPage()) {
                        resetBusyStats154();
                        return;
                    }
                    resetBusyStats154();
                    mNeedHeaderUpdate = false;
                    workDone = true;  // Arbeit erledigt!

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Header rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                mAsyncStep = AsyncDisplayStep::STEP_POWER;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_POWER:
                if (mNeedPowerUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 3/7: Rendering power (%gW)", mPendingTotalPower);
                    uint32_t renderStart = millis();
                    #endif

                    _display->setPartialWindow(POWER_REGION.x, POWER_REGION.y, POWER_REGION.width, POWER_REGION.height);
                    _display->firstPage();
                    renderPower();
                    if(_display->nextPage()) {
                        resetBusyStats154();
                        return;
                    }
                    resetBusyStats154();
                    mNeedPowerUpdate = false;
                    workDone = true;  // Arbeit erledigt!

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Power rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                mAsyncStep = AsyncDisplayStep::STEP_DAILY;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_DAILY:
                if (mNeedDailyUpdate || mNeedDailyUnitUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 4/7: Rendering daily energy (%gW)", mPendingTotalYieldDay);
                    uint32_t renderStart = millis();
                    #endif

                    if (mNeedDailyUpdate && !mNeedDailyUnitUpdate) {
                        _display->setPartialWindow(40, DAILY_REGION.y, 100, DAILY_REGION.height);
                        _display->firstPage();
                        renderDailyValueOnly();
                        if(_display->nextPage()) {
                            resetBusyStats154();
                            return;
                        }
                        resetBusyStats154();
                    } else {
                        _display->setPartialWindow(40, DAILY_REGION.y, 160, DAILY_REGION.height);
                        _display->firstPage();
                        renderDailyEnergy();
                        if(_display->nextPage()) {
                            resetBusyStats154();
                            return;
                        }
                        resetBusyStats154();
                    }

                    mNeedDailyUpdate = false;
                    mNeedDailyUnitUpdate = false;
                    workDone = true;  // Arbeit erledigt!

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Daily energy rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                mAsyncStep = AsyncDisplayStep::STEP_TOTAL;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_TOTAL:
                if (mNeedTotalUpdate || mNeedTotalUnitUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 5/7: Rendering total energy (%gW)", mPendingTotalYieldTotal);
                    uint32_t renderStart = millis();
                    #endif

                    if (mNeedTotalUpdate && !mNeedTotalUnitUpdate) {
                        _display->setPartialWindow(40, TOTAL_REGION.y, 100, TOTAL_REGION.height);
                        _display->firstPage();
                        renderTotalValueOnly();
                        if(_display->nextPage()) {
                            resetBusyStats154();
                            return;
                        }
                        resetBusyStats154();
                    } else {
                        _display->setPartialWindow(40, TOTAL_REGION.y, 160, TOTAL_REGION.height);
                        _display->firstPage();
                        renderTotalEnergy();
                        if(_display->nextPage()) {
                            resetBusyStats154();
                            return;
                        }
                        resetBusyStats154();
                    }
                    mNeedTotalUpdate = false;
                    mNeedTotalUnitUpdate = false;
                    workDone = true;  // Arbeit erledigt!

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Total energy rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                mAsyncStep = AsyncDisplayStep::STEP_STATUS;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_STATUS:
                if (mNeedStatusUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 6/7: Rendering status");
                    uint32_t renderStart = millis();
                    #endif

                    _display->setPartialWindow(40, STATUS_REGION.y, 120, STATUS_REGION.height);
                    _display->firstPage();
                    renderStatus();
                    if(_display->nextPage()) {
                        resetBusyStats154();
                        return;
                    }
                    resetBusyStats154();
                    mNeedStatusUpdate = false;
                    workDone = true;  // Arbeit erledigt!

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Status rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                mAsyncStep = AsyncDisplayStep::STEP_FOOTER;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::STEP_FOOTER:
                if (mNeedFooterUpdate) {
                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: → Step 7/7: Rendering footer");
                    uint32_t renderStart = millis();
                    #endif

                    _display->setPartialWindow(FOOTER_REGION.x, FOOTER_REGION.y, FOOTER_REGION.width, FOOTER_REGION.height);
                    _display->firstPage();
                    renderFooter();
                    if(_display->nextPage()) {
                        resetBusyStats154();
                        return;
                    }
                    resetBusyStats154();
                    mNeedFooterUpdate = false;
                    workDone = true;  // Arbeit erledigt!

                    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                    Log.info(DebugPrint::Function::Display, "ePaper: Footer rendered in %lu ms", millis() - renderStart);
                    #endif
                }
                mAsyncStep = AsyncDisplayStep::POWER_OFF;
                lastStepTime = currentTime;
                break;

            case AsyncDisplayStep::POWER_OFF:
                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                Log.info(DebugPrint::Function::Display, "ePaper: → Final step: Display powered off - sequence complete");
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
                workDone = true;  // Fertig!
                break;

            default:
                workDone = true;  // Sicherheit
                break;
        }
    }

    vTaskDelay(pdMS_TO_TICKS(10));
}

bool DisplayEPaper154::isAsyncUpdateActive() const {
    return mAsyncUpdateRequested && (mAsyncStep != AsyncDisplayStep::IDLE);
}

bool DisplayEPaper154::checkForChanges() {
    bool hasChanges = false;

    bool forceAll = mFirstDisplayAfterBoot ||
                   (mCachedTotalPower < 0) ||
                   (mCachedIP.length() == 0) ||
                   (mCachedIsprod == 255);

    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
    Log.info(DebugPrint::Function::Display, "ePaper: Checking for changes - ForceAll=%s, FirstBoot=%s",
              forceAll ? "YES" : "NO", mFirstDisplayAfterBoot ? "YES" : "NO");
    Log.info(DebugPrint::Function::Display, "ePaper: Cached: Power=%g, Daily=%g, Total=%g, Status=%d, IP='%s'",
              mCachedTotalPower, mCachedTotalYieldDay, mCachedTotalYieldTotal, mCachedIsprod, mCachedIP.c_str());
    Log.info(DebugPrint::Function::Display, "ePaper: Pending: Power=%g, Daily=%g, Total=%g, Status=%d, IP='%s'",
              mPendingTotalPower, mPendingTotalYieldDay, mPendingTotalYieldTotal, mPendingIsprod, mPendingIp.c_str());
    #endif

    // Header prüfen (mit Toggle-Timing)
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

    // Symbole prüfen
    if (forceAll || !mStaticSymbolsDrawn) {
        mNeedSymbolsUpdate = true;
        hasChanges = true;
        mUpdateStats.symbolsUpdates++;
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: ✓ Symbols need update (drawn=%s)", mStaticSymbolsDrawn ? "YES" : "NO");
        #endif
    }

    // TRACK: Welche Daten-Updates anstehen (für Footer-Logic)
    bool dataUpdatesDetected = false;

    // Power prüfen (1W Toleranz für weniger Flackern)
    bool powerChanged = hasValueChanged(mPendingTotalPower, mCachedTotalPower, 1.0f);
    if (forceAll || powerChanged) {
        mNeedPowerUpdate = true;
        hasChanges = true;
        mUpdateStats.powerUpdates++;
        dataUpdatesDetected = true; // Daten-Update erkannt
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: ✓ Power needs update (changed=%s, diff=%g)",
                  powerChanged ? "YES" : "NO", fabs(mPendingTotalPower - mCachedTotalPower));
        #endif
    }

    // Daily Energy prüfen (1Wh Toleranz)
    bool dailyChanged = hasValueChanged(mPendingTotalYieldDay, mCachedTotalYieldDay, 1.0f);
    if (forceAll || dailyChanged) {
        mNeedDailyUpdate = true;
        hasChanges = true;
        mUpdateStats.dailyUpdates++;
        dataUpdatesDetected = true; // Daten-Update erkannt

        // Unit-Änderung prüfen
        bool useKilo = (mPendingTotalYieldDay >= 10000);
        String newUnit = useKilo ? "kWh" : "Wh";
        if (forceAll || (newUnit != mCachedDailyUnit)) {
            mNeedDailyUnitUpdate = true;
            #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
            Log.info(DebugPrint::Function::Display, "ePaper: ✓ Daily unit change: %s → %s", mCachedDailyUnit.c_str(), newUnit.c_str());
            #endif
        }

        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: ✓ Daily needs update (changed=%s, diff=%g)",
                  dailyChanged ? "YES" : "NO", fabs(mPendingTotalYieldDay - mCachedTotalYieldDay));
        #endif
    }

    // Total Energy prüfen (1kWh Toleranz)
    bool totalChanged = hasValueChanged(mPendingTotalYieldTotal, mCachedTotalYieldTotal, 1.0f);
    if (forceAll || totalChanged) {
        mNeedTotalUpdate = true;
        hasChanges = true;
        mUpdateStats.totalUpdates++;
        dataUpdatesDetected = true; // Daten-Update erkannt

        // Unit-Änderung prüfen
        bool useMega = (mPendingTotalYieldTotal >= 10000);
        String newUnit = useMega ? "MWh" : "kWh";
        if (forceAll || (newUnit != mCachedTotalUnit)) {
            mNeedTotalUnitUpdate = true;
            #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
            Log.info(DebugPrint::Function::Display, "ePaper: ✓ Total unit change: %s → %s", mCachedTotalUnit.c_str(), newUnit.c_str());
            #endif
        }

        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: ✓ Total needs update (changed=%s, diff=%g)",
                  totalChanged ? "YES" : "NO", fabs(mPendingTotalYieldTotal - mCachedTotalYieldTotal));
        #endif
    }

    // Status prüfen
    if (forceAll || (mPendingIsprod != mCachedIsprod)) {
        mNeedStatusUpdate = true;
        hasChanges = true;
        mUpdateStats.statusUpdates++;
        dataUpdatesDetected = true; // Daten-Update erkannt
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: ✓ Status needs update (%d → %d)", mCachedIsprod, mPendingIsprod);
        #endif
    }

    // FOOTER-LOGIC: Footer bei ALLEN Daten-Updates aktualisieren
    bool currentHasProduction = (mPendingIsprod > 0) && (mPendingTotalPower > 0);
    if (forceAll ||
        (currentHasProduction != mCachedHasProduction) ||
        (mPendingNetworkConnected != mCachedNetworkConnected) ||
        dataUpdatesDetected) { // NEU: Footer bei ALLEN Daten-Änderungen aktualisieren

        mNeedFooterUpdate = true;
        hasChanges = true;
        mUpdateStats.footerUpdates++;
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: ✓ Footer needs update (production=%s, dataUpdates=%s)",
                  currentHasProduction ? "YES" : "NO", dataUpdatesDetected ? "YES" : "NO");
        #endif
    }

    if (mFirstDisplayAfterBoot && hasChanges) {
        mFirstDisplayAfterBoot = false;
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: First boot flag cleared");
        #endif
    }

    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
    Log.info(DebugPrint::Function::Display, "ePaper: Check result: %s (H:%s S:%s P:%s D:%s T:%s St:%s F:%s)",
              hasChanges ? "CHANGES" : "NO_CHANGES",
              mNeedHeaderUpdate ? "Y" : "N",
              mNeedSymbolsUpdate ? "Y" : "N",
              mNeedPowerUpdate ? "Y" : "N",
              mNeedDailyUpdate ? "Y" : "N",
              mNeedTotalUpdate ? "Y" : "N",
              mNeedStatusUpdate ? "Y" : "N",
              mNeedFooterUpdate ? "Y" : "N");
    #endif

    // _changed setzen wenn relevante Daten-Updates anstehen
    if (dataUpdatesDetected) {
        _changed = true;
    }

    return hasChanges;
}

// ===========================================================================
// RENDER-FUNKTIONEN - Direkt auf dem Display zeichnen (ohne setPartialWindow)
// ===========================================================================

void DisplayEPaper154::renderHeader() {
    // Toggle zwischen IP und Devicename
    static bool showDeviceName = false;
    static uint32_t lastToggle = 0;

    if (mPendingNetworkConnected && (millis() - lastToggle > 60000)) {
        showDeviceName = !showDeviceName;
        lastToggle = millis();
    }

    // Schwarzer Balken
    _display->fillRect(HEADER_REGION.x, HEADER_REGION.y, HEADER_REGION.width, HEADER_REGION.height, GxEPD_WHITE);
    _display->fillRect(HEADER_REGION.x, HEADER_REGION.y, HEADER_REGION.width, HEADER_REGION.height, GxEPD_BLACK);

    // Text in weiß
    _display->setFont(&FreeSansBold9pt7b);
    _display->setTextColor(GxEPD_WHITE);

    String headerText;
    if (!mPendingNetworkConnected) {
        headerText = STR_NO_WIFI;
    } else if (showDeviceName) {
        headerText = mPendingDeviceName;
    } else {
        headerText = mPendingIp;
    }

    snprintf(_fmtText, EPAPER_MAX_TEXT_LEN, "%s", headerText.c_str());

    int16_t x, y;
    uint16_t w, h;
    _display->getTextBounds(_fmtText, 0, 0, &x, &y, &w, &h);

    int16_t text_x = (int16_t)((HEADER_REGION.width - w) / 2 - x);
    int16_t text_y = (int16_t)(HEADER_REGION.y + HEADER_REGION.height - 4);

    _display->setCursor(text_x, text_y);
    _display->print(_fmtText);
    _display->setTextColor(GxEPD_BLACK);

    mCachedIP = mPendingIp;
    mCachedNetworkConnected = mPendingNetworkConnected;
}

void DisplayEPaper154::renderStaticSymbols() {
    // Bereich löschen
    _display->fillRect(0, DAILY_REGION.y, 40, (int16_t)(STATUS_REGION.y - DAILY_REGION.y + 22), GxEPD_WHITE);

    // Symbole aus imagedata.h verwenden
    _display->drawInvertedBitmap(SYMBOL_X, DAILY_REGION.y, myToday, 30, 30, GxEPD_BLACK);
    _display->drawInvertedBitmap(SYMBOL_X, TOTAL_REGION.y, mySigma, 30, 30, GxEPD_BLACK);
    _display->drawInvertedBitmap(SYMBOL_X + 5, (int16_t)(STATUS_REGION.y + 2), myWR, 20, 20, GxEPD_BLACK);

    mStaticSymbolsDrawn = true;
}

void DisplayEPaper154::renderPower() {
    // Bereich löschen
    _display->fillRect(POWER_REGION.x, POWER_REGION.y, POWER_REGION.width, POWER_REGION.height, GxEPD_WHITE);

    // Leistung formatieren
    formatPowerText(mPendingTotalPower, _fmtText, EPAPER_MAX_TEXT_LEN);

    _display->setFont(&FreeSans24pt7b);
    _display->setTextColor(GxEPD_BLACK);

    int16_t x, y;
    uint16_t w, h;
    _display->getTextBounds(_fmtText, 0, 0, &x, &y, &w, &h);

    int16_t text_x = (int16_t)((POWER_REGION.width - w) / 2 - x);
    int16_t text_y = (int16_t)((POWER_REGION.y + POWER_REGION.height - 10));

    _display->setCursor(text_x, text_y);
    _display->print(_fmtText);

    mCachedTotalPower = mPendingTotalPower;
}

void DisplayEPaper154::renderDailyEnergy() {
    // Bereich löschen
    _display->fillRect(40, DAILY_REGION.y, 160, DAILY_REGION.height, GxEPD_WHITE);

    // Einheit bestimmen
    bool useKilo;
    char energyText[20];
    formatEnergyText(mPendingTotalYieldDay, energyText, sizeof(energyText), useKilo);
    String unit = useKilo ? "kWh" : "Wh";

    // Zahl zentriert rendern
    _display->setFont(&FreeSans18pt7b);
    _display->setTextColor(GxEPD_BLACK);

    int16_t x, y;
    uint16_t w, h;
    _display->getTextBounds(energyText, 0, 0, &x, &y, &w, &h);

    int16_t text_x = (int16_t)(40 + (100 - w) / 2 - x);
    _display->setCursor(text_x, (int16_t)(DAILY_REGION.y + 26));
    _display->print(energyText);

    // Einheit rechtsbündig
    _display->setFont(&FreeSans12pt7b);
    int16_t unit_x = (unit == "kWh") ? 149 : 162;
    _display->setCursor(unit_x, (int16_t)(DAILY_REGION.y + 24));
    _display->print(unit);

    mCachedTotalYieldDay = mPendingTotalYieldDay;
    mCachedDailyUnit = unit;
}

void DisplayEPaper154::renderTotalEnergy() {
    // Bereich löschen
    _display->fillRect(40, TOTAL_REGION.y, 160, TOTAL_REGION.height, GxEPD_WHITE);

    // Einheit bestimmen
    bool useMega = (mPendingTotalYieldTotal >= 10000);
    char energyText[20];
    if (useMega) {
        snprintf(energyText, sizeof(energyText), "%.2f", mPendingTotalYieldTotal / 1000.0f);
    } else {
        snprintf(energyText, sizeof(energyText), "%.0f", mPendingTotalYieldTotal);
    }
    String unit = useMega ? "MWh" : "kWh";

    // Zahl zentriert rendern
    _display->setFont(&FreeSans18pt7b);
    _display->setTextColor(GxEPD_BLACK);

    int16_t x, y;
    uint16_t w, h;
    _display->getTextBounds(energyText, 0, 0, &x, &y, &w, &h);

    int16_t text_x = (int16_t)(40 + (100 - w) / 2 - x);
    _display->setCursor(text_x, (int16_t)(TOTAL_REGION.y + 26));
    _display->print(energyText);

    // Einheit rechtsbündig
    _display->setFont(&FreeSans12pt7b);
    int16_t unit_x = (unit == "MWh") ? 147 : 149;
    _display->setCursor(unit_x, (int16_t)(TOTAL_REGION.y + 24));
    _display->print(unit);

    mCachedTotalYieldTotal = mPendingTotalYieldTotal;
    mCachedTotalUnit = unit;
}

void DisplayEPaper154::renderStatus() {
    // Bereich löschen
    _display->fillRect(40, STATUS_REGION.y, 120, STATUS_REGION.height, GxEPD_WHITE);

    _display->setFont(&FreeSans12pt7b);
    _display->setTextColor(GxEPD_BLACK);

    if (mPendingIsprod == 0) {
        snprintf(_fmtText, EPAPER_MAX_TEXT_LEN, STR_OFFLINE);
    } else {
        snprintf(_fmtText, EPAPER_MAX_TEXT_LEN, "%d %s", mPendingIsprod, STR_ONLINE);
    }

    _display->setCursor(60, (int16_t)(STATUS_REGION.y + 19));
    _display->print(_fmtText);

    mCachedIsprod = mPendingIsprod;
}

void DisplayEPaper154::renderFooter() {
    bool currentHasProduction = (mPendingIsprod > 0) && (mPendingTotalPower > 0);

    // Schwarzer Balken
    _display->fillRect(FOOTER_REGION.x, FOOTER_REGION.y, FOOTER_REGION.width, FOOTER_REGION.height, GxEPD_WHITE);
    _display->fillRect(FOOTER_REGION.x, FOOTER_REGION.y, FOOTER_REGION.width, FOOTER_REGION.height, GxEPD_BLACK);

    _display->setFont(&FreeSansBold9pt7b);
    _display->setTextColor(GxEPD_WHITE);

    // FIXED: Check NTP synchronization before showing timestamp
    time_t now = Timer.getTimestamp();
    bool ntpSynced = (now >= 946684800); // After year 2000

    // Footer logic with NTP check
    if (!mPendingNetworkConnected) {
        // Priority 1: WiFi status when no connection
        snprintf(_fmtText, EPAPER_MAX_TEXT_LEN, STR_NO_WIFI);
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: Footer showing WiFi status (no connection)");
        #endif
    } else if (currentHasProduction && ntpSynced) {
        // Priority 2: Timestamp when active production AND time is synced
        snprintf(_fmtText, EPAPER_MAX_TEXT_LEN, "%s", ah::getDateTimeStr(Timer.getTimestamp()).c_str());
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: Footer showing timestamp (production active, NTP synced)");
        #endif
    } else if (_changed && ntpSynced) {
        // Priority 3: Timestamp when data changed AND time is synced
        snprintf(_fmtText, EPAPER_MAX_TEXT_LEN, "%s", ah::getDateTimeStr(Timer.getTimestamp()).c_str());
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: Footer showing timestamp (data changed, NTP synced)");
        #endif
    } else {
        // Priority 4: Version when no production/changes OR time not synced
        snprintf(_fmtText, EPAPER_MAX_TEXT_LEN, "%s: %s", STR_VERSION, VERSION_STRING);
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "ePaper: Footer showing version (no changes/production OR NTP not synced)");
        #endif
    }

    int16_t x, y;
    uint16_t w, h;
    _display->getTextBounds(_fmtText, 0, 0, &x, &y, &w, &h);

    int16_t text_x = (int16_t)((FOOTER_REGION.width - w) / 2 - x);
    int16_t text_y = (int16_t)(FOOTER_REGION.y + FOOTER_REGION.height - 4);

    _display->setCursor(text_x, text_y);
    _display->print(_fmtText);
    _display->setTextColor(GxEPD_BLACK);

    // Cache aktualisieren
    mCachedHasProduction = currentHasProduction;

    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
    Log.info(DebugPrint::Function::Display, "ePaper: Footer rendered - Production=%s, Network=%s, Changed=%s, Text='%s'",
              currentHasProduction ? "YES" : "NO",
              mPendingNetworkConnected ? "YES" : "NO",
              _changed ? "YES" : "NO",
              ntpSynced ? "YES" : "NO",
              _fmtText);
    #endif
}

void DisplayEPaper154::renderDailyValueOnly() {
    // Nur Zahlenbereich löschen und rendern
    _display->fillRect(40, DAILY_REGION.y, 100, DAILY_REGION.height, GxEPD_WHITE);

    bool useKilo;
    char energyText[20];
    formatEnergyText(mPendingTotalYieldDay, energyText, sizeof(energyText), useKilo);

    _display->setFont(&FreeSans18pt7b);
    _display->setTextColor(GxEPD_BLACK);

    int16_t x, y;
    uint16_t w, h;
    _display->getTextBounds(energyText, 0, 0, &x, &y, &w, &h);

    int16_t text_x = (int16_t)(40 + (100 - w) / 2 - x);
    _display->setCursor(text_x, (int16_t)(DAILY_REGION.y + 26));
    _display->print(energyText);

    mCachedTotalYieldDay = mPendingTotalYieldDay;
}

void DisplayEPaper154::renderTotalValueOnly() {
    // Nur Zahlenbereich löschen und rendern
    _display->fillRect(40, TOTAL_REGION.y, 100, TOTAL_REGION.height, GxEPD_WHITE);

    bool useMega = (mPendingTotalYieldTotal >= 10000);
    char energyText[20];
    if (useMega) {
        snprintf(energyText, sizeof(energyText), "%.2f", mPendingTotalYieldTotal / 1000.0f);
    } else {
        snprintf(energyText, sizeof(energyText), "%.0f", mPendingTotalYieldTotal);
    }

    _display->setFont(&FreeSans18pt7b);
    _display->setTextColor(GxEPD_BLACK);

    int16_t x, y;
    uint16_t w, h;
    _display->getTextBounds(energyText, 0, 0, &x, &y, &w, &h);

    int16_t text_x = (int16_t)(40 + (100 - w) / 2 - x);
    _display->setCursor(text_x, (int16_t)(TOTAL_REGION.y + 26));
    _display->print(energyText);

    mCachedTotalYieldTotal = mPendingTotalYieldTotal;
}

// =============================================================================
// HILFSFUNKTIONEN
// =============================================================================

bool DisplayEPaper154::hasValueChanged(float newValue, float& cachedValue, float threshold) {
    if (cachedValue < 0) {  // Erster Aufruf
        cachedValue = newValue;
        return true;
    }

    if (fabs(newValue - cachedValue) >= threshold) {
        return true;
    }

    return false;
}

bool DisplayEPaper154::hasStringChanged(const String& newValue, String& cachedValue) {
    if (cachedValue.length() == 0) {  // Erster Aufruf
        cachedValue = newValue;
        return true;
    }

    if (newValue != cachedValue) {
        return true;
    }
    return false;
}

void DisplayEPaper154::formatPowerText(float power, char* buffer, size_t bufferSize) {
    if (power >= 10000) {
        snprintf(buffer, bufferSize, "%.1f kW", power / 1000.0f);
    } else {
        snprintf(buffer, bufferSize, "%.0f W", power);
    }
}

void DisplayEPaper154::formatEnergyText(float energy, char* buffer, size_t bufferSize, bool& useKilo) {
    useKilo = (energy >= 10000);
    if (useKilo) {
        snprintf(buffer, bufferSize, "%.1f", energy / 1000.0f);
    } else {
        snprintf(buffer, bufferSize, "%.0f", energy);
    }
}

void DisplayEPaper154::resetAsyncState() {
    mAsyncStep = AsyncDisplayStep::IDLE;
    mAsyncUpdateRequested = false;
    _changed = false;

    // Update-Flags zurücksetzen
    mNeedHeaderUpdate = false;
    mNeedSymbolsUpdate = false;
    mNeedPowerUpdate = false;
    mNeedDailyUpdate = false;
    mNeedDailyUnitUpdate = false;
    mNeedTotalUpdate = false;
    mNeedTotalUnitUpdate = false;
    mNeedStatusUpdate = false;
    mNeedFooterUpdate = false;
}

#endif  // ESP32

#endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154*/

#endif /*ENABLE_PLUGIN_DISPLAY*/
