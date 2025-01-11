//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __NETWORK_DEBUG_SERIAL_H__
#define __NETWORK_DEBUG_SERIAL_H__

#include <Arduino.h>

#ifdef NETWORK_SERIAL_PRINT

#if defined(F) && defined(ESP32)
  #undef F
  #define F(sl) (sl)
#endif

#define NETWORK_SERIAL_SETUP() Serial.begin(115200)
#define NETWORK_PRINTLN_ERROR(msg) Serial.println(msg)
#define NETWORK_PRINTLN_WARN(msg) Serial.println(msg)
#define NETWORK_PRINTLN_INFO(msg) Serial.println(msg)
#define NETWORK_PRINT_INFO(msg) Serial.print(msg)
#else
#define NETWORK_PRINTLN_ERROR(msg)
#define NETWORK_PRINTLN_WARN(msg)
#define NETWORK_PRINTLN_INFO(msg)
#define NETWORK_PRINT_INFO(msg)
#endif

#endif /*__NETWORK_DEBUG_SERIAL_H__*/