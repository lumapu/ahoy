//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "DebugPrint.hpp"
#include "../appInterface.h"
#include "Scheduler.hpp"

DebugPrint::DebugPrint()
    : Component ("DebugPrint")
    , app {nullptr}
    , logLevel {Level::Info}
    , callback {nullptr}
    , functionFilter {Function::Default}
    , lostCnt {0}
    , buffer {}
{
}

void DebugPrint::setup(IApp *app, Callback callback, uint32_t baud) {
    Serial.begin(baud);
    while (!Serial)
        yield();

    this->app = app;
    this->callback = callback;
}

void DebugPrint::loop() {
    auto [buf, lostCnt] = this->buffer.consume();
    if(!buf.empty()) {
        for (const auto& msg : buf) {
            Serial.println(msg.text);
            yield();

            if(nullptr != this->callback)
                (callback)(msg.level, msg.timestamp, msg.text);
        }

        if(lostCnt != this->lostCnt) {
            this->lostCnt = lostCnt;
            warn("Lost %u log messages in the buffer", this->lostCnt);
        }
    }
}

void DebugPrint::setLogLevel(Level level) {
    this->logLevel = level;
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

void DebugPrint::addLogMessage(Level level, Function filter, const char* format, va_list args) {
    if(nullptr != this->app) {
        Function currentFilter = this->functionFilter.load();

        if ((Level::Error == level) || (Level::Warning == level) || (Level::Info == level)
            || (static_cast<uint16_t>(currentFilter) & static_cast<uint16_t>(filter))) {

            int64_t timestamp = Timer.getTimestampMs();
            int16_t len = vsnprintf(tempBuffer, MaxLogMsgLength, format, args);
            int16_t offset = 0;

            while (offset < len) {
                LogMessage msg;
                msg.timestamp = timestamp;
                msg.level = (offset == 0) ? level : Level::Splitted;

                uint16_t copyLen = std::min(LogMsgLength - 1, len - offset);
                memcpy(msg.text, tempBuffer + offset, copyLen);
                offset += copyLen;
                msg.text[copyLen] = '\0';

                this->buffer.add(std::move(msg));
            }
        }
    }
}

// generate global instance
DebugPrint Log;