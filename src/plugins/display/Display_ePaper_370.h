//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __DISPLAY_EPAPER_370_HPP__
#define __DISPLAY_EPAPER_370_HPP__

#if defined(ENABLE_PLUGIN_DISPLAY)

#if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_370)

#if defined(ESP32)

#define ENABLE_GxEPD2_GFX 1
#define EPAPER_MAX_TEXT_LEN     35

#include <GxEPD2_BW.h>
#if defined(SPI_HAL)
#include "epdHal.h"
#else
#include <SPI.h>
#endif

// FreeFonts from Adafruit_GFX
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSans12pt7b.h>
#include <Fonts/FreeSans18pt7b.h>
#include <Fonts/FreeSans24pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>

// Forward declaration für App-Interface
class IApp;

class DisplayEPaper370 {
    public:
        DisplayEPaper370();
        void fullRefresh();
        void init(uint8_t type, uint8_t _CS, uint8_t _DC, uint8_t _RST, uint8_t _BUSY, uint8_t _SCK, uint8_t _MOSI);
        void config(uint8_t rotation, bool enPowerSave);
        void refreshLoop();
        void tickerSecond();

        void requestAsyncUpdate(float totalPower, float totalYieldDay, float totalYieldTotal,
                               uint8_t isprod, String ip, bool networkConnected, String deviceName = "",
                               int8_t wifiRssi = -99, int8_t radioRssi = -99);
        void processAsyncUpdate();
        bool isAsyncUpdateActive() const;

        void setApp(IApp* appPtr) { mApp = appPtr; }
        void setExtraInfo(float weekly, float monthly, float yearly, int8_t wifiSignal);

        // Performance-Monitoring
        void printBusyStatistics() const;
        static uint32_t mTotalDisplayUpdates;
        static uint32_t mTotalBusyTime;
        static uint32_t mMaxBusyTime;
        static uint32_t mMinBusyTime;

    private:
        // App-Interface
        IApp* mApp;

        // Extra-Info Struktur
        struct ExtraInfo {
            float weeklyYield;
            float monthlyYield;
            float yearlyYield;
            int8_t wifiSignal;
            int8_t RadioSignal;
            bool hasExtraData;
        };
        ExtraInfo mExtraInfo;
        bool mExtraInfoChanged;

        // Hourly Chart
        struct HourlyChart {
            float currentHourlyValues[24];
            float previousHourlyValues[24];
            float maxValue;
            uint8_t currentHour;
            float lastYieldDay;
            bool isInitialized;
            uint32_t lastMidnightCheck;
            bool chartDisplayMode;
            uint32_t lastModeSwitch;
        };
        HourlyChart mHourlyChart;

        // Display-Bereiche
        struct DisplayRegion {
            int16_t x, y, width, height;
        };

        // Update-Statistiken
        struct UpdateStatistics {
            uint32_t totalRequests;
            uint32_t headerUpdates;
            uint32_t symbolsUpdates;
            uint32_t mqttUpdates;
            uint32_t wifiUpdates;
            uint32_t radioUpdates;
            uint32_t powerUpdates;
            uint32_t dailyUpdates;
            uint32_t totalUpdates;
            uint32_t statusUpdates;
            uint32_t extraUpdates;
            uint32_t footerUpdates;

            UpdateStatistics() : totalRequests(0), headerUpdates(0), symbolsUpdates(0),
                                mqttUpdates(0), wifiUpdates(0), radioUpdates(0),
                                powerUpdates(0), dailyUpdates(0), totalUpdates(0),
                                statusUpdates(0), extraUpdates(0), footerUpdates(0) {}
        };

        UpdateStatistics mUpdateStats;
        void printUpdateStatistics() const;

        // LANDSCAPE Regions (480x280)
        static const DisplayRegion HEADER_REGION_LANDSCAPE;
        static const DisplayRegion MQTT_REGION_LANDSCAPE;
        static const DisplayRegion POWER_REGION_LANDSCAPE;
        static const DisplayRegion WIFI_REGION_LANDSCAPE;
        static const DisplayRegion DAILY_REGION_LANDSCAPE;
        static const DisplayRegion TOTAL_REGION_LANDSCAPE;
        static const DisplayRegion STATUS_REGION_LANDSCAPE;
        static const DisplayRegion FOOTER_REGION_LANDSCAPE;

