//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_UTIL_RTC)

#ifndef RTC_H
#define RTC_H

#include <Arduino.h>
#include "freertos/semphr.h"

#include <RTClib.h>

class RTC {
    public:
        static RTC& instance();
        bool init();
        uint32_t getTimestamp();
        bool setTimestamp(const uint32_t timestamp);
        tm getTime();
        bool setTime(const struct tm *timeinfo);
        float getTemperature();
        bool isAvailable() const;
    private:
        RTC_DS3231 _rtc;
        bool useRtc = false;
};

#endif /*RTC_H*/

#endif /*ENABLE_UTIL_RTC*/