//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __RTC_HPP__
    #define __RTC_HPP__

    #if defined(ENABLE_UTIL_RTC)

        #include <Arduino.h>
        #include <freertos/semphr.h>

        #include <RTClib.h>

class RTC {
    public:
        static RTC& instance();
        bool init();
        uint32_t getTimestamp();
        bool setTimestamp(const uint32_t timestamp);
        tm getTime();
        bool setTime(const struct tm* timeinfo);
        float getTemperature();
        bool isAvailable() const;
        bool readDiagnostics(uint32_t& timestamp, float& temperature, bool& lostPower, bool& eepromFound);

    private:
        RTC_DS3231 _rtc;
        bool useRtc = false;
};

    #endif /*ENABLE_UTIL_RTC*/

#endif /*__RTC_HPP__*/