        // PORTRAIT Regions (280x480)
        static const DisplayRegion HEADER_REGION_PORTRAIT;
        static const DisplayRegion POWER_REGION_PORTRAIT;
        static const DisplayRegion DAILY_REGION_PORTRAIT;
        static const DisplayRegion TOTAL_REGION_PORTRAIT;
        static const DisplayRegion STATUS_REGION_PORTRAIT;
        static const DisplayRegion EXTRA_REGION_PORTRAIT;
        static const DisplayRegion WIFI_REGION_PORTRAIT;
        static const DisplayRegion RADIO_REGION_PORTRAIT;
        static const DisplayRegion FOOTER_REGION_PORTRAIT;

        // Active regions
        DisplayRegion mHeaderRegion;
        DisplayRegion mPowerRegion;
        DisplayRegion mDailyRegion;
        DisplayRegion mTotalRegion;
        DisplayRegion mStatusRegion;
        DisplayRegion mExtraRegion;
        DisplayRegion mMqttRegion;
        DisplayRegion mWifiRegion;
        DisplayRegion mRadioRegion;
        DisplayRegion mFooterRegion;

        // Symbol-Positionen
        static const int16_t SYMBOL_X_LANDSCAPE;
        static const int16_t SYMBOL_X_PORTRAIT;
        int16_t mSymbolX;

        // Display Orientation
        enum class DisplayOrientation : uint8_t {
            LANDSCAPE,
            PORTRAIT
        };
        DisplayOrientation mCurrentOrientation;

        // Refresh-Status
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
            STEP_MQTT = 6,
            STEP_WIFI = 7,
            STEP_RADIO = 8,
            STEP_POWER = 9,
            STEP_DAILY = 10,
            STEP_TOTAL = 11,
            STEP_STATUS = 12,
            STEP_EXTRA = 13,
            STEP_FOOTER = 14,
            POWER_OFF = 15,
            COMPLETE = 16
        };

        // Render-Funktionen
        void renderHeader();
        void renderStaticSymbols();
        void renderPower();
        void renderDailyEnergy();
        void renderTotalEnergy();
        void renderStatus();
        void renderExtraInfo();
        void renderNormalExtraInfo();
        void renderHourlyChart();
        void renderMqtt();
        void renderWifi();
        void renderRadio();
        void renderFooter();
        void renderBootLogo();
        void drawWifiSignalBars(int16_t x, int16_t y, int16_t rssi);
        void drawRadioSignalBars(int16_t x, int16_t y, int16_t rssi);

        // Hilfsfunktionen
        void detectOrientation();
        void updateLayoutRegions();
        void initializeHourlyChart();
        bool hasValueChanged(float newValue, float& cachedValue, float threshold = 0.5f);
        bool hasStringChanged(const String& newValue, String& cachedValue);
        void formatPowerText(float power, char* buffer, size_t bufferSize);
        void formatEnergyText(float energy, char* buffer, size_t bufferSize, bool& useKilo);
        void resetAsyncState();
        bool checkForChanges();
        bool shouldShowChart() const;
        void updateExtraInfoFromApp();
        void updateHourlyData(float currentYieldDay);
        void checkMidnightReset();

        // Font-Auswahl
        const GFXfont* getPowerFont();
        const GFXfont* getEnergyFont();
        const GFXfont* getStatusFont();
        const GFXfont* getHeaderFont();
        const GFXfont* getFooterFont();
        const GFXfont* getExtraFont();
        const GFXfont* getExtraUnitFont();

        // Display-Variablen
        uint8_t mDisplayRotation;
        bool _changed;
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
        int16_t mPendingWifiSignal;
        int8_t mPendingRadioSignal;
        bool mPendingMqttConnected;
        bool mAsyncUpdateRequested;

        // Cache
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

        // Update-Flags
        bool mNeedSymbolsUpdate;
        bool mNeedHeaderUpdate;
        bool mNeedPowerUpdate;
        bool mNeedDailyUpdate;
        bool mNeedDailyUnitUpdate;
        bool mNeedTotalUpdate;
        bool mNeedTotalUnitUpdate;
        bool mNeedStatusUpdate;
        bool mNeedExtraUpdate;
        bool mNeedWifiUpdate;
        bool mNeedRadioUpdate;
        bool mNeedMqttUpdate;
        bool mNeedFooterUpdate;

        #if defined(SPI_HAL)
        epdHal hal;
        #endif
};

// Globale busyCallback-Funktionen
void IRAM_ATTR displayBusyCallback370(const void* p);
void resetBusyStats370();

#endif /*ESP32*/

#endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_370*/

#endif /*ENABLE_PLUGIN_DISPLAY*/

#endif /*__DISPLAY_EPAPER_370_HPP__*/
