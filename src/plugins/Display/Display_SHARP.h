// Display_SHARP.h

#pragma once

#if defined(ESP32)

#include <Adafruit_SharpMem.h>
#include <Adafruit_GFX.h>
#include <SPI.h>
#include <Arduino.h>
#include <WiFi.h>
#include <cstring>

// FreeFonts from Adafruit_GFX
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSans12pt7b.h>
#include <Fonts/FreeSans18pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>

#define SHARP_MAX_TEXT_LEN     35

// Color definitions for SHARP Display
#define BLACK   0x0000
#define WHITE   0xFFFF

// Forward declaration for IApp interface
class IApp;

class DisplaySHARP {
    public:
        DisplaySHARP();
        void init(uint8_t _SCK, uint8_t _MOSI, uint8_t _CS);
        void config(uint8_t rotation, bool enPowerSave);
        void setApp(IApp* appPtr);

        void requestAsyncUpdate(float totalPower, float totalYieldDay, float totalYieldTotal,
                               uint8_t isprod, String ip, bool networkConnected, String deviceName = "");
        void processAsyncUpdate();
        bool isAsyncUpdateActive() const;

    private:
        // Display regions (set based on rotation)
        struct DisplayRegion {
            uint16_t x, y, width, height;
        };

        // LANDSCAPE Regions (400x240)
        static const DisplayRegion HEADER_REGION_LANDSCAPE;
        static const DisplayRegion POWER_REGION_LANDSCAPE;
        static const DisplayRegion WIFI_REGION_LANDSCAPE;
        static const DisplayRegion MQTT_REGION_LANDSCAPE;
        static const DisplayRegion DAILY_REGION_LANDSCAPE;
        static const DisplayRegion TOTAL_REGION_LANDSCAPE;
        static const DisplayRegion STATUS_REGION_LANDSCAPE;
        static const DisplayRegion FOOTER_REGION_LANDSCAPE;

        // PORTRAIT Regions (240x400)
        static const DisplayRegion HEADER_REGION_PORTRAIT;
        static const DisplayRegion POWER_REGION_PORTRAIT;
        static const DisplayRegion DAILY_REGION_PORTRAIT;
        static const DisplayRegion TOTAL_REGION_PORTRAIT;
        static const DisplayRegion STATUS_REGION_PORTRAIT;
        static const DisplayRegion EXTRA_REGION_PORTRAIT;
        static const DisplayRegion WIFI_REGION_PORTRAIT;
        static const DisplayRegion FOOTER_REGION_PORTRAIT;

        // Current regions (set on rotation)
        DisplayRegion mHeaderRegion;
        DisplayRegion mPowerRegion;
        DisplayRegion mDailyRegion;
        DisplayRegion mTotalRegion;
        DisplayRegion mStatusRegion;
        DisplayRegion mExtraRegion;
        DisplayRegion mWifiRegion;
        DisplayRegion mMqttRegion;
        DisplayRegion mFooterRegion;

        // Symbol positions
        static const int16_t SYMBOL_X_LANDSCAPE;
        static const int16_t SYMBOL_X_PORTRAIT;

        enum class DisplayOrientation : uint8_t {
            LANDSCAPE,
            PORTRAIT
        };

        enum class RefreshStatus : uint8_t {
            READY,
            LOGO_DISPLAYED
        };

        enum class AsyncDisplayStep : uint8_t {
            IDLE = 0,
            CHECK_CHANGES = 1,
            CONTENT_RENDER = 2,
            REFRESH_DISPLAY = 3,
            COMPLETE = 4
        };

        // Optimized Chart Structure (Performance-optimized)
        struct OptimizedChartData {
            static constexpr uint8_t MAX_HOURS = 24;
            static constexpr uint16_t CHART_HEIGHT = 70;
            static constexpr uint16_t BAR_SPACING = 2;

            struct BarData {
                uint16_t x, baseY, currentY, prevY;
                uint16_t currentHeight, prevHeight;
                uint16_t barWidth;
                float value, prevValue;
                bool hasValue : 1;
                bool hasPrevValue : 1;
                bool needsRedraw : 1;
                uint8_t _padding : 5;
            };

            BarData bars[MAX_HOURS];
            uint16_t chartX, chartY, chartWidth, chartHeight;
            float scale;
            uint8_t currentHour;
            bool isCalculated;
            uint32_t lastCalculation;

