//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SIMULATOR_HPP__
    #define __SIMULATOR_HPP__

    #if defined(ENABLE_SIMULATOR)

        #include <math.h>

        #include "hm/HmSystem.hpp"
        #include "hm/HmInverter.hpp"
        #include "hm/Communication.hpp"
        #include "defines.h"
        #include "utils/DebugPrint.hpp"
        #include "utils/helper.h"
        #include "utils/Scheduler.hpp"

/*
 *   overrides payload of 1st configured inverter! Inverter does not need to be enabled
 *   it assumes to be an HM1200, serial needs to start with 1162
 */

class Simulator {
    public: /* types */
        using payloadListenerType = std::function<void(uint8_t cmd, Inverter* iv)>;

    public:
        Simulator(HmSystem* sys)
            : mSys {sys}
            , mIvId(0)
            , payloadCtrl(0)
            , cycle(0)
            , accumulator(0.0f)
            , seconds(0) {}

        void setup(uint8_t ivId = 0) { mIvId = ivId; }

        void tick(Communication& communication) {
            uint8_t cmd, len;
            uint8_t* payload;
            getPayload(&cmd, &payload, &len);

            Inverter* iv = mSys->findInverterById(mIvId);
            if (nullptr == iv)
                return;

            Log.verbose(DebugPrint::Function::Inverter, "%4d: add payload with cmd: 0x%02X", cycle++, cmd);

            if (GridOnProFilePara == cmd) {
                iv->addGridProfile(payload, len);
                return;
            }

            communication.processPayload(iv, cmd, payload, len);

            seconds += 2; // the tick functions is called in a 2s interval
        }

    private:
        inline void getPayload(uint8_t* cmd, uint8_t* payload[], uint8_t* len) {
            switch (payloadCtrl) {
                default:
                    *cmd = RealTimeRunData_Debug;
                    break;
                case 1:
                    *cmd = SystemConfigPara;
                    break;
                case 3:
                    *cmd = InverterDevInform_All;
                    break;
                case 5:
                    *cmd = InverterDevInform_Simple;
                    break;
                case 7:
                    *cmd = GridOnProFilePara;
                    break;
            }

            if (payloadCtrl < 8)
                payloadCtrl++;

            switch (*cmd) {
                default:
                case RealTimeRunData_Debug:
                    *payload = plRealtime;
                    modifyAcPwr();
                    modifyDcYieldDay();
                    *len = 62;
                    break;
                case InverterDevInform_All:
                    *payload = plFirmware;
                    *len     = 14;
                    break;
                case InverterDevInform_Simple:
                    *payload = plPart;
                    *len     = 14;
                    break;
                case SystemConfigPara:
                    *payload = plLimit;
                    *len     = 14;
                    break;
                case AlarmData:
                    *payload = plAlarm;
                    *len     = 26;
                    break;
                case GridOnProFilePara:
                    *payload = plGrid;
                    *len     = 70;
                    break;
            }
        }

        void modifyAcPwr() {
            uint16_t* val         = (uint16_t*)&plRealtime[50];
            const uint16_t P_MAX  = 12000;
            const float SIGMA     = 10000.0f;
            const float PEAK_TIME = 21600.0f; // peak time after seconds

            // Gauß-Formel: P(t) = Pmax * exp(-((t - peak)^2) / (2 * sigma^2))
            float exponent = -powf(seconds - PEAK_TIME, 2.0f) / (2.0f * powf(SIGMA, 2.0f));
            float power    = P_MAX * expf(exponent);

            (*val) = __builtin_bswap16((uint16_t)power);
        }

        void modifyDcYieldDay() {
            uint16_t* val = (uint16_t*)&plRealtime[20];
            uint16_t* pwr = (uint16_t*)&plRealtime[50];

            // Add current power (0.1W) to yield.
            // Calculation: (Power / 10) * (2 seconds / 3600 seconds)
            // To keep it as 0.1Wh: (currentPowerFixed * 2) / 3600
            accumulator += (float)(*pwr) / 10.0f * 2.0f / 3600.0f;

            // Return as uint16_t in 0.1 Wh units
            (*val) = __builtin_bswap16((uint16_t)accumulator);
        }

    private:
        HmSystem* mSys;
        uint8_t mIvId;
        payloadListenerType mCbPayload;
        uint8_t payloadCtrl;
        uint32_t cycle;
        float accumulator; // internal accumulator in Wh * 100 to maintain precision during small additions
        uint32_t seconds;

    private:
        uint8_t plRealtime[62] = {0x00, 0x01, 0x01, 0x24, 0x00, 0x22, 0x00, 0x23, 0x00, 0x63, 0x00, 0x65, 0x00,
                                  0x08, 0x5c, 0xbb, 0x00, 0x09, 0x6f, 0x08, 0x00, 0x00, 0x00, 0x0c, 0x01, 0x1e,
                                  0x00, 0x22, 0x00, 0x21, 0x00, 0x60, 0x00, 0x5f, 0x00, 0x08, 0xdd, 0x84, 0x00,
                                  0x09, 0x13, 0x6f, 0x00, 0x0b, 0x00, 0x0b, 0x09, 0x27, 0x13, 0x8c, 0x01, 0x75,
                                  0x00, 0xc2, 0x00, 0x10, 0x03, 0x77, 0x00, 0x61, 0x00, 0x02};

        uint8_t plPart[14] = {0x27, 0x1c, 0x10, 0x12, 0x10, 0x01, 0x01, 0x00, 0x0a, 0x00, 0x20, 0x01, 0x00, 0x00};

        uint8_t plFirmware[14] = {0x00, 0x01, 0x80, 0x01, 0x00, 0x01, 0x60, 0x42, 0x60, 0x42, 0x00, 0x00, 0x00, 0x00};

        uint8_t plLimit[14] = {0x00, 0x01, 0x03, 0xe8, 0x00, 0x00, 0x03, 0xe8, 0xff, 0xff, 0xff, 0xff, 0x01, 0x68};

        uint8_t plGrid[70] = {0x0D, 0x00, 0x20, 0x00, 0x00, 0x08, 0x08, 0xFC, 0x07, 0x30, 0x00, 0x01, 0x0A, 0x55,
                              0x00, 0x01, 0x09, 0xE2, 0x10, 0x00, 0x13, 0x88, 0x12, 0x8E, 0x00, 0x01, 0x14, 0x1E,
                              0x00, 0x01, 0x20, 0x00, 0x00, 0x01, 0x30, 0x07, 0x01, 0x2C, 0x0A, 0x55, 0x07, 0x30,
                              0x14, 0x1E, 0x12, 0x8E, 0x00, 0x32, 0x00, 0x1E, 0x40, 0x00, 0x07, 0xD0, 0x00, 0x10,
                              0x50, 0x00, 0x00, 0x01, 0x13, 0x9C, 0x01, 0x90, 0x00, 0x10, 0x70, 0x00, 0x00, 0x01};

        uint8_t plAlarm[26] = {0x00, 0x01, 0x80, 0x01, 0x00, 0x01, 0x51, 0xc7, 0x51, 0xc7, 0x00, 0x00, 0x00,
                               0x00, 0x80, 0x02, 0x00, 0x02, 0xa6, 0xc9, 0xa6, 0xc9, 0x65, 0x3e, 0x47, 0x21};
};

    #endif /*ENABLE_SIMULATOR*/

#endif /*__SIMULATOR_HPP__*/
