//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __HELPER_HPP__
    #define __HELPER_HPP__

    #include <Arduino.h>
    #include <cstdint>
    #include <cstring>
    #include <stdio.h>

    #define CHECK_MASK(a, b) ((a & b) == b)

    #define CP_U32_LittleEndian(buf, v)                                                                                \
        do {                                                                                                           \
            uint8_t* b = buf;                                                                                          \
            b[0]       = ((v >> 24) & 0xff);                                                                           \
            b[1]       = ((v >> 16) & 0xff);                                                                           \
            b[2]       = ((v >> 8) & 0xff);                                                                            \
            b[3]       = ((v) & 0xff);                                                                                 \
        } while (0)

    #define CP_U32_BigEndian(buf, v)                                                                                   \
        do {                                                                                                           \
            uint8_t* b = buf;                                                                                          \
            b[3]       = ((v >> 24) & 0xff);                                                                           \
            b[2]       = ((v >> 16) & 0xff);                                                                           \
            b[1]       = ((v >> 8) & 0xff);                                                                            \
            b[0]       = ((v) & 0xff);                                                                                 \
        } while (0)

namespace ah {
void ip2Arr(uint8_t ip[], const char* ipStr);
void ip2Char(uint8_t ip[], char* str);
float round1(float value);
float round2(float value);
float round3(float value);
String getDateTimeStr(time_t t);
String getDateTimeStrFile(time_t t);
String getTimeStr(time_t t);
String getTimeStrMs(uint64_t t);
int32_t getTimeOffset(time_t utc);
uint64_t Serial2u64(const char* str);
uint32_t getMaxAllocHeap(int reserve = 1024);

std::string to_string_prec(float value, int decimals);

float readTemperature();
} // namespace ah

#endif /*__HELPER_HPP__*/
