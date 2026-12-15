//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __HEALTHMONITOR_HPP__
    #define __HEALTHMONITOR_HPP__

    #include <Arduino.h>
    #include <ArduinoJson.h>

class HealthMonitor {
    private:                                               /* types */
        static constexpr float StallThresholdUs = 1000000; // 1 second

    public:
        explicit HealthMonitor()
            : lastLoopStartMicros(0)
            , lastLoopDuration(0)

            , stallCounter(0)
            , maxStallDurationUs(0)

            , avg1(0.0f)
            , avg5(0.0f)
            , avg15(0.0f)
            , avg1h(0.0f)
            , avg12h(0.0f)
            , avg24h(0.0f)

            , lpsCounter(0)
            , lastLpsCalcMillis(millis())
            , currentLps(0) {
            lastLoopStartMicros = micros();
        }

        inline void onLoopStart() {
            uint32_t now        = micros();
            lastLoopDuration    = now - lastLoopStartMicros;
            lastLoopStartMicros = now;
        }

        inline void onLoopEnd() {
            checkForStall(lastLoopDuration);
            updateAverages(lastLoopDuration);
            updateLps();
        }

        // serialize everything into JSON
        void toJson(JsonObject obj) const {
            obj["stall_cnt"]    = stallCounter;
            obj["max_stall_us"] = maxStallDurationUs;

            obj["lps"] = currentLps;

            JsonObject avg = obj["us"].to<JsonObject>();
            avg["avg1"]    = avg1;
            avg["avg5"]    = avg5;
            avg["avg15"]   = avg15;
            avg["avg60"]   = avg1h;
            avg["avg12h"]  = avg12h;
            avg["avg24h"]  = avg24h;
        }

    private:
        inline void checkForStall(uint32_t duration) {
            if (duration > StallThresholdUs) {
                stallCounter++;
                maxStallDurationUs = std::max(maxStallDurationUs, duration);
            }
        }

        void updateAverages(uint32_t d) {
            // EWMA smoothing coefficients (exponential weighted moving average)
            const float a1  = 1.0f / 60.0f;
            const float a5  = 1.0f / 300.0f;
            const float a15 = 1.0f / 900.0f;

            const float a1h  = 1.0f / 3600.0f;
            const float a12h = 1.0f / 43200.0f;
            const float a24h = 1.0f / 86400.0f;

            avg1 += a1 * (d - avg1);
            avg5 += a5 * (d - avg5);
            avg15 += a15 * (d - avg15);

            avg1h += a1h * (d - avg1h);
            avg12h += a12h * (d - avg12h);
            avg24h += a24h * (d - avg24h);
        }

        inline void updateLps() {
            lpsCounter++;

            uint32_t now = millis();
            if (now - lastLpsCalcMillis >= 1000) {
                currentLps = lpsCounter;
                lpsCounter = 0;
                lastLpsCalcMillis += 1000; // keeps time drift minimal
            }
        }

    private:
        uint32_t lastLoopStartMicros;
        uint32_t lastLoopDuration;

        uint32_t stallCounter;
        uint32_t maxStallDurationUs;

        float avg1;
        float avg5;
        float avg15;
        float avg1h;
        float avg12h;
        float avg24h;

        // LPS (loops per second)
        uint32_t lpsCounter;
        uint32_t lastLpsCalcMillis;
        uint32_t currentLps;
};

#endif /*__HEALTHMONITOR_HPP__*/
