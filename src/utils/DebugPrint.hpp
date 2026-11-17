//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __DEBUGPRINT_HPP__
    #define __DEBUGPRINT_HPP__

    #include <Arduino.h>
    #include <ArduinoJson.h>

    #include <atomic>
    #include <functional>

    #include "core/Component.hpp"
    #include "utils/SwapBuffer.hpp"

    #ifndef AHOY_SERIAL_BAUD
        #define AHOY_SERIAL_BAUD 115200
    #endif

class IApp;

    // compile time log level
    #define LOG_ERROR 0
    #define LOG_WARN 1
    #define LOG_INFO 2
    #define LOG_DEBUG 3
    #define LOG_VERBOSE 4

    #define COMP_LOG_LEVEL LOG_VERBOSE

    #if defined(ENABLE_SIMULATOR)
        #define FUNCTION_INFO_COUNT 15
    #else
        #define FUNCTION_INFO_COUNT 14
    #endif

class DebugPrint : public Component {
    public:                                           /*types*/
        static constexpr TickType_t LogTimeout  = 10; // ms
#warning LogBufferSize = 25 nach tests
        static constexpr uint32_t LogBufferSize = 0;

        enum class Level : uint8_t { Error, Warning, Info, Debug, Verbose, Splitted };
        enum class Function : uint16_t {
            None       = 0x0000,
            Unfiltered = 0xFFFF,
            System     = 0x0001,
            Inverter   = 0x0002,
            Web        = 0x0004,
            ZeroExport = 0x0008,
            Powermeter = 0x0010,
            Consumer   = 0x0020,
            Battery    = 0x0040,
            Forecast   = 0x0080,
            Cashflow   = 0x0100,
            WireGuard  = 0x0200,
            Display    = 0x0400,
            History    = 0x0800,
            Mqtt       = 0x1000,
            HttpQueue  = 0x2000
            //, Default     = 0x0001 | 0x0002
        };
        using Callback = std::function<void(const Level&, const uint64_t&, const Function&, const char*)>;

    private: /*types*/
        struct FunctionInfo {
                Function function;
                std::string_view name;
        };

        static constexpr auto functionInfo = std::array {FunctionInfo {Function::System, "System"},
                                                         FunctionInfo {Function::Inverter, "Inverter"},
                                                         FunctionInfo {Function::Web, "Web"},
                                                         FunctionInfo {Function::ZeroExport, "ZeroExport"},
                                                         FunctionInfo {Function::Powermeter, "Powermeter"},
                                                         FunctionInfo {Function::Consumer, "Consumer"},
                                                         FunctionInfo {Function::Battery, "Battery"},
                                                         FunctionInfo {Function::Forecast, "Forecast"},
                                                         FunctionInfo {Function::Cashflow, "Cashflow"},
                                                         FunctionInfo {Function::WireGuard, "WireGuard"},
                                                         FunctionInfo {Function::Display, "Display"},
                                                         FunctionInfo {Function::History, "History"},
                                                         FunctionInfo {Function::Mqtt, "Mqtt"},
                                                         FunctionInfo {Function::HttpQueue, "HttpQueue"}};

        static constexpr uint8_t TaskPriority = 1; // 1 = low prio
        static constexpr int TaskCoreNumber   = 1; // core 1

    public: /*types*/
        static constexpr uint16_t LogMsgLength = 62;

        struct LogMessage {
                uint64_t timestamp;
                Level level;
                Function function;
                char text[LogMsgLength];

                LogMessage(const uint64_t& ts, const Level& lvl, const Function& function)
                    : timestamp(ts)
                    , level(lvl)
                    , function(function) {}

                LogMessage(const uint64_t& ts, const Level& lvl, const Function& function, const char* msg)
                    : timestamp(ts)
                    , level(lvl)
                    , function(function) {
                    size_t len = std::min(strlen(msg), static_cast<size_t>(LogMsgLength - 1));
                    strncpy(this->text, msg, len);
                    this->text[len] = '\0';
                }
        };

        static_assert(sizeof(LogMessage) == 80, "check alignment");
        static_assert((LogBufferSize * LogMsgLength) < 3000, "check heap");

    public:
        DebugPrint(uint32_t baud = AHOY_SERIAL_BAUD);
        virtual ~DebugPrint() = default;

        void setup(IApp* app, Callback callback = nullptr);
        uint32_t loop();

        void setLogLevel(Level level);
        Level getLogLevel() const { return logLevel; }
        uint16_t parseFunctionFilter(JsonArray filterArray);
        void setFunctionFilter(uint16_t filterMask);
        void setFunctionFilter(JsonArray filterArray);
        void setFunctionFilter(Function filter);
        uint16_t getFunctionFilterMask();

        static String levelToString(Level level);
        static const char* getFunctionStr(Function function);

        void moduleList(JsonObject obj, const char* key = "modules") const;

        // void error(const char* format, ...);
        void error(Function filter, const char* format, ...);
        // void warn(const char* format, ...);
        void warn(Function filter, const char* format, ...);
        // void info(const char* format, ...);
        void info(Function filter, const char* format, ...);
        void debug(Function filter, const char* format, ...);
        void verbose(Function filter, const char* format, ...);

    private:
        void addLogMessage(Level level, Function filter, const char* format, va_list args);

    private:
        IApp* app;
        Level logLevel;
        Callback callback;
        std::atomic<uint16_t> functionFilter;
        std::atomic<bool> logPending;

        SwapBuffer<LogMessage, LogBufferSize, LogTimeout> buffer;
};

extern DebugPrint Log;

#endif /*__DEBUGPRINT_HPP__*/
