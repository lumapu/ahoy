//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __DISPLAY__
#define __DISPLAY__

#if defined(PLUGIN_DISPLAY)

#include <atomic>
#include <Timezone.h>
#include "../../core/Component.hpp"

#if defined(UTIL_I2C)
    #include "utils/i2c.h"
#endif /*UTIL_I2C*/

#include "../../hm/HmSystem.hpp"
#include "../../hm/NrfRadio.hpp"
#include "../../utils/helper.h"
#include "../plugin_lang.h"
#include "Display_ePaper_579.h"
#include "Display_ePaper_370.h"
#include "Display_ePaper_154.h"
#include "Display_SHARP.h"
#include "Display_SH1106.h"
#include "Display_SSD1306.h"
#include "Display_SSD1309.h"
#include "Display_data.h"

// #define DISPLAY_CLIENT_USE_WATCHDOG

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
            sharp.setApp(appPtr);
        }

        void setSharpExtraInfo(float weekly, float monthly, float yearly, int16_t wifiSignal) {
            sharp.setExtraInfo(weekly, monthly, yearly, wifiSignal);
        }
        #endif

    private:
        static void loopStart(Display* c);
        void loop();

        void DataScreen();
        bool motionSensorActive();

        // approximate RSSI in dB by invQuality levels from heuristic function
        int8_t ivQuality2RadioRSSI(int8_t invQuality);

        // WiFi RSSI Mittelwert-Berechnung
        static constexpr uint8_t WIFI_RSSI_SAMPLES = 10;  // Anzahl der Samples für Mittelwert
        static constexpr int8_t WIFI_RSSI_THRESHOLD = 1;   // Mindeständerung in dBm für Update

        int8_t wifiRssiSamples[WIFI_RSSI_SAMPLES];
        uint8_t wifiRssiIndex;
        int8_t wifiRssiAverage;
        int8_t wifiRssiLastSent;
        bool wifiRssiInitialized;

        // Methode zur RSSI-Mittelwert-Berechnung
        int8_t updateWifiRssi(int8_t newRssi);

        // Radio RSSI Mittelwert-Berechnung
        static constexpr uint8_t RADIO_RSSI_SAMPLES = 10;  // Anzahl der Samples für Mittelwert
        static constexpr int8_t RADIO_RSSI_THRESHOLD = 1;   // Mindeständerung in dBm für Update

        int8_t radioRssiSamples[RADIO_RSSI_SAMPLES];
        uint8_t radioRssiIndex;
        int8_t radioRssiAverage;
        int8_t radioRssiLastSent;
        bool radioRssiInitialized;

        // Methode zur RSSI-Mittelwert-Berechnung
        int8_t updateRadioRssi(int8_t newRssi);

    private:
        IApp *app;
        HmSystem *sys;

        TaskHandle_t taskHandle;
        std::atomic<bool> tickSec;
        DisplayData displayData;
        bool newPayload;
        uint32_t lastPayloadTime;
        SettingDisplay *cfg;
        uint16_t refreshCycle;
        static const uint32_t PAYLOAD_TIMEOUT = 10000;  // 10 Sekunden

        DisplaySH1106 sh1106;
        DisplaySSD1306 ssd1306;
        DisplaySSD1309 ssd1309;

        #if defined(ESP32)
        DisplayEPaper579 epaper579;    // T12 - 5.79" Display
        DisplayEPaper370 epaper370;    // T9 - 3.7" Display
        DisplayEPaper154 epaper154;    // T10 - 1.54" Display
        DisplaySHARP sharp;
        #endif
};

#endif /*PLUGIN_DISPLAY*/
#endif /*__DISPLAY__*/
