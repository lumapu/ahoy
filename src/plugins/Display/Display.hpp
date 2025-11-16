//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __DISPLAY__
#define __DISPLAY__

#if defined(PLUGIN_DISPLAY)

#include <atomic>
#include <Timezone.h>
#include <U8g2lib.h>

#include "../../core/Component.hpp"

#if defined(UTIL_I2C)
    #include "utils/i2c.h"
#endif /*UTIL_I2C*/

#include "../../hm/HmSystem.hpp"
#include "../../hm/NrfRadio.hpp"
#include "../../utils/helper.h"
#include "../plugin_lang.h"

// Include all display drivers
#include "Display_Mono.h"
#include "Display_Mono_128X32.h"
#include "Display_Mono_128X64.h"
#include "Display_Mono_84X48.h"
#include "Display_Mono_64X48.h"
#include "Display_SSD1309.h"
#include "Display_ePaper.h"
#include "Display_SHARP.h"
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
        virtual ~Display();

        void setup(SettingDisplay *cfg);
        void onPayloadEvent(uint8_t cmd);

    private:
        // Main loop functions
        static void loopStart(Display* c);
        void loop();
        void DataScreen();

        // Display setup functions
        void setupMonoDisplay();
        void setupSSD1309Display();
        #if defined(ESP32)
        void setupEPaperDisplay();
        void setupSharpDisplay();
        #endif

        // Display handler functions (called from DataScreen)
        void handleMonoDisplay();
        void handleSSD1309Display();
        #if defined(ESP32)
        void handleEPaperDisplay();
        void handleSharpDisplay();
        #endif

        // Display loop functions (called from main loop)
        void loopMonoDisplay();
        void loopSSD1309Display();
        #if defined(ESP32)
        void loopEPaperDisplay();
        void loopSharpDisplay();
        #endif

        // Helper functions
        bool motionSensorActive();
        int8_t ivQuality2RadioRSSI(int8_t invQuality);

    private:
        // Core components
        IApp *app;
        HmSystem *sys;

        TaskHandle_t taskHandle;
        std::atomic<bool> tickSec;
        DisplayData displayData;
        bool newPayload;
        uint8_t loopCnt;
        SettingDisplay *cfg;
        uint16_t refreshCycle;

        // Display instances
        DisplayMono *mono;                    // Legacy mono displays
        DisplaySSD1309 ssd1309;               // New SSD1309 implementation (stack object)

        #if defined(ESP32)
        DisplayEPaper epaper;                 // ePaper display (stack object)
        DisplaySHARP sharp;                   // Sharp display (stack object)
        #endif

        // Function pointers for unified display handling
        void (Display::*displayHandler)();    // Handler for DataScreen
        void (Display::*displayLooper)();     // Handler for main loop
};

#endif /*PLUGIN_DISPLAY*/
#endif /*__DISPLAY__*/