            OptimizedChartData() : chartX(0), chartY(0), chartWidth(0), chartHeight(0),
                                  scale(1.0f), currentHour(0), isCalculated(false), lastCalculation(0) {
                memset(bars, 0, sizeof(bars));
            }
        };

        // Hourly Chart Structure
        struct HourlyChart {
            float currentHourlyValues[24];
            float previousHourlyValues[24];
            float maxValue;                  // For Y-axis scaling
            uint8_t currentHour;
            float lastYieldDay;              // Last YieldDay value for diff calculation
            bool isInitialized;
            uint32_t lastMidnightCheck;
            bool chartDisplayMode;           // true = show chart, false = normal ExtraInfo
            uint32_t lastModeSwitch;         // For automatic mode switching
        };
        HourlyChart mHourlyChart;
        OptimizedChartData mOptimizedChart;

        // Layout system
        void updateLayoutRegions();
        void detectOrientation();

        // Render functions (adaptive)
        void renderHeader();
        void renderStaticSymbols();
        void renderPower();
        void renderDailyEnergy();
        void renderTotalEnergy();
        void renderStatus();
        void renderExtraInfo();
        void renderNormalExtraInfo();
        void renderWifi();
        void renderMqtt();
        void renderFooter();

        // Non-blocking render functions
        void renderContentOnly();
        void renderLogoContentOnly();
        void renderBootLogo();

        // Optimized Chart functions (new performance implementation)
        void renderHourlyChart();
        void calculateChartData();
        void renderChartBarsOnly();
        void renderChartLabelsOptimized();
        bool needsChartRecalculation() const;

        // Existing Chart functions (compatible)
        void initializeHourlyChart();
        void updateHourlyData(float currentYieldDay);
        void checkMidnightReset();
        bool shouldShowChart() const;

        // Helper functions
        bool hasValueChanged(float newValue, float& cachedValue, float threshold = 0.5f);
        bool hasStringChanged(const String& newValue, String& cachedValue);
        void formatPowerText(float power, char* buffer, size_t bufferSize);
        void formatEnergyText(float energy, char* buffer, size_t bufferSize, bool& useKilo);
        void drawInvertedBitmap(int16_t x, int16_t y, const uint8_t bitmap[], int16_t w, int16_t h, uint16_t color);
        void drawWifiSignalBars(int16_t x, int16_t y, int16_t rssi);

        // Font selection based on orientation
        const GFXfont* getPowerFont();
        const GFXfont* getEnergyFont();
        const GFXfont* getStatusFont();
        const GFXfont* getHeaderFont();
        const GFXfont* getFooterFont();
        const GFXfont* getExtraFont();
        const GFXfont* getExtraUnitFont();

        // Async update system
        void resetAsyncState();
        bool checkForChanges();

        // App reference for Energy Stats access
        IApp* mApp;

        // Display variables
        uint8_t mDisplayRotation;
        Adafruit_SharpMem* _display;
        bool mEnPowerSave;
        RefreshStatus mRefreshState;
        bool mFirstDisplayAfterBoot;
        bool mShowDeviceName;
        uint32_t mLastHeaderToggle;
        AsyncDisplayStep mAsyncStep;
        uint32_t mAsyncStartTime;
        float mPendingTotalPower;
        float mPendingTotalYieldDay;
        float mPendingTotalYieldTotal;
        uint8_t mPendingIsprod;
        String mPendingIp;
        String mPendingDeviceName;
        bool mPendingNetworkConnected;
        bool mAsyncUpdateRequested;
        String mCachedIp;
        bool mCachedNetworkConnected;
        float mCachedTotalPower;
        float mCachedTotalYieldDay;
        float mCachedTotalYieldTotal;
        uint8_t mCachedIsprod;
        bool mStaticSymbolsDrawn;
        bool mCachedHasProduction;
        bool mNeedCompleteUpdate;
        uint32_t mLastDisplayUpdate;
        DisplayOrientation mCurrentOrientation;
        int16_t mSymbolX;

        bool _changed = false;
        char _fmtText[SHARP_MAX_TEXT_LEN];
        bool mExtraInfoChanged = false;

        // Extra-Info variables for Portrait Mode
        struct ExtraInfo {
            float weeklyYield;
            float monthlyYield;
            float yearlyYield;
            int16_t wifiSignal;
            bool hasExtraData;
        };
        ExtraInfo mExtraInfo;

        void updateExtraInfoFromApp();
};

#endif  // ESP32
