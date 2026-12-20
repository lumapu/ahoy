//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <new>
#include "utils/DebugPrint.hpp"
#include "appInterface.h"
#include "utils/Scheduler.hpp"

DebugPrint::DebugPrint(uint32_t baud)
    : Component(Type::DebugPrint)
    , app {nullptr}
    , logLevel {Level::Info}
    , callback {nullptr}
    , functionFilter {static_cast<uint16_t>(Function::Unfiltered)}
    , logPending {false}
    , buffer {} {
    Serial.begin(baud);
    //    while (!Serial)
    //        yield();
}

#if defined(FEATURE_LOG)
void DebugPrint::setup(IApp* app, Callback callback) {
    this->app = app;
    #if defined(FEATURE_WEBSERIAL) || defined(ENABLE_PLUGIN_SYSLOG)
    this->callback = callback;
    #endif
}

uint32_t DebugPrint::loop() {
    if (!this->logPending.exchange(false, std::memory_order_acq_rel))
        return 0;

    auto [buf, lostCnt, overflowCnt] = this->buffer.consume();
    if (!buf.empty()) {
        for (const auto& msg : buf) {
            Serial.println(msg.text);

    #if defined(FEATURE_WEBSERIAL) || defined(ENABLE_PLUGIN_SYSLOG)
            if (nullptr != this->callback)
                (callback)(msg.level, msg.timestamp, msg.function, msg.text);
    #endif

            yield();
        }

        if (lostCnt || overflowCnt)
            warn(DebugPrint::Function::System, "Lost log messages (%d mutex, %d overflow)", lostCnt, overflowCnt);
    }

    return 0;
}

void DebugPrint::setLogLevel(Level level) { this->logLevel = level; }

uint16_t DebugPrint::parseFunctionFilter(JsonArray filterArray) {
    uint16_t filter = static_cast<uint16_t>(Function::None);
    for (const auto& item : filterArray) {
        std::string_view moduleName = item.as<std::string_view>();
        for (const auto& info : this->functionInfo) {
            if (moduleName == info.name) {
                filter |= static_cast<uint16_t>(info.function);
                break;
            }
        }
    }
    return filter;
}

void DebugPrint::setFunctionFilter(uint16_t filterMask) { this->functionFilter.store(filterMask); }

void DebugPrint::setFunctionFilter(JsonArray filterArray) {
    this->functionFilter.store(parseFunctionFilter(filterArray));
}

void DebugPrint::setFunctionFilter(Function filter) { this->functionFilter.store(static_cast<uint16_t>(filter)); }

uint16_t DebugPrint::getFunctionFilterMask() { return this->functionFilter.load(); }

String DebugPrint::levelToString(Level level) {
    switch (level) {
        default:
            [[fallthrough]];
        case Level::Error:
            return "E";
        case Level::Warning:
            return "W";
        case Level::Info:
            return "I";
        case Level::Debug:
            return "D";
        case Level::Verbose:
            return "V";
        case Level::Splitted:
            return "S";
    }
}

const char* DebugPrint::getFunctionStr(Function function) {
    for (const auto& elm : functionInfo) {
        if (elm.function == function)
            return elm.name.data();
    }

    return "n/a";
}

void DebugPrint::moduleList(JsonObject obj, const char* key) const {
    JsonArray arr = obj[key].to<JsonArray>();
    for (const auto& info : this->functionInfo) {
        arr.add(info.name);
    }
}

void DebugPrint::error(Function filter, const char* format, ...) {
    va_list args;
    va_start(args, format);
    addLogMessage(Level::Error, filter, format, args);
    va_end(args);
}

void DebugPrint::warn(Function filter, const char* format, ...) {
    #if (COMP_LOG_LEVEL >= LOG_WARN)
    if (static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Warning)) {
        va_list args;
        va_start(args, format);
        addLogMessage(Level::Warning, filter, format, args);
        va_end(args);
    }
    #endif
}

void DebugPrint::info(Function filter, const char* format, ...) {
    #if (COMP_LOG_LEVEL >= LOG_INFO)
    if (static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Info)) {
        va_list args;
        va_start(args, format);
        addLogMessage(Level::Info, filter, format, args);
        va_end(args);
    }
    #endif
}

void DebugPrint::debug(Function filter, const char* format, ...) {
    #if (COMP_LOG_LEVEL >= LOG_DEBUG)
    if (static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Debug)) {
        va_list args;
        va_start(args, format);
        addLogMessage(Level::Debug, filter, format, args);
        va_end(args);
    }
    #endif
}

void DebugPrint::verbose(Function filter, const char* format, ...) {
    #if (COMP_LOG_LEVEL >= LOG_VERBOSE)
    if (static_cast<uint8_t>(this->logLevel) >= static_cast<uint8_t>(Level::Verbose)) {
        va_list args;
        va_start(args, format);
        addLogMessage(Level::Verbose, filter, format, args);
        va_end(args);
    }
    #endif
}

void DebugPrint::addLogMessage(Level level, Function function, const char* format, va_list args) {
    if (nullptr != this->app) {
        uint16_t currentFilter = static_cast<uint16_t>(this->functionFilter.load());

        if ((Level::Error == level) || ((currentFilter & static_cast<uint16_t>(function)) != 0)) {
            static constexpr size_t LocalMessageSize = 192;
            char localMessage[LocalMessageSize];

            va_list argsCopy;
            va_copy(argsCopy, args);
            int len = vsnprintf(localMessage, sizeof(localMessage), format, argsCopy);
            va_end(argsCopy);

            if (len < 0) // return on failure or empty string
                return;

            size_t totalLen = static_cast<size_t>(len);
            std::unique_ptr<char[]> allocatedMessage;
            const char* fullMessage = localMessage;

            if (totalLen >= sizeof(localMessage)) {
                allocatedMessage.reset(new (std::nothrow) char[totalLen + 1]);
                if (!allocatedMessage)
                    return;

                va_copy(argsCopy, args);
                vsnprintf(allocatedMessage.get(), totalLen + 1, format, argsCopy);
                va_end(argsCopy);
                fullMessage = allocatedMessage.get();
            }

            // send chunked
            size_t offset = 0;
            while (offset < totalLen) {
                size_t chunkLen = std::min<size_t>(LogMsgLength - 1, totalLen - offset);
                LogMessage msg {Timer.getTimestampMs(), (offset == 0) ? level : Level::Splitted, function};

                memcpy(msg.text, fullMessage + offset, chunkLen);
                msg.text[chunkLen] = '\0';

                offset += chunkLen;
                this->buffer.add(std::move(msg));
                this->logPending.store(true, std::memory_order_release);
            }
        }
    }
}

#else
void DebugPrint::setup(IApp* app, Callback callback, uint32_t baud) {}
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
