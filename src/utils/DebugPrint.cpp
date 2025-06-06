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
    , functionFilter {Function::Default}

    , mutex {nullptr}
    , mutexBuffer {}
{
    this->queue = xQueueCreate(50, sizeof(LogMessage));
    mutex = xSemaphoreCreateBinaryStatic(&mutexBuffer);
    xSemaphoreGive(mutex);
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
        4096,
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

void DebugPrint::setFunctionFilter(Function filter) {
    this->functionFilter.store(filter);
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
        case Level::Splitted: return "S";
    }
}

void DebugPrint::error(const char* format, ...) {
    va_list args;
    va_start(args, format);
    addLogMessage(Level::Error, Function::Unfiltered, format, args);
    va_end(args);
}

void DebugPrint::warn(const char* format, ...) {
    #if (COMP_LOG_LEVEL >= LOG_WARN)
    if(static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Warning)) {
        va_list args;
        va_start(args, format);
        addLogMessage(Level::Warning, Function::Unfiltered, format, args);
        va_end(args);
    }
    #endif
}

void DebugPrint::info(const char* format, ...) {
    #if (COMP_LOG_LEVEL >= LOG_INFO)
    if(static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Info)) {
        va_list args;
        va_start(args, format);
        addLogMessage(Level::Info, Function::Unfiltered, format, args);
        va_end(args);
    }
    #endif
}

void DebugPrint::debug(Function filter, const char* format, ...) {
    #if (COMP_LOG_LEVEL >= LOG_DEBUG)
    if(static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Debug)) {
        va_list args;
        va_start(args, format);
        addLogMessage(Level::Debug, filter, format, args);
        va_end(args);
    }
    #endif
}

void DebugPrint::verbose(Function filter, const char* format, ...) {
    #if (COMP_LOG_LEVEL >= LOG_VERBOSE)
    if(static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Verbose)) {
        va_list args;
        va_start(args, format);
        addLogMessage(Level::Verbose, filter, format, args);
        va_end(args);
    }
    #endif
}

void DebugPrint::error(String msg) {
    va_list args;
    addLogMessage(Level::Error, Function::Unfiltered, msg.substring(0, MaxLogMsgLength-1).c_str(), args);
}

void DebugPrint::warn(String msg) {
    #if (COMP_LOG_LEVEL >= LOG_WARN)
    if(static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Warning)) {
        va_list args;
        addLogMessage(Level::Warning, Function::Unfiltered, msg.substring(0, MaxLogMsgLength-1).c_str(), args);
    }
    #endif
}

void DebugPrint::info(String msg) {
    #if (COMP_LOG_LEVEL >= LOG_INFO)
    if(static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Info)) {
        va_list args;
        addLogMessage(Level::Info, Function::Unfiltered, msg.substring(0, MaxLogMsgLength-1).c_str(), args);
    }
    #endif
}

void DebugPrint::debug(Function filter, String msg) {
    #if (COMP_LOG_LEVEL >= LOG_DEBUG)
    if(static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Debug)) {
        va_list args;
        addLogMessage(Level::Debug, filter, msg.substring(0, MaxLogMsgLength-1).c_str(), args);
    }
    #endif
}

void DebugPrint::verbose(Function filter, String msg) {
    #if (COMP_LOG_LEVEL >= LOG_VERBOSE)
    if(static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Verbose)) {
        va_list args;
        addLogMessage(Level::Verbose, filter, msg.substring(0, MaxLogMsgLength-1).c_str(), args);
    }
    #endif
}

void DebugPrint::addLogMessage(Level level, Function filter, const char* format, va_list args) {
    if(nullptr != this->app) {
        xSemaphoreTake(mutex, portMAX_DELAY);
        Function currentFilter = this->functionFilter.load();

        if((Level::Error == level) || (Level::Warning == level) || (Level::Info == level)
            || (static_cast<uint16_t>(currentFilter) & static_cast<uint16_t>(filter))) {
            this->msg.level = level;
            this->msg.timestamp = Timer.getTimestampMs();
            int16_t len = vsnprintf(tempBuffer, MaxLogMsgLength, format, args);

            if(len >= 0) {
                int16_t offset = 0;

                while(offset < len) {
                    uint16_t copyLen = std::min(LogMsgLength - 1, len - offset);
                    memcpy(this->msg.text, tempBuffer + offset, copyLen);
                    offset += copyLen;
                    msg.text[copyLen] = '\0';

                    if(pdTRUE != xQueueSendToBack(queue, &this->msg, 1)) {
                        this->overflow.store(true);
                        break;
                    }
                    this->msg.level = Level::Splitted;
                }

            }

        }
        xSemaphoreGive(mutex);
    }
}

void DebugPrint::startLoop(DebugPrint* c) {
    c->loop();
}


void DebugPrint::loop() {
    UBaseType_t itemsInQueue;
    LogMessage out;

    while(1) {
        if (pdTRUE == xQueueReceive(this->queue, &out, portMAX_DELAY)) {
            Serial.println(out.text);
            if(this->forceFlush)
                Serial.flush();

            if(nullptr != this->callback)
                (callback)(out.level, out.timestamp, out.text);

            if(this->overflow.exchange(false)) {
                snprintf(out.text, MaxLogMsgLength, "queue overflow");
                Serial.println(out.text);
                if(nullptr != this->app && nullptr != this->callback)
                    (callback)(Level::Warning, out.timestamp, out.text);
            }
        }
    }
}

// generate global instance
DebugPrint Log;