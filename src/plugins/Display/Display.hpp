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
#include "Display_Mono.h"
#include "Display_Mono_128X32.h"
#include "Display_Mono_128X64.h"
#include "Display_Mono_84X48.h"
#include "Display_Mono_64X48.h"
#include "Display_ePaper.h"
#include "Display_SHARP.h"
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

        // approximate RSSI in dB by invQuality levels from heuristic function (very unscientific but better than nothing :-) )
        int8_t ivQuality2RadioRSSI(int8_t invQuality);

    private:
        IApp *app;
        HmSystem *sys;

        TaskHandle_t taskHandle;
        std::atomic<bool> tickSec;
        DisplayData displayData;
        bool newPayload;
        uint8_t loopCnt;
        SettingDisplay *cfg;
        uint16_t refreshCycle;

        DisplayMono *mono;
        DisplaySSD1309 ssd1309;

        #if defined(ESP32)
        DisplayEPaper epaper;
        DisplaySHARP sharp;
        #endif
};

#endif /*PLUGIN_DISPLAY*/
#endif /*__DISPLAY__*/
