//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SYSLOG_HPP__
    #define __SYSLOG_HPP__

    #ifdef ENABLE_PLUGIN_SYSLOG

    // #define ENABLE_PLUGIN_SYSLOG_DIAGNOSTICS

    // #define SYSLOG_CLIENT_USE_WATCHDOG

        #include <WiFi.h>
        #include <WiFiUdp.h>
        #include <atomic>
        #include <lwip/netif.h>
        #include "utils/DebugPrint.hpp"

    // #include "core/Component.hpp"

        #define SYSLOG_BUF_SIZE 255

        #define PRIORITY_EMERGENCY 0
        #define PRIORITY_ALERT 1
        #define PRIORITY_CRITICAL 2
        #define PRIORITY_ERROR 3
        #define PRIORITY_WARNING 4
        #define PRIORITY_NOTICE 5
        #define PRIORITY_INFO 6
        #define PRIORITY_DEBUG 7

        #define FACILITY_USER 1
        #define FACILITY_LOCAL0 16
        #define FACILITY_LOCAL1 17
        #define FACILITY_LOCAL2 18
        #define FACILITY_LOCAL3 19
        #define FACILITY_LOCAL4 20
        #define FACILITY_LOCAL5 21
        #define FACILITY_LOCAL6 22
        #define FACILITY_LOCAL7 23

class DbgSyslog : public Component {
    public: /*types*/
        using Level    = DebugPrint::Level;
        using Function = DebugPrint::Function;

        static constexpr TickType_t LogTimeout = 100; // ms

    private: /*types*/
        enum class BindingMode : uint8_t { Any, WireGuard };

        static constexpr uint8_t TaskPriority = 1; // 1 = low prio
        static constexpr int TaskCoreNumber   = 1; // core 1

        static constexpr size_t LogAppNameLength = 16;
        static constexpr size_t LogMsgLength     = DebugPrint::LogMsgLength;

        struct LogMessage {
                uint8_t severity;
                char appName[LogAppNameLength];
                // Syslog-Spezifikation (RFC3164 / RFC5424) emergency=0, alert=1, critical=2, error=3, warning=4,
                // notice=5, info=6, debug=7
                char text[LogMsgLength];
        };

    public:
        DbgSyslog();
        ~DbgSyslog();

        void setup(const std::string devName, bool enabled, uint8_t syslogIp[4], uint16_t syslogPort);
        static void worker(void* pvParameters);
        uint32_t loop(void);

        void setNetworkState(bool connected);

        void callback(const Level& level, const uint64_t& timestampMs, const Function& function, const char* text);

        void getInfos(JsonObject obj) const;

    private:
        bool sendLog(uint8_t facility, uint8_t severity, const char* appName, const char* text);
        bool openSocketForCurrentRoute();
        bool shouldBindWireGuard(struct netif*& selectedRouteNetif) const;
        bool findWireGuardTunnelIp(IPAddress& wgIp) const;

    private:
        volatile bool enabled;
        std::string deviceName;
        IPAddress syslogServerIP;
        uint16_t syslogPort;
        volatile bool networkConnected;
        bool socketReady;
        BindingMode bindingMode;
        SemaphoreHandle_t udpMutex;

        #if defined(ENABLE_PLUGIN_SYSLOG_DIAGNOSTICS)
        std::atomic<uint32_t> sendAttempts;
        std::atomic<uint32_t> sendMutexTimeouts;
        std::atomic<uint32_t> sendNoNetworkSkips;
        std::atomic<uint32_t> sendNoSocketSkips;
        std::atomic<uint32_t> sendBeginFailures;
        std::atomic<uint32_t> sendWriteFailures;
        std::atomic<uint32_t> sendEndFailures;
        std::atomic<uint32_t> sendOk;
        std::atomic<uint32_t> callbackDrops;
        std::atomic<int32_t> lastSendErrno;
        std::atomic<uint32_t> routeWgSends;
        std::atomic<uint32_t> routeNonWgSends;
        std::atomic<uint32_t> routeNoRouteSends;
        std::atomic<uint32_t> lastRouteIfCode;
        #endif

        WiFiUDP udp;

        volatile TaskHandle_t taskHandle;

        uint32_t lostCnt;

        SwapBuffer<LogMessage, 15, LogTimeout> buffer {false};
};

    #endif /*ENABLE_PLUGIN_SYSLOG*/

#endif /*__SYSLOG_HPP__*/
