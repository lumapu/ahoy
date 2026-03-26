//-----------------------------------------------------------------------------
// 2023 Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/3.0/de/
//-----------------------------------------------------------------------------
#include <Arduino.h>
#include "helper.h"
#include "DebugPrint.hpp"
#include "../plugins/plugin_lang.h"
#include <iomanip> // std::setprecision
#include <math.h>
#include "time.h"

#define dt_SHORT_STR_LEN_i18n  3 // the length of short strings
static char buffer_i18n[dt_SHORT_STR_LEN_i18n + 1];  // must be big enough for longest string and the terminating null
const char monthShortNames_P[] PROGMEM = STR_MONTHNAME_3_CHAR_LIST;
const char dayShortNames_P[] PROGMEM = STR_DAYNAME_3_CHAR_LIST;

namespace ah {
    void ip2Arr(uint8_t ip[], const char *ipStr) {
        uint8_t p = 1;
        memset(ip, 0, 4);
        for(uint8_t i = 0; i < 16; i++) {
            if(ipStr[i] == 0)
                return;
            if(0 == i)
                ip[0] = atoi(ipStr);
            else if(ipStr[i] == '.')
                ip[p++] = atoi(&ipStr[i+1]);
        }
    }

    // note: char *str needs to be at least 16 bytes long
    void ip2Char(uint8_t ip[], char *str) {
        if(0 == ip[0])
            str[0] = '\0';
        else
            snprintf(str, 16, "%d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]);
    }

    float round1(float value) {
        return round(value * 10) / 10.0;
    }

    float round2(float value) {
        return round(value * 100) / 100.0;
    }

    float round3(float value) {
        return round(value * 1000) / 1000.0;
    }

    String getDateTimeStr(time_t t) {
        char str[20];
        struct tm local_tm = *localtime(&t);

        if(0 == t)
            sprintf(str, "n/a");
        else
            sprintf(str, "%04d-%02d-%02d %02d:%02d:%02d", local_tm.tm_year + 1900, local_tm.tm_mon+1, local_tm.tm_mday, local_tm.tm_hour, local_tm.tm_min, local_tm.tm_sec);
        return String(str);
    }

    String getDateTimeStrFile(time_t t) {
        char str[20];
        struct tm local_tm = *localtime(&t);
        if(0 == t)
            sprintf(str, "na");
        else
            sprintf(str, "%04d-%02d-%02d_%02d-%02d-%02d", local_tm.tm_year + 1900, local_tm.tm_mon+1, local_tm.tm_mday, local_tm.tm_hour, local_tm.tm_min, local_tm.tm_sec);
        return String(str);
    }

    /*String getDateTimeStrShort(time_t t) {
        char str[20];
        if(0 == t)
            sprintf(str, "n/a");
        else {
            sprintf(str, "%3s ", dayShortStr(dayOfWeek(t)));
            sprintf(str+4, "%2d.%3s %02d:%02d", day(t), monthShortStr(month(t)), hour(t), minute(t));
        }
        return String(str);
    }*/

    String getTimeStr(time_t t) {
        char str[9];
        struct tm local_tm = *localtime(&t);
        if(0 == t)
            sprintf(str, "n/a");
        else
            sprintf(str, "%02d:%02d:%02d", local_tm.tm_hour, local_tm.tm_min, local_tm.tm_sec);
        return String(str);
    }

    String getTimeStrMs(uint64_t t) {
        char str[13];
        time_t utc = time(NULL);
        struct tm local_tm = *localtime(&utc);
        if(0 == t)
            sprintf(str, "n/a");
        else {
            uint16_t m = t % 1000;
            t = t / 1000;
            sprintf(str, "%02d:%02d:%02d.%03d", local_tm.tm_hour, local_tm.tm_min, local_tm.tm_sec, m);
        }
        return String(str);
    }

    int32_t getTimeOffset() {
        time_t utc = time(NULL);

        struct tm local_tm = *localtime(&utc);
        struct tm utc_tm   = *gmtime(&utc);

        time_t local_t = mktime(&local_tm);
        time_t utc_t   = mktime(&utc_tm);

        return (int32_t)(local_t - utc_t);
    }

    static char* monthShortStr_i18n(uint8_t month) {
        for (int i=0; i < dt_SHORT_STR_LEN_i18n; i++)
            buffer_i18n[i] = pgm_read_byte(&(monthShortNames_P[i + month * dt_SHORT_STR_LEN_i18n]));
        buffer_i18n[dt_SHORT_STR_LEN_i18n] = 0;
        return buffer_i18n;
    }

    static char* dayShortStr_i18n(uint8_t day) {
        for (int i=0; i < dt_SHORT_STR_LEN_i18n; i++)
            buffer_i18n[i] = pgm_read_byte(&(dayShortNames_P[i + day * dt_SHORT_STR_LEN_i18n]));
        buffer_i18n[dt_SHORT_STR_LEN_i18n] = 0;
        return buffer_i18n;
    }

    /*String getDateTimeStrShort_i18n(time_t t) {
        char str[20];
        if(0 == t)
            sprintf(str, "n/a");
        else {
            sprintf(str, "%3s ", dayShortStr_i18n(dayOfWeek(t)));
            sprintf(str+4, "%2d.%3s %02d:%02d", day(t), monthShortStr_i18n(month(t)), hour(t), minute(t));
        }
        return String(str);
    }*/

    uint64_t Serial2u64(const char *val) {
        char tmp[3];
        uint64_t ret = 0ULL;
        memset(tmp, 0, 3);
        for(uint8_t i = 0; i < 6; i++) {
            tmp[0] = val[i*2];
            tmp[1] = val[i*2 + 1];
            if((tmp[0] == '\0') || (tmp[1] == '\0'))
                break;
            uint64_t u64 = strtol(tmp, NULL, 16);
            ret |= (u64 << ((5-i) << 3));
        }
        return ret;
    }

    uint8_t dumpBuf(char msgBuf[], uint16_t maxLength, uint8_t buf[], uint8_t len, uint8_t firstRepl, uint8_t lastRepl) {
        uint8_t pos = 0;
        for(uint8_t i = 0; i < len; i++) {
            if((i < firstRepl) || (i > lastRepl) || (0 == firstRepl))
                pos+= snprintf(&msgBuf[pos], maxLength - pos, "%02X ", buf[i]);
            else
                pos+= snprintf(&msgBuf[pos], maxLength - pos, " * ");
        }
        return maxLength-pos;
    }

    uint32_t getMaxAllocHeap(int reserve) {
        uint32_t maxAllocHeap = 0;
        #if defined(ESP32)
            maxAllocHeap = ESP.getMaxAllocHeap();
            if(maxAllocHeap > reserve)
                maxAllocHeap -= reserve; // reserve 1k
            else
                maxAllocHeap = 0;
        #endif
        return maxAllocHeap;
    }

    float readTemperature() {
        /*// ADC1 channel 0 is GPIO36
        adc1_config_width(ADC_WIDTH_BIT_12);
        adc1_config_channel_atten(ADC1_CHANNEL_0, ADC_ATTEN_DB_0);
        int adc_reading = adc1_get_raw(ADC1_CHANNEL_0);
        // Convert the raw ADC reading to a voltage in mV
        esp_adc_cal_characteristics_t characteristics;
        esp_adc_cal_value_t val_type = esp_adc_cal_characterize(ADC_UNIT_1, ADC_ATTEN_DB_0, ADC_WIDTH_BIT_12, 1100, &characteristics);
        uint32_t voltage = esp_adc_cal_raw_to_voltage(adc_reading, &characteristics);
        // Convert the voltage to a temperature in Celsius
        // This formula is an approximation and might need to be calibrated for your specific use case.
        float temperature = (voltage - 500) / 10.0;*/

        #if defined(ESP32)
        return temperatureRead();
        #else
        return 0;
        #endif
    }

    std::string to_string_prec(float value, int decimals) {
        std::ostringstream ss;
        ss << std::fixed << std::setprecision(decimals) << value;
        return ss.str();
    }
}
