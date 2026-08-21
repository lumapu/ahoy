//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __DISPLAY_EPAPER_579_HPP__
#define __DISPLAY_EPAPER_579_HPP__

#if defined(ENABLE_PLUGIN_DISPLAY)

#if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_579)

#if defined(ESP32)

#define ENABLE_GxEPD2_GFX 1
#define EPAPER_MAX_TEXT_LEN     35

#include <HTTPClient.h>
#include <ArduinoJson.h>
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

// ============================================================================
// RTC MEMORY - Gemeinsam für ALLE Display-Typen
// Überlebt Software-Reboots (ESP.restart())
// ============================================================================
RTC_DATA_ATTR extern float rtc_hourlyCurrentValues[24];
RTC_DATA_ATTR extern float rtc_hourlyPreviousValues[24];
RTC_DATA_ATTR extern float rtc_hourlyMaxValue;
RTC_DATA_ATTR extern float rtc_hourlyLastYieldDay;
RTC_DATA_ATTR extern uint8_t rtc_hourlyCurrentHour;
RTC_DATA_ATTR extern bool rtc_hourlyInitialized;

RTC_DATA_ATTR extern float rtc_forecastWattsPerHour[24];
RTC_DATA_ATTR extern float rtc_actualWattsPerHour[24];
RTC_DATA_ATTR extern float rtc_forecastCumulativeWh[24];
RTC_DATA_ATTR extern float rtc_actualCumulativeWh[24];
RTC_DATA_ATTR extern float rtc_forecastMaxWattsPerHour;
RTC_DATA_ATTR extern float rtc_forecastMaxCumulativeWh;
RTC_DATA_ATTR extern uint8_t rtc_forecastCurrentHour;
RTC_DATA_ATTR extern bool rtc_forecastInitialized;
RTC_DATA_ATTR extern uint32_t rtc_forecastLastApiUpdate;

RTC_DATA_ATTR extern uint32_t rtc_chartMagic;  // Validierung: 0xC4A27DA7
RTC_DATA_ATTR extern bool rtc_dataValid;

class DisplayEPaper579 {
    public:
        DisplayEPaper579();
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

        // Solar Forecast
        void tickForecastUpdate();

    private:
        // App-Interface
        IApp* mApp;

        // Extra-Info Struktur
        struct ExtraInfo {
            float weeklyYield;
            float monthlyYield;
            float yearlyYield;
            int8_t wifiSignal;
            int8_t radioSignal;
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
        };
        HourlyChart mHourlyChart;

        // Forecast Chart
        struct ForecastChart {
            float forecastWattsPerHour[24];
            float actualWattsPerHour[24];
            float forecastCumulativeWh[24];
            float actualCumulativeWh[24];
            float maxWattsPerHour;
            float maxCumulativeWh;
            bool isInitialized;
            uint32_t lastApiUpdate;
            uint8_t currentHour;
            String apiUrl;
        };
        ForecastChart mForecastChart;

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
            uint32_t forec1Updates;
            uint32_t forec2Updates;
            uint32_t hourlyUpdates;
            uint32_t extraUpdates;
            uint32_t footerUpdates;

            UpdateStatistics() : totalRequests(0), headerUpdates(0), symbolsUpdates(0),
                                 mqttUpdates(0), wifiUpdates(0), radioUpdates(0),
                                 powerUpdates(0), dailyUpdates(0), totalUpdates(0),
                                 statusUpdates(0), forec1Updates(0), forec2Updates(0),
                                 hourlyUpdates(0), extraUpdates(0), footerUpdates(0) {}
        };

        UpdateStatistics mUpdateStats;
        void printUpdateStatistics() const;

        // LANDSCAPE Regions (792x272)
        static const DisplayRegion HOURLY_REGION_LANDSCAPE;
        static const DisplayRegion EXTRA_REGION_LANDSCAPE;
        static const DisplayRegion WIFI_REGION_LANDSCAPE;
        static const DisplayRegion HEADER_REGION_LANDSCAPE;
        static const DisplayRegion POWER_REGION_LANDSCAPE;
        static const DisplayRegion DAILY_REGION_LANDSCAPE;
        static const DisplayRegion TOTAL_REGION_LANDSCAPE;
        static const DisplayRegion STATUS_REGION_LANDSCAPE;
        static const DisplayRegion FOOTER_REGION_LANDSCAPE;
        static const DisplayRegion FOREC1_REGION_LANDSCAPE;
        static const DisplayRegion FOREC2_REGION_LANDSCAPE;
        static const DisplayRegion RADIO_REGION_LANDSCAPE;
        static const DisplayRegion MQTT_REGION_LANDSCAPE;

        // PORTRAIT Regions (272x792)
        static const DisplayRegion HEADER_REGION_PORTRAIT;
        static const DisplayRegion POWER_REGION_PORTRAIT;
        static const DisplayRegion DAILY_REGION_PORTRAIT;
        static const DisplayRegion TOTAL_REGION_PORTRAIT;
        static const DisplayRegion STATUS_REGION_PORTRAIT;
        static const DisplayRegion HOURLY_REGION_PORTRAIT;
        static const DisplayRegion FOREC1_REGION_PORTRAIT;
        static const DisplayRegion FOREC2_REGION_PORTRAIT;
        static const DisplayRegion EXTRA_REGION_PORTRAIT;
        static const DisplayRegion WIFI_REGION_PORTRAIT;
        static const DisplayRegion RADIO_REGION_PORTRAIT;
        static const DisplayRegion FOOTER_REGION_PORTRAIT;
        static const DisplayRegion MQTT_REGION_PORTRAIT;

        // Active regions
        DisplayRegion mHeaderRegion;
        DisplayRegion mPowerRegion;
        DisplayRegion mDailyRegion;
        DisplayRegion mTotalRegion;
        DisplayRegion mStatusRegion;
        DisplayRegion mHourlyRegion;
        DisplayRegion mForec1Region;
        DisplayRegion mForec2Region;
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
            STEP_HOURLY = 13,
            STEP_FOREC1 = 14,
            STEP_FOREC2 = 15,
            STEP_EXTRA = 16,
            STEP_FOOTER = 17,
            POWER_OFF = 18,
            COMPLETE = 19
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
        void updateExtraInfoFromApp();
        void updateHourlyData(float currentYieldDay);
        void checkMidnightReset();

        // RTC Memory Funktionen - NEU
        void loadChartsFromRTC();
        void saveChartsToRTC();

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
        int8_t mPendingWifiSignal;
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
        bool mNeedHourlyUpdate;
        bool mNeedExtraUpdate;
        bool mNeedWifiUpdate;
        bool mNeedRadioUpdate;
        bool mNeedMqttUpdate;
        bool mNeedFooterUpdate;
        bool mNeedForec1Update;
        bool mNeedForec2Update;

        // Solar Forecast
        void initializeForecastChart();
        void renderForecastPowerChart();
        void renderForecastCumulativeChart();
        void generateTestForecastData();
        void updateForecastActualData();
        uint32_t mForecastNextUpdate;
        bool mForecastRetryMode;
        bool fetchForecastData();
        void parseForecastJson(const String& json);

        static constexpr const char* FORECAST_API_URL =
            "https://api.forecast.solar/demo-key/estimate/51.15/10.45/37/0/10?limit=1&full=1&resolution=60";

        String mBootDebugLog;  // Nur zum Test, später entfernen

        #if defined(SPI_HAL)
        epdHal hal;
        #endif
};

// Globale busyCallback-Funktionen
void IRAM_ATTR displayBusyCallback579(const void* p);
void resetBusyStats579();

#endif  // ESP32

#endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_579*/

#endif /*ENABLE_PLUGIN_DISPLAY*/

#endif /*__DISPLAY_EPAPER_579_HPP__*/
