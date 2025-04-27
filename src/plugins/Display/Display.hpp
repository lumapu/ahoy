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
#include "Display_data.h"

// #define DISPLAY_CLIENT_USE_WATCHDOG

class Display {
    public: /*types*/
        static constexpr uint8_t TaskPriority = 1; // 1 = low prio
        static constexpr int TaskCoreNumber = tskNO_AFFINITY; // any core

        using InverterStatus = Inverter::InverterStatus;

    public:
        Display(IApp *app, HmSystem *sys, uint32_t* timestamp);
        virtual ~Display() = default;

        void setup(SettingDisplay *cfg);
        void payloadEventListener(uint8_t cmd);
        void tickerSecond();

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
        uint32_t *utcTs;

        TaskHandle_t taskHandle;
        std::atomic<bool> tickSec;
        DisplayData displayData;
        bool newPayload;
        uint8_t loopCnt;
        SettingDisplay *cfg;
        uint16_t refreshCycle;

        DisplayMono *mono;
        #if defined(ESP32)
        DisplayEPaper epaper;
        #endif
};

#endif /*PLUGIN_DISPLAY*/

#endif /*__DISPLAY__*/
