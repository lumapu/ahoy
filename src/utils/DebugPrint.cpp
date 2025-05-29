//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "DebugPrint.hpp"
#include "../appInterface.h"
#include "Scheduler.hpp"

DebugPrint::DebugPrint()
    : app {nullptr}
    , queue {}
    , logLevel {Level::Info}
    , callback {nullptr}
    , forceFlush {false}
    , overflow {false}
{
    this->queue = xQueueCreate(100, sizeof(LogMessage));
}

void DebugPrint::setup(IApp *app, Callback callback, uint32_t baud) {
    Serial.begin(baud);
    while (!Serial)
        yield();

    this->app = app;
    this->callback = callback;

    xTaskCreatePinnedToCore(
        (TaskFunction_t)startLoop,
        "log",
        2048,
        this,
        TaskPriority,
        NULL,
        TaskCoreNumber
    );
}

void DebugPrint::setLogLevel(Level level) {
    this->logLevel = level;
}

void DebugPrint::setForceFlush(bool flush) {
    this->forceFlush = flush;
}

String DebugPrint::levelToString(Level level) {
    switch(level) {
        default:
            [[fallthrough]];
        case Level::Error: return "E";
        case Level::Warning: return "W";
        case Level::Info: return "I";
        case Level::Debug: return "D";
        case Level::Verbose: return "V";
    }
}

void DebugPrint::error(const char* format, ...) {
    va_list args;
    va_start(args, format);
    addLogMessage(Level::Error, format, args);
    va_end(args);
}

void DebugPrint::warn(const char* format, ...) {
    #if (COMP_LOG_LEVEL >= LOG_WARN)
    if(static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Warning)) {
        va_list args;
        va_start(args, format);
        addLogMessage(Level::Warning, format, args);
        va_end(args);
    }
    #endif
}

void DebugPrint::info(const char* format, ...) {
    #if (COMP_LOG_LEVEL >= LOG_INFO)
    if(static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Info)) {
        va_list args;
        va_start(args, format);
        addLogMessage(Level::Info, format, args);
        va_end(args);
    }
    #endif
}

void DebugPrint::debug(const char* format, ...) {
    #if (COMP_LOG_LEVEL >= LOG_DEBUG)
    if(static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Debug)) {
        va_list args;
        va_start(args, format);
        addLogMessage(Level::Debug, format, args);
        va_end(args);
    }
    #endif
}

void DebugPrint::verbose(const char* format, ...) {
    #if (COMP_LOG_LEVEL >= LOG_VERBOSE)
    if(static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Verbose)) {
        va_list args;
        va_start(args, format);
        addLogMessage(Level::Verbose, format, args);
        va_end(args);
    }
    #endif
}

void DebugPrint::error(String msg) {
    va_list args;
    addLogMessage(Level::Error, msg.substring(0, MaxLogMsgLength-1).c_str(), args);
}

void DebugPrint::warn(String msg) {
    #if (COMP_LOG_LEVEL >= LOG_WARN)
    if(static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Warning)) {
        va_list args;
        addLogMessage(Level::Warning, msg.substring(0, MaxLogMsgLength-1).c_str(), args);
    }
    #endif
}

void DebugPrint::info(String msg) {
    #if (COMP_LOG_LEVEL >= LOG_INFO)
    if(static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Info)) {
        va_list args;
        addLogMessage(Level::Info, msg.substring(0, MaxLogMsgLength-1).c_str(), args);
    }
    #endif
}

void DebugPrint::debug(String msg) {
    #if (COMP_LOG_LEVEL >= LOG_DEBUG)
    if(static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Debug)) {
        va_list args;
        addLogMessage(Level::Debug, msg.substring(0, MaxLogMsgLength-1).c_str(), args);
    }
    #endif
}

void DebugPrint::verbose(String msg) {
    #if (COMP_LOG_LEVEL >= LOG_VERBOSE)
    if(static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Verbose)) {
        va_list args;
        addLogMessage(Level::Verbose, msg.substring(0, MaxLogMsgLength-1).c_str(), args);
    }
    #endif
}

void DebugPrint::addLogMessage(Level level, const char* format, va_list args) {
    if(nullptr != this->app) {
        LogMessage msg;
        msg.level = level;
        msg.timestamp = Timer.getTimestampMs();
        vsnprintf(msg.text, MaxLogMsgLength, format, args);

        if(pdTRUE != xQueueSendFromISR(queue, &msg, nullptr))
            this->overflow = true;
    }
}

void DebugPrint::startLoop(DebugPrint* c) {
    c->loop();
}

void DebugPrint::loop() {
    for (;;) {
        LogMessage out;
        if (pdTRUE == xQueueReceive(this->queue, &out, 0)) {
            Serial.println(out.text);
            if(this->forceFlush)
                Serial.flush();

            if(nullptr != this->callback)
                (callback)(out.level, out.timestamp, out.text);

            if(this->overflow) {
                this->overflow = false;
                snprintf(out.text, MaxLogMsgLength, "queue overflow");
                Serial.println(out.text);
                if(nullptr != this->app)
                    (callback)(Level::Warning, out.timestamp, out.text);
            }
            vTaskDelay(1);
        } else
            vTaskDelay(3);
    }
}

// generate global instance
DebugPrint Log;