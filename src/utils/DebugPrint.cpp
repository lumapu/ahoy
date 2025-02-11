//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "DebugPrint.hpp"

DebugPrint::DebugPrint()
    : timestamp {nullptr}
    , logQueue {nullptr}
    , logLevel {Level::Info}
    , callback {nullptr}
    , forceFlush {false}
{

}

void DebugPrint::setup(uint32_t *timestamp, Callback callback, uint32_t baud) {
    Serial.begin(baud);
    while (!Serial)
        yield();

    this->timestamp = timestamp;
    this->callback = callback;

    logQueue = xQueueCreate(QueueLength, sizeof(LogMessage));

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
        case Level::Warning: return "w";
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
    if(nullptr == this->timestamp)
        return;
    LogMessage msg;

    msg.level = level;
    msg.timestamp = *this->timestamp;
    vsnprintf(msg.text, MaxLogMsgLength, format, args);

    // add to queue, blocks once queue is full
    xQueueSend(this->logQueue, &msg, portMAX_DELAY);
}

void DebugPrint::startLoop(DebugPrint* c) {
    c->loop();
}

void DebugPrint::loop() {
    LogMessage msg;
    for (;;) {
        // block wait until queue has an entry
        if (xQueueReceive(this->logQueue, &msg, portMAX_DELAY) == pdTRUE) {
            Serial.println(msg.text);
            if(this->forceFlush)
                Serial.flush();

            if(nullptr != this->callback)
                (callback)(msg.level, msg.timestamp, msg.text);
        }
    }
}

// generate global instance
DebugPrint Log;