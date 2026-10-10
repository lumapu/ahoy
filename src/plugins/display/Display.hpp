//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __DISPLAY_HPP__
#define __DISPLAY_HPP__

#if defined(ENABLE_PLUGIN_DISPLAY)

// #define DISPLAY_CLIENT_USE_WATCHDOG

#include <atomic>
#include "core/Component.hpp"

#include "config/plugins/display/SettingDisplay.h"

#include "dataManager/Subscriber/DisplaySubscriber.hpp"

#if defined(ENABLE_UTIL_I2C)
    #include "utils/i2c.h"
#endif /*ENABLE_UTIL_I2C*/

#include "hm/HmSystem.hpp"
#include "hm/NrfRadio.hpp"
#include "utils/helper.h"
#include "plugins/plugin_lang.h"

#if defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1306_128X64)
    #include "plugins/display/Display_SSD1306.h"
#endif /*ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1306_128X64*/
#if defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SH1106_128X64)
    #include "plugins/display/Display_SH1106.h"
#endif /*ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SH1106_128X64*/
#if defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1309_128X64) || defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SSD1309_128X64)
    #include "plugins/display/Display_SSD1309.h"
#endif /*ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1309_128X64 || ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SSD1309_128X64*/
#if defined(ESP32)
    #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154)
        #include "plugins/display/Display_ePaper_154.h"
    #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154*/
    #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_370)
        #include "plugins/display/Display_ePaper_370.h"
    #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_370*/
    #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_579)
        #include "plugins/display/Display_ePaper_579.h"
    #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_579*/
    #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SHARP)
        #include "plugins/display/Display_SHARP.h"
    #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SHARP*/
#endif /*ESP32*/

#include "plugins/display/Display_data.h"

// Forward declaration
class app;

class Display : public Component {
    public: /*types*/
        static constexpr uint8_t TaskPriority = 1; // 1 = low prio
        static constexpr int TaskCoreNumber = 1; // core 1

        using InverterStatus = Inverter::InverterStatus;

    public:
        Display(IApp *app, HmSystem *sys);
        virtual ~Display() = default;

        void setup(SettingDisplay *cfg);
        void onPayloadEvent(uint8_t cmd);

        // SHARP Display Wrapper-Methoden
        #if defined(ESP32)
        void setSharpApp(IApp* appPtr) {
            #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SHARP)
                sharp.setApp(appPtr);
            #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SHARP*/
        }

        void setSharpExtraInfo(float weekly, float monthly, float yearly, int16_t wifiSignal) {
            #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SHARP)
                sharp.setExtraInfo(weekly, monthly, yearly, wifiSignal);
            #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SHARP*/
        }
        #endif

    private:
        static void loopStart(Display* c);
        uint32_t loop();

        void onDataUpdate(std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data);

        void DataScreen();
        bool motionSensorActive();

        static constexpr uint8_t WIFI_RSSI_SAMPLES = 10;  // Anzahl der Samples für Mittelwert
        static constexpr int8_t WIFI_RSSI_THRESHOLD = 1;   // Mindeständerung in dBm für Update


        int8_t updateWifiRssi(int8_t newRssi);

        static constexpr uint8_t RADIO_RSSI_SAMPLES = 10;  // Anzahl der Samples für Mittelwert
        static constexpr int8_t RADIO_RSSI_THRESHOLD = 1;   // Mindeständerung in dBm für Update

        int8_t updateRadioRssi(int8_t newRssi);

    private:
        IApp *app;
        HmSystem *sys;
        uint8_t idTimer;

        TaskHandle_t taskHandle;
        std::atomic<bool> tickSec;
        DisplayData displayData;
        bool newPayload;
        uint32_t lastPayloadTime;
        uint32_t lastOledLoopTime;
        SettingDisplay *cfg;
        uint16_t refreshCycle;

        int8_t wifiRssiSamples[WIFI_RSSI_SAMPLES];
        uint8_t wifiRssiIndex;
        int8_t wifiRssiAverage;
        int8_t wifiRssiLastSent;
        bool wifiRssiInitialized;

        int8_t radioRssiSamples[RADIO_RSSI_SAMPLES];
        uint8_t radioRssiIndex;
        int8_t radioRssiAverage;
        int8_t radioRssiLastSent;
        bool radioRssiInitialized;

        DataManagement::DisplaySubscriber subscriber;
        float acPower;
        float yieldDay;
        float yieldTotal;
        int8_t worstRssi;
        uint8_t numActiveInverters;
        uint32_t lastDataUpdate;

        static const uint32_t PAYLOAD_TIMEOUT = 10000;  // 10 Sekunden

        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1306_128X64)
            DisplaySSD1306 ssd1306;
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1306_128X64*/
        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SH1106_128X64)
            DisplaySH1106 sh1106;
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SH1106_128X64*/
        #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1309_128X64) || defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SSD1309_128X64)
            DisplaySSD1309 ssd1309;
        #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1309_128X64 || ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SSD1309_128X64*/
        #if defined(ESP32)
            #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154)
                DisplayEPaper154 epaper154;
            #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_154*/
            #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_370)
                DisplayEPaper370 epaper370;
            #endif
            #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_EPAPER_579)
                DisplayEPaper579 epaper579;
            #endif
            #if defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SHARP)
                DisplaySHARP sharp;
            #endif /*ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SHARP*/
        #endif
};

#endif /*ENABLE_PLUGIN_DISPLAY*/

#endif /*__DISPLAY_HPP__*/
