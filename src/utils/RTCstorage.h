//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_UTIL_RTCMEMORY)

#ifndef __UTIL_RTCSTORAGE_H__
#define __UTIL_RTCSTORAGE_H__



#pragma once



#define UTIL_RTCSTORAGE_VERSION    1



#include <Arduino.h>



struct RTCstorage {
    uint32_t magic = 0;
    uint16_t version = 0;
    uint32_t crc = 0;

    // Plugins / battery
    bool state = false;
};



#endif /*__UTIL_RTCSTORAGE_H__*/

#endif /*ENABLE_UTIL_RTCMEMORY*/