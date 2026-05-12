//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------


#include "DebugPrint.hpp"
#include "../appInterface.h"
#include "Scheduler.hpp"

DebugPrint::DebugPrint(uint32_t baud)
    : Component (Type::DebugPrint)
    , app {nullptr}
    , logLevel {Level::Info}
    , callback {nullptr}
    , functionFilter {Function::Unfiltered}
    , lostCnt {0}
    , buffer {}
{
    Serial.begin(baud);
    while (!Serial)
        yield();
}

#if defined (FEATURE_LOG)
void DebugPrint::setup(IApp *app, Callback callback) {
    this->app = app;
    #if defined(FEATURE_WEBSERIAL) || defined(ENABLE_SYSLOG)
    this->callback = callback;
    #endif
}

void DebugPrint::loop() {
    auto [buf, lostCnt] = this->buffer.consume();
    if(!buf.empty()) {
        for (const auto& msg : buf) {
            Serial.println(msg.text);

            #if defined (FEATURE_WEBSERIAL) || defined(ENABLE_SYSLOG)
            if(nullptr != this->callback)
                (callback)(msg.level, msg.timestamp, msg.text);
            #endif

            yield();
        }

        if(lostCnt != this->lostCnt) {
            this->lostCnt = lostCnt;
            warn(DebugPrint::Function::System, "Lost %u log messages in the buffer", this->lostCnt);
        }
    }
}

void DebugPrint::setLogLevel(Level level) {
    this->logLevel = level;
}

void DebugPrint::setFunctionFilter(JsonArray filterArray) {
    Function filter = Function::None;
    for (const auto& item : filterArray) {
        std::string moduleName = item.as<std::string>();
        for (const auto& info : this->functionInfo) {
            if (moduleName == info.name) {
                filter = static_cast<Function>(static_cast<uint16_t>(filter) | static_cast<uint16_t>(info.function));
                break;
            }
        }
    }
    this->functionFilter.store(filter);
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

void DebugPrint::moduleList(JsonObject obj) const {
    JsonArray arr = obj.createNestedArray("modules");
    for (const auto& info : this->functionInfo) {
        arr.add(info.name);
    }
}

// void DebugPrint::error(const char* format, ...) {
//     va_list args;
//     va_start(args, format);
//     addLogMessage(Level::Error, Function::Unfiltered, format, args);
//     va_end(args);
// }

void DebugPrint::error(Function filter, const char* format, ...) {
    va_list args;
    va_start(args, format);
    addLogMessage(Level::Error, filter, format, args);
    va_end(args);
}

// void DebugPrint::warn(const char* format, ...) {
//     #if (COMP_LOG_LEVEL >= LOG_WARN)
//     if(static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Warning)) {
//         va_list args;
//         va_start(args, format);
//         addLogMessage(Level::Warning, Function::Unfiltered, format, args);
//         va_end(args);
//     }
//     #endif
// }

void DebugPrint::warn(Function filter, const char* format, ...) {
    #if (COMP_LOG_LEVEL >= LOG_WARN)
    if(static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Warning)) {
        va_list args;
        va_start(args, format);
        addLogMessage(Level::Warning, filter, format, args);
        va_end(args);
    }
    #endif
}

// void DebugPrint::info(const char* format, ...) {
//     #if (COMP_LOG_LEVEL >= LOG_INFO)
//     if(static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Info)) {
//         va_list args;
//         va_start(args, format);
//         addLogMessage(Level::Info, Function::Unfiltered, format, args);
//         va_end(args);
//     }
//     #endif
// }

void DebugPrint::info(Function filter, const char* format, ...) {
    #if (COMP_LOG_LEVEL >= LOG_INFO)
    if(static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Info)) {
        va_list args;
        va_start(args, format);
        addLogMessage(Level::Info, filter, format, args);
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
            || ((static_cast<uint16_t>(currentFilter) & static_cast<uint16_t>(filter)) == static_cast<uint16_t>(filter)))
        {
            va_list argsCopy;
            va_copy(argsCopy, args);

            // get length of the formatted string
            int len = vsnprintf(nullptr, 0, format, argsCopy);
            va_end(argsCopy);

            if (len <= 0) return; // return on error

            std::unique_ptr<char[]> fullMessage(new char[len + 1]);

            va_copy(argsCopy, args);
            vsnprintf(fullMessage.get(), len + 1, format, argsCopy);
            va_end(argsCopy);

            // send chunked
            size_t offset = 0;
            while (offset < static_cast<size_t>(len)) {
                size_t chunkLen = std::min<size_t>(LogMsgLength - 1, len - offset);
                LogMessage msg{Timer.getTimestampMs(), (offset == 0) ? level : Level::Splitted};

                memcpy(msg.text, fullMessage.get() + offset, chunkLen);
                msg.text[chunkLen] = '\0';

                offset += chunkLen;
                this->buffer.add(std::move(msg));
            }
        }
    }
}
#else
void DebugPrint::setup(IApp *app, Callback callback, uint32_t baud) { }
void DebugPrint::loop() {}

void DebugPrint::setLogLevel(Level level) {}
void DebugPrint::setFunctionFilter(Function filter) {}
String DebugPrint::levelToString(Level level) { return "na"; }

void DebugPrint::error(const char* format, ...) {}
void DebugPrint::warn(const char* format, ...) {}
void DebugPrint::info(const char* format, ...) {}
void DebugPrint::debug(Function filter, const char* format, ...) {}
void DebugPrint::verbose(Function filter, const char* format, ...) {}

void DebugPrint::addLogMessage(Level level, Function filter, const char* format, va_list args) {}
#endif /* FEATURE_LOG */

// generate global instance
DebugPrint Log;