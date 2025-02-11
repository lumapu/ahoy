//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __DEBUG_PRINT_HPP__
#define __DEBUG_PRINT_HPP__

#include <Arduino.h>
#include <freertos/task.h>

#include <queue>
#include <functional>

class IApp;

// compile time log level
enum {
    LOG_ERROR = 0,
    LOG_WARN = 1,
    LOG_INFO = 2,
    LOG_DEBUG = 3,
    LOG_VERBOSE = 4
};

#define COMP_LOG_LEVEL      LOG_INFO

class DebugPrint {
    public: /*types*/
    static constexpr uint16_t MaxLogMsgLength = 100;

        enum class Level : uint8_t {
            Error,
            Warning,
            Info,
            Debug,
            Verbose
        };
        using Callback = std::function<void(Level, uint64_t, const char*)>;

    private: /*types*/
        static constexpr uint8_t QueueLength = 20;
        static constexpr uint8_t TaskPriority = 1; // 1 = low prio
        static constexpr int TaskCoreNumber = tskNO_AFFINITY; // any core

        struct LogMessage {
            Level level;
            uint64_t timestamp;
            char text[MaxLogMsgLength];
        };


    public:
        DebugPrint();
        virtual ~DebugPrint() = default;

        void setup(IApp *app, Callback callback = nullptr, uint32_t baud = 115200);
        void setLogLevel(Level level);
        void setForceFlush(bool flush);
        String levelToString(Level level);

        void error(const char* format, ...);
        void warn(const char* format, ...);
        void info(const char* format, ...);
        void debug(const char* format, ...);
        void verbose(const char* format, ...);

        void error(String msg);
        void warn(String msg);
        void info(String msg);
        void debug(String msg);
        void verbose(String msg);

        static void startLoop(DebugPrint* c);

    private:
        void addLogMessage(Level level, const char* format, va_list args);
        void loop();

    private:
        IApp *app;
        std::queue<LogMessage> queue;
        LogMessage msg;
        Level logLevel;
        Callback callback;
        bool forceFlush;

        SemaphoreHandle_t mutex;
        StaticSemaphore_t mutexBuffer;
};

extern DebugPrint Log;

#endif /*__DEBUG_PRINT_HPP__*/