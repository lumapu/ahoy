//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __DISPLAY_OLED_H__
    #define __DISPLAY_OLED_H__

    #if defined(ENABLE_PLUGIN_DISPLAY)

        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1306_128X64) ||                                                  \
            defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SH1106_128X64) ||                                                   \
            defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1309_128X64) ||                                                  \
            defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SSD1309_128X64)

            #define DISPLAY_OLED_USED

            // case labels of all display types handled by DisplayOled
            #define DISPLAY_OLED_CASES                                                                                 \
                case DISP_TYPE_T1_SSD1306_128X64:                                                                      \
                case DISP_TYPE_T2_SH1106_128X64:                                                                       \
                case DISP_TYPE_T7_SSD1309_128X64:                                                                      \
                case DISP_TYPE_T8_SSD1309_128X64:

            #include <Arduino.h>
            #include "plugins/display/OledDriver.h"

// Inverter overview screen for 128x64 OLEDs (SSD1306, SH1106, SSD1309; I2C or SPI).
// All methods must be called from the same task (display task).
class DisplayOled {
    public:
        bool initI2c(bool sh1106, uint8_t addr = 0x3C);
        bool initSpi(int8_t cs, int8_t dc, int8_t rst, int8_t clk, int8_t mosi);
        void config(uint8_t rotation, bool powerSave, bool pixelShift, uint8_t contrast = 128);
        void setMotionSensor(int8_t pirPin);
        void setDisplayTimeControl(bool enabled, uint16_t startMinutes, uint16_t endMinutes);

        void setData(float power, float yieldDay, float yieldTotal, uint8_t nrProducing, const String& ip, bool online,
                     const String& name, int8_t wifiRssi, int8_t radioRssi);
        void loop(); // call about every 100ms, draws if data changed

    private:
        struct Data {
                float power         = 0.0f;
                float yieldDay      = 0.0f;
                float yieldTotal    = 0.0f;
                uint8_t nrProducing = 0;
                bool online         = false;
                int8_t wifiRssi     = -99;
                int8_t radioRssi    = -99;
                String ip;
                String name;
        };

        static constexpr uint32_t TimeoutMs         = 60000; // power save / motion timeout
        static constexpr uint32_t MinDrawIntervalMs = 2000;
        static constexpr uint32_t PixelShiftMs      = 300000; // 5 minutes per step

        void boot();
        void render();
        void setActive(bool on);
        bool motionActive() const;
        void finishInit();
        void drawBars(int16_t x, int16_t y, int8_t dBm, bool growLeft);

    private:
        OledDriver mOled;
        Data mData;
        bool mOk             = false;
        bool mHasData        = false;
        bool mDirty          = false;
        bool mActive         = true;
        bool mShowName       = false;
        bool mFlip           = false;
        bool mPowerSave      = false;
        bool mPixelShift     = false;
        bool mDisplayTimeControl       = false;
        uint16_t mDisplayOffTime = 22 * 60;
        uint16_t mDisplayOnTime   = 7 * 60;
        uint8_t mContrast    = 128;
        uint8_t mShiftStep   = 0;
        int8_t mPirPin       = -1;
        uint32_t mLastDraw   = 0;
        uint32_t mLastMotion = 0;
        uint32_t mLastOnline = 0;
};

        #endif /*DISPLAY_OLED_USED*/

    #endif /*ENABLE_PLUGIN_DISPLAY*/

#endif /*__DISPLAY_OLED_H__*/
