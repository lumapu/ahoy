//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __DISPLAY_SHARP_HPP__
#define __DISPLAY_SHARP_HPP__

#if defined(ENABLE_PLUGIN_DISPLAY)

#if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SHARP)

#if defined(ESP32)

#include <Adafruit_SharpMem.h>
#include <Adafruit_GFX.h>
#include <SPI.h>
#include <Arduino.h>

// FreeFonts from Adafruit_GFX
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSans12pt7b.h>
#include <Fonts/FreeSans18pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>

#define SHARP_MAX_TEXT_LEN     35

// Farbdefinitionen für SHARP Display
#define BLACK   0x0000
#define WHITE   0xFFFF

// Forward declaration for IApp interface
class IApp;

class DisplaySHARP {
    public:
        DisplaySHARP();
        void init(uint8_t _SCK, uint8_t _MOSI, uint8_t _CS);
        void config(uint8_t rotation, bool enPowerSave);
        void setApp(IApp* appPtr); // Interface-basierter App-Zugriff

        void requestAsyncUpdate(float totalPower, float totalYieldDay, float totalYieldTotal,
                               uint8_t isprod, String ip, bool networkConnected, String deviceName = "", int8_t wifiRssi = -99);
        void processAsyncUpdate();
        bool isAsyncUpdateActive() const;

        // Für Kompatibilität - aktualisiert interne ExtraInfo
        void setExtraInfo(float weekly, float monthly, float yearly, int16_t wifiSignal);

    private:
        // Display-Bereiche (werden je nach Rotation gesetzt)
        struct DisplayRegion {
            uint16_t x, y, width, height;
        };

        // LANDSCAPE Regions (400x240)
        static const DisplayRegion HEADER_REGION_LANDSCAPE;
        static const DisplayRegion MQTT_REGION_LANDSCAPE;
        static const DisplayRegion POWER_REGION_LANDSCAPE;
        static const DisplayRegion WIFI_REGION_LANDSCAPE;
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

        // Aktuelle Regions (werden bei Rotation gesetzt)
        DisplayRegion mHeaderRegion;
        DisplayRegion mPowerRegion;
        DisplayRegion mDailyRegion;
        DisplayRegion mTotalRegion;
        DisplayRegion mStatusRegion;
        DisplayRegion mExtraRegion;
        DisplayRegion mMqttRegion;
        DisplayRegion mWifiRegion;
        DisplayRegion mFooterRegion;

        // Symbol-Positionen
        static const int16_t SYMBOL_X_LANDSCAPE;
        static const int16_t SYMBOL_X_PORTRAIT;

        // Display-Orientation Detection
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

        // Hourly Chart Structure
        struct HourlyChart {
            float currentHourlyValues[24];   // Aktuelle Stundenwerte in Wh
            float previousHourlyValues[24];  // Vortageswerte in Wh
            float maxValue;                  // Für Y-Achsen-Skalierung
            uint8_t currentHour;
            float lastYieldDay;              // Letzter YieldDay-Wert für Differenzberechnung
            bool isInitialized;
            uint32_t lastMidnightCheck;      // Für verzögerten Midnight-Reset
            bool chartDisplayMode;           // true = Chart anzeigen, false = normale ExtraInfo
            uint32_t lastModeSwitch;         // Für automatischen Wechsel
        };
        HourlyChart mHourlyChart;

        // Layout-System
        void updateLayoutRegions();
        void detectOrientation();

        // Render-Funktionen (adaptiv)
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
        void renderFooter();

        // Non-blocking Render-Funktionen
        void renderContentOnly();
        void renderLogoContentOnly();
        void renderBootLogo();

        // Hourly Chart Funktionen
        void initializeHourlyChart();
        void updateHourlyData(float currentYieldDay);
        void checkMidnightReset();
        bool shouldShowChart() const;

        // Hilfsfunktionen
        bool hasValueChanged(float newValue, float& cachedValue, float threshold = 0.5f);
        bool hasStringChanged(const String& newValue, String& cachedValue);
        void formatPowerText(float power, char* buffer, size_t bufferSize);
        void formatEnergyText(float energy, char* buffer, size_t bufferSize, bool& useKilo);
        void drawInvertedBitmap(int16_t x, int16_t y, const uint8_t bitmap[], int16_t w, int16_t h, uint16_t color);
        void drawWifiSignalBars(int16_t x, int16_t y, int16_t rssi);

        // Font-Auswahl je nach Orientation
        const GFXfont* getPowerFont();
        const GFXfont* getEnergyFont();
        const GFXfont* getStatusFont();
        const GFXfont* getHeaderFont();
        const GFXfont* getFooterFont();
        const GFXfont* getExtraFont();
        const GFXfont* getExtraUnitFont();

        // Async-Update System
        void resetAsyncState();
        bool checkForChanges();

        // App-Referenz für Energy Stats Zugriff
        IApp* mApp;

        // Display-Variablen
        uint8_t mDisplayRotation;
        Adafruit_SharpMem* _display;
        bool mEnPowerSave;
        RefreshStatus mRefreshState;
        bool mFirstDisplayAfterBoot;
        bool mShowDeviceName;
        uint32_t mLastHeaderToggle;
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

        // Extra-Info Variablen für Portrait Mode (jetzt gefüllt von App)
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

#endif /*ESP32*/

#endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SHARP*/

#endif /*ENABLE_PLUGIN_DISPLAY*/

#endif /*__DISPLAY_SHARP_HPP__*/