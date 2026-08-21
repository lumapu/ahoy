//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __DISPLAY_SSD1306_HPP__
#define __DISPLAY_SSD1306_HPP__

#if defined(ENABLE_PLUGIN_DISPLAY)

#if defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1306_128X64)

//-----------------------------------------------------------------------------
// Ahoy DTU - SSD1306 OLED Display (128x64) - Clean Implementation
// Based on Adafruit GFX, Thread-safe, Non-blocking
// Optimized for SSD1306 controller (I2C only)
//-----------------------------------------------------------------------------

#include <Adafruit_GFX.h>
#include <atomic>

#ifdef ESP32
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#endif

#include <Wire.h>
#include "appInterface.h"
#include "config/Settings.h"

#define SSD1306_DISPLAY_WIDTH    128
#define SSD1306_DISPLAY_HEIGHT   64
#define SSD1306_BUFFER_SIZE      ((SSD1306_DISPLAY_WIDTH * SSD1306_DISPLAY_HEIGHT) / 8)

// Forward declarations
class IApp;

//-----------------------------------------------------------------------------
// I2C Interface for SSD1306 (only I2C supported)
//-----------------------------------------------------------------------------
class SSD1306_I2C {
public:
    SSD1306_I2C(uint8_t addr = 0x3C, TwoWire* wire = &Wire);
    bool begin();
    void sendCommand(uint8_t cmd);
    void sendData(const uint8_t* data, size_t len);
    void end();

private:
    uint8_t mI2CAddr;
    TwoWire* mWire;
    static constexpr uint8_t SSD1306_I2C_CMD = 0x00;
    static constexpr uint8_t SSD1306_I2C_DATA = 0x40;
};

//-----------------------------------------------------------------------------
// Main SSD1306 Display Driver (based on Adafruit GFX)
//-----------------------------------------------------------------------------
class SSD1306_Display : public Adafruit_GFX {
public:
    SSD1306_Display(SSD1306_I2C* interface);
    ~SSD1306_Display();

    bool begin();
    void display();
    void clearDisplay();
    void drawPixel(int16_t x, int16_t y, uint16_t color) override;
    bool getPixel(int16_t x, int16_t y) const;

    // Display control
    void setContrast(uint8_t contrast);
    void setPowerSave(bool enable);
    void setDisplayOn(bool on);

    // Buffer access
    uint8_t* getBuffer() { return mBuffer; }
    void clearBuffer();

    // SSD1306 Commands
    static constexpr uint8_t SSD1306_SETCONTRAST = 0x81;
    static constexpr uint8_t SSD1306_DISPLAYALLON_RESUME = 0xA4;
    static constexpr uint8_t SSD1306_DISPLAYALLON = 0xA5;
    static constexpr uint8_t SSD1306_NORMALDISPLAY = 0xA6;
    static constexpr uint8_t SSD1306_INVERTDISPLAY = 0xA7;
    static constexpr uint8_t SSD1306_DISPLAYOFF = 0xAE;
    static constexpr uint8_t SSD1306_DISPLAYON = 0xAF;
    static constexpr uint8_t SSD1306_SETDISPLAYOFFSET = 0xD3;
    static constexpr uint8_t SSD1306_SETCOMPINS = 0xDA;
    static constexpr uint8_t SSD1306_SETVCOMDETECT = 0xDB;
    static constexpr uint8_t SSD1306_SETDISPLAYCLOCKDIV = 0xD5;
    static constexpr uint8_t SSD1306_SETPRECHARGE = 0xD9;
    static constexpr uint8_t SSD1306_SETMULTIPLEX = 0xA8;
    static constexpr uint8_t SSD1306_SETLOWCOLUMN = 0x00;
    static constexpr uint8_t SSD1306_SETHIGHCOLUMN = 0x10;
    static constexpr uint8_t SSD1306_SETSTARTLINE = 0x40;
    static constexpr uint8_t SSD1306_MEMORYMODE = 0x20;
    static constexpr uint8_t SSD1306_COLUMNADDR = 0x21;
    static constexpr uint8_t SSD1306_PAGEADDR = 0x22;
    static constexpr uint8_t SSD1306_COMSCANINC = 0xC0;
    static constexpr uint8_t SSD1306_COMSCANDEC = 0xC8;
    static constexpr uint8_t SSD1306_SEGREMAP = 0xA0;
    static constexpr uint8_t SSD1306_CHARGEPUMP = 0x8D;

protected:
    SSD1306_I2C* mInterface;
    uint8_t* mBuffer;
};

//-----------------------------------------------------------------------------
// Main Display Controller Class
//-----------------------------------------------------------------------------
class DisplaySSD1306 {
public:
    DisplaySSD1306();
    ~DisplaySSD1306();

    // I2C initialization only (SSD1306 is I2C only)
    void init(uint8_t displayType, int8_t pin1, int8_t pin2, int8_t pin3 = -1, int8_t pin4 = -1, int8_t pin5 = -1);
    void config(uint8_t rotation, bool enPowerSave, bool enablePixelShift, uint8_t contrast = 128);
    void setMotionSensor(int8_t pirPin);
    void setApp(IApp* app);

    // Async Update System (thread-safe, non-blocking)
    void requestAsyncUpdate(float totalPower, float totalYieldDay, float totalYieldTotal,
                           uint8_t isprod, String ip, bool networkConnected, String deviceName = "",
                           int16_t wifiRSSI = -999, int8_t radioQuality = -99);
    void processAsyncUpdate();
    bool isAsyncUpdateActive() const;

    // Main loop (call from display task)
    bool loop(bool motionDetected = false);

private:
    // Display regions (optimized for 128x64)
    struct DisplayRegion {
        int16_t x, y, width, height;
    };

    static const DisplayRegion HEADER_REGION;      // 0,0,128,12   - Time/IP
    static const DisplayRegion POWER_REGION;       // 10,12,118,24 - Large power display
    static const DisplayRegion RADIO_REGION;       // 0,12,10,24   - Radio RSSI Bars
    static const DisplayRegion WIFI_REGION;        // 118,12,10,24 - WiFi RSSI Bars
    static const DisplayRegion DAILY_REGION;       // 0,36,128,12  - Daily energy
    static const DisplayRegion TOTAL_REGION;       // 0,48,128,12  - Total energy
    static const DisplayRegion STATUS_REGION;      // 0,60,128,4   - Inverter status

    // Async update state machine
    enum class AsyncUpdateStep : uint8_t {
        IDLE = 0,
        CHECK_CHANGES,
        CLEAR_REGIONS,
        RENDER_CONTENT,
        DISPLAY_UPDATE,
        COMPLETE
    };

    // Thread-safe update system
    std::atomic<bool> mUpdateRequested;
    std::atomic<AsyncUpdateStep> mAsyncStep;
    SemaphoreHandle_t mDisplayMutex;

    // Display hardware
    SSD1306_Display* mDisplay;
    SSD1306_I2C* mInterface;
    uint8_t mRotation;
    bool mPowerSaveEnabled;
    bool mPixelShiftEnabled;
    uint8_t mContrast;

    // Motion sensor
    int8_t mPirPin;
    bool mDisplayActive;
    uint32_t mLastMotionTime;
    uint32_t mLastOnlineTime;
    static constexpr uint32_t DISPLAY_TIMEOUT_MS = 60000; // 60 seconds

    // Pixel shift anti-burn-in
    int8_t mPixelShiftX, mPixelShiftY;
    uint32_t mLastPixelShiftTime;
    static constexpr uint32_t PIXEL_SHIFT_INTERVAL_MS = 300000; // 5 minutes
    static constexpr int8_t PIXEL_SHIFT_RANGE = 3;

    // Pending data (thread-safe storage)
    struct PendingData {
        float totalPower;
        float totalYieldDay;
        float totalYieldTotal;
        uint8_t isprod;
        String ip;
        String deviceName;
        bool networkConnected;
        int16_t wifiRSSI;
        int8_t radioQuality;
    };
    PendingData mPendingData;

    // Cached data for change detection
    struct CachedData {
        float totalPower = -1;
        float totalYieldDay = -1;
        float totalYieldTotal = -1;
        uint8_t isprod = 255;
        String ip = "";
        bool networkConnected = false;
        bool hasProduction = false;
        int16_t wifiRSSI = -999;
        int8_t radioQuality = -99;
    };
    CachedData mCachedData;

    // Update flags
    struct UpdateFlags {
        bool header : 1;
        bool power : 1;
        bool daily : 1;
        bool total : 1;
        bool status : 1;
        bool wifi : 1;
        bool radio : 1;
        bool complete : 1;
        bool pixelShift : 1;
        uint8_t _reserved : 1;
    };
    UpdateFlags mUpdateFlags;

    // App interface
    IApp* mApp;

    // Rate limiting
    uint32_t mLastUpdateTime;
    static constexpr uint32_t MIN_UPDATE_INTERVAL_MS = 2000; // Max every 2 seconds

    // Private methods
    void renderBootScreen();
    void calculatePixelShift();
    bool checkForChanges();
    void clearRegion(const DisplayRegion& region);
    void renderHeader();
    void renderPower();
    void renderDailyEnergy();
    void renderTotalEnergy();
    void renderStatus();
    bool hasValueChanged(float newValue, float& cachedValue, float threshold = 1.0f);
    bool hasStringChanged(const String& newValue, String& cachedValue);
    void resetAsyncState();
    bool motionSensorActive();
    void updateDisplayPower();
    void renderWifiRSSI();
    void renderRadioRSSI();
    void drawSignalBars(int16_t x, int16_t y, int8_t strength, bool isWIFI);
    void printPerformanceStats() const;
    void resetDisplayConfiguration();

    // Font helpers
    void setSmallFont();
    void setMediumFont();
    void setLargeFont();

    // Threading (ESP32 only)
#ifdef ESP32
    TaskHandle_t mTaskHandle;
    static void displayTaskWrapper(void* parameter);
    void displayTask();
    static constexpr uint8_t TASK_PRIORITY = 1;      // Low priority
    static constexpr uint8_t TASK_CORE = 1;          // Core 1
    static constexpr uint16_t TASK_STACK_SIZE = 4096;
#endif
};

// Color definitions
#define SSD1306_BLACK   0
#define SSD1306_WHITE   1

#endif /*#if defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1306_128X64)*/

#endif /*ENABLE_PLUGIN_DISPLAY*/

#endif /*__DISPLAY_SSD1306_HPP__*/
