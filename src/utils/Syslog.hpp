//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SYSLOG_H__
#define __SYSLOG_H__

#pragma once

#include <WiFi.h>
#include <WiFiUdp.h>
#include "DebugPrint.hpp"

//#include "../core/Component.hpp"

#ifdef ENABLE_SYSLOG

// #define SYSLOG_CLIENT_USE_WATCHDOG

#define SYSLOG_BUF_SIZE 255

#define PRI_EMERGENCY 0
#define PRI_ALERT     1
#define PRI_CRITICAL  2
#define PRI_ERROR     3
#define PRI_WARNING   4
#define PRI_NOTICE    5
#define PRI_INFO      6
#define PRI_DEBUG     7

#define FAC_USER   1
#define FAC_LOCAL0 16
#define FAC_LOCAL1 17
#define FAC_LOCAL2 18
#define FAC_LOCAL3 19
#define FAC_LOCAL4 20
#define FAC_LOCAL5 21
#define FAC_LOCAL6 22
#define FAC_LOCAL7 23

class DbgSyslog : public Component {
    public: /*types*/
        using Level = DebugPrint::Level;

        static constexpr TickType_t LogTimeout = 100; // ms

    private: /*types*/
        static constexpr uint8_t TaskPriority = 1; // 1 = low prio
        static constexpr int TaskCoreNumber = 1; // core 1

        static constexpr uint16_t LogMsgLength = 109;

        struct LogMessage {
            uint8_t severity;
//            uint64_t timestamp;
            char text[LogMsgLength];

//            LogMessage(uint64_t ts, Level lvl)
//                : level(lvl), timestamp(ts)
//            {
//            }
        };

    public:
        DbgSyslog();
        virtual ~DbgSyslog() = default;

        void setup (const std::string devName, bool enabled, uint8_t syslogIp[4], uint16_t syslogPort);
        static void worker(DbgSyslog* c);
        void loop(void);

        void setNetworkState(bool connected);

        void callback(Level level, uint64_t timestampMs, const char* text);

    private:
        void log(uint8_t facility, uint8_t severity, const char* msg);

    private:
        bool enabled;
        std::string deviceName;
        IPAddress syslogServerIP;
        uint16_t syslogPort;
        bool connected;
        WiFiUDP udp;

        TaskHandle_t taskHandle;

        uint32_t lostCnt;

        SwapBuffer<LogMessage, LogTimeout> buffer;
};

#endif /* ENABLE_SYSLOG */

#endif /* __SYSLOG_H__ */
