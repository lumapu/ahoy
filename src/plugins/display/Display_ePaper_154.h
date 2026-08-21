//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __DISPLAY_EPAPER_154_HPP__
#define __DISPLAY_EPAPER_154_HPP__

#if defined(ENABLE_PLUGIN_DISPLAY)

#if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154)

#if defined(ESP32)

// uncomment next line to use class GFX of library GFX_Root instead of Adafruit_GFX, to use less code and ram
// #include <GFX.h>
// base class GxEPD2_GFX can be used to pass references or pointers to the display instance as parameter, uses ~1.2k more code
// enable GxEPD2_GFX base class
#define ENABLE_GxEPD2_GFX 1

#define EPAPER_MAX_TEXT_LEN     35

#include <GxEPD2_BW.h>
#if defined(SPI_HAL)
#include "plugins/display/epdHal.h"
#else
#include <SPI.h>
#endif

// FreeFonts from Adafruit_GFX
#include <Fonts/FreeSans12pt7b.h>
#include <Fonts/FreeSans18pt7b.h>
#include <Fonts/FreeSans24pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>

class DisplayEPaper154 {
    public:
        DisplayEPaper154();
        void fullRefresh();
        void init(uint8_t type, uint8_t _CS, uint8_t _DC, uint8_t _RST, uint8_t _BUSY, uint8_t _SCK, uint8_t _MOSI);
        void config(uint8_t rotation, bool enPowerSave);
        void refreshLoop();
        void tickerSecond();

        void requestAsyncUpdate(float totalPower, float totalYieldDay, float totalYieldTotal, uint8_t isprod, String ip, bool networkConnected, String deviceName = "");
        void processAsyncUpdate();
        bool isAsyncUpdateActive() const;

        // Performance-Monitoring für busyCallback
        void printBusyStatistics() const;
        static uint32_t mTotalDisplayUpdates;
        static uint32_t mTotalBusyTime;
        static uint32_t mMaxBusyTime;
        static uint32_t mMinBusyTime;


    private:
        // Display-Bereiche Definitionen
        struct DisplayRegion {
            int16_t x, y, width, height;
        };

        static const DisplayRegion HEADER_REGION;
        static const DisplayRegion POWER_REGION;
        static const DisplayRegion DAILY_REGION;
        static const DisplayRegion TOTAL_REGION;
        static const DisplayRegion STATUS_REGION;
        static const DisplayRegion FOOTER_REGION;

        // Symbol-Position
        static const int16_t SYMBOL_X;

        // Update-Statistiken
        struct UpdateStatistics {
            uint32_t totalRequests;
            uint32_t headerUpdates;
            uint32_t symbolsUpdates;
            uint32_t powerUpdates;
            uint32_t dailyUpdates;
            uint32_t totalUpdates;
            uint32_t statusUpdates;
            uint32_t footerUpdates;

            UpdateStatistics() : totalRequests(0), headerUpdates(0), symbolsUpdates(0),
                                powerUpdates(0), dailyUpdates(0), totalUpdates(0),
                                statusUpdates(0), footerUpdates(0) {}
        };

        UpdateStatistics mUpdateStats;
        void printUpdateStatistics() const;

        // Refresh-Status für Logo-Anzeige
        enum class RefreshStatus : uint8_t {
            DONE,
            BLACK,
            WHITE,
            PARTITIALS,
            LOGO,
            LOGO_WAIT
        };

        enum class AsyncDisplayStep : uint8_t {
            IDLE = 0,
            CHECK_CHANGES = 1,
            LOGO_TRANSITION = 2,
            CONTENT_RENDER = 3,
            STEP_SYMBOLS = 4,
            STEP_HEADER = 5,
            STEP_POWER = 6,
            STEP_DAILY = 7,
            STEP_TOTAL = 8,
            STEP_STATUS = 9,
            STEP_FOOTER = 10,
            POWER_OFF = 11,
            COMPLETE = 12
        };

        // Render-Funktionen für Combined Render
        void renderHeader();
        void renderStaticSymbols();
        void renderPower();
        void renderDailyEnergy();
        void renderTotalEnergy();
        void renderStatus();
        void renderFooter();

        // Neue Value-Only Render-Funkrionen
        void renderDailyValueOnly();
        void renderTotalValueOnly();

        // Hilfsfunktionen
        bool hasValueChanged(float newValue, float& cachedValue, float threshold = 0.5f);
        bool hasStringChanged(const String& newValue, String& cachedValue);
        void formatPowerText(float power, char* buffer, size_t bufferSize);
        void formatEnergyText(float energy, char* buffer, size_t bufferSize, bool& useKilo);

        // Async-Update System
        void resetAsyncState();
        bool checkForChanges();
        bool renderCompleteDisplay();

        // Display-Variablen
        uint8_t mDisplayRotation;
        bool _changed = false;
        char _fmtText[EPAPER_MAX_TEXT_LEN];
        GxEPD2_GFX* _display;
        bool mEnPowerSave;
        RefreshStatus mRefreshState;

        uint8_t mSecondCnt;
        bool mLogoDisplayed;

        // Async-Update Variablen
        AsyncDisplayStep mAsyncStep;
        unsigned long mAsyncStartTime;
        float mPendingTotalPower;
        float mPendingTotalYieldDay;
        float mPendingTotalYieldTotal;
        uint8_t mPendingIsprod;
        String mPendingIp;
        String mPendingDeviceName;
        bool mPendingNetworkConnected;
        bool mAsyncUpdateRequested;

        // Cache für intelligente Updates (nur bei Änderung rendern)
        String mCachedIP;
        bool mCachedNetworkConnected;
        float mCachedTotalPower;
        float mCachedTotalYieldDay;
        float mCachedTotalYieldTotal;
        uint8_t mCachedIsprod;
        bool mStaticSymbolsDrawn;
        String mCachedDailyUnit;
        String mCachedTotalUnit;
        bool mCachedHasProduction;
        bool mFirstDisplayAfterBoot;

        // Update-Flags für diesen Zyklus
        bool mNeedSymbolsUpdate;
        bool mNeedHeaderUpdate;
        bool mNeedPowerUpdate;
        bool mNeedDailyUpdate;
        bool mNeedDailyUnitUpdate;
        bool mNeedTotalUpdate;
        bool mNeedTotalUnitUpdate;
        bool mNeedStatusUpdate;
        bool mNeedFooterUpdate;

        #if defined(SPI_HAL)
        epdHal hal;
        #endif
};

// Globale busyCallback-Funktionen (müssen außerhalb der Klasse sein)
void IRAM_ATTR displayBusyCallback154(const void* p);
void resetBusyStats154();

#endif /*ESP32*/

#endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154*/

#endif /*ENABLE_PLUGIN_DISPLAY*/

#endif /*__DISPLAY_EPAPER_154_HPP__*/
