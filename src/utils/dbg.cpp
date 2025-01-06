#include "dbg.h"

#define SERIAL_DEBUG_ENABLE
//#define FORCE_FLUSH

#if (ARDUINO_USB_CDC_ON_BOOT == 0) && (CONFIG_IDF_TARGET_ESP32S3 == 1)
#undef SERIAL_DEBUG_ENABLE
#endif

DBG_CB mCb = NULL;
bool mDebugEn = true;
char mLevel = '0';
char mBuf[256];

#if !defined(NDEBUG)
    #if defined(ARDUINO)
        void DBGPRINT(char level, String str) {
            #if defined(SERIAL_DEBUG_ENABLE)
                if(0 != level) {
                    Serial.print(level);
                    Serial.print(F(": "));
                }
                Serial.print(str);
            #endif
            #if defined(FORCE_FLUSH)
                Serial.flush();
            #endif


            if(nullptr != mCb) {
                if(0 != level)
                    mLevel = level;

                if(str == F("\r\n")) {
                    mCb(mLevel, mBuf);
                    mBuf[0] = 0;
                } else
                    snprintf(mBuf, 256, "%s%s", mBuf, str.c_str());
            }
        }

        void DBGPRINT(String str) {
            DBGPRINT(0, str);
        }

        void DBGPRINTLN(char level, String str) {
            DBGPRINT(level, str);
            DBGPRINT(0, F("\r\n"));
        }

        void DBGPRINTLN(String str) {
            DBGPRINTLN(0, str);
        }

        void DHEX(uint8_t b) {
            #if defined(SERIAL_DEBUG_ENABLE)
                if( b<0x10 )
                    Serial.print(F("0"));
                Serial.print(b,HEX);
            #endif
            #if defined(FORCE_FLUSH)
                Serial.flush();
            #endif
            if(nullptr != mCb)
                snprintf(mBuf, 256, "%s%0X", mBuf, b);
        }
    #endif
#endif
