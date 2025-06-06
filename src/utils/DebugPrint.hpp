//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __DEBUG_PRINT_HPP__
#define __DEBUG_PRINT_HPP__

#include <Arduino.h>
#include <freertos/task.h>

#include <atomic>
#include <functional>

class IApp;

// compile time log level
#define LOG_ERROR   0
#define LOG_WARN    1
#define LOG_INFO    2
#define LOG_DEBUG   3
#define LOG_VERBOSE 4

#define COMP_LOG_LEVEL      LOG_INFO

class DebugPrint {
    public: /*types*/
        static constexpr uint16_t MaxLogMsgLength = 300;

        enum class Level : uint8_t {
            Error,
            Warning,
            Info,
            Debug,
            Verbose,
            Splitted
        };
        enum class Function : uint16_t {
            None        = 0x0000,
            Unfiltered  = 0xFFFF,
            System      = 0x0001,
            Inverter    = 0x0002,
            Web         = 0x0004,
            Powermeter  = 0x0008,
            Consumer    = 0x0010,
            Battery     = 0x0020,
            Display     = 0x0040,
            History     = 0x0080,
            Mqtt        = 0x0100,
            Default     = 0x0001 | 0x0002
        };
        using Callback = std::function<void(Level, uint64_t, const char*)>;

    private: /*types*/
        static constexpr uint16_t LogMsgLength = 109;
        static constexpr uint8_t TaskPriority = 1; // 1 = low prio
        static constexpr int TaskCoreNumber = tskNO_AFFINITY; // any core

        struct LogMessage {
            Level level;
            uint64_t timestamp;
            char text[LogMsgLength];
        };


    public:
        DebugPrint();
        virtual ~DebugPrint() = default;

        void setup(IApp *app, Callback callback = nullptr, uint32_t baud = 115200);
        void setLogLevel(Level level);
        void setForceFlush(bool flush);
        void setFunctionFilter(Function filter);
        String levelToString(Level level);

        void error(const char* format, ...);
        void warn(const char* format, ...);
        void info(const char* format, ...);
        void debug(Function filter, const char* format, ...);
        void verbose(Function filter, const char* format, ...);

        void error(String msg);
        void warn(String msg);
        void info(String msg);
        void debug(Function filter, String msg);
        void verbose(Function filter, String msg);

        static void startLoop(DebugPrint* c);

    private:
        void addLogMessage(Level level, Function filter, const char* format, va_list args);
        void loop();

    private:
        IApp *app;
        QueueHandle_t queue;
        Level logLevel;
        Callback callback;
        bool forceFlush;
        LogMessage msg;
        char tempBuffer[MaxLogMsgLength];
        std::atomic<bool> overflow;
        std::atomic<Function> functionFilter;

        SemaphoreHandle_t mutex;
        StaticSemaphore_t mutexBuffer;
};

extern DebugPrint Log;

#endif /*__DEBUG_PRINT_HPP__*/