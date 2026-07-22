//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <cassert>
#include <algorithm>
#include "Syslog.h"

#ifdef ENABLE_PLUGIN_SYSLOG

DbgSyslog::DbgSyslog()
    : Component(Type::Syslog)
    , enabled(false)
    , deviceName("Ahoy")
    , syslogServerIP(0, 0, 0, 0)
    , syslogPort(514)
    , networkConnected(false)
    , udpMutex(xSemaphoreCreateMutex())
    , taskHandle(nullptr)
    , lostCnt(0)
{
    assert(udpMutex != nullptr && "Failed to create udpMutex");
    this->preventLoopCall = true; // prevent loop call from component control
}

DbgSyslog::~DbgSyslog() {
    this->enabled = false;

    while (this->taskHandle != nullptr) {
        vTaskDelay(1);
    }

    if (this->networkConnected) {
        udp.stop();
    }

    vSemaphoreDelete(udpMutex);
}

void DbgSyslog::setup(const std::string devName, bool enabled, uint8_t syslogIp[4], uint16_t syslogPort) {
    if (this->taskHandle != nullptr) {
        this->enabled = false;
        while (this->taskHandle != nullptr) {
            vTaskDelay(1);
        }
    }

    if (this->networkConnected)
        udp.stop();

    this->buffer.consume();

    this->enabled = enabled;
    this->deviceName = devName;
    this->syslogServerIP = IPAddress(syslogIp[0], syslogIp[1], syslogIp[2], syslogIp[3]);
    this->syslogPort = syslogPort;

    if (!this->enabled)
        return;

    TaskHandle_t handle = nullptr;
    xTaskCreatePinnedToCore(
        (TaskFunction_t)worker,
        "Syslog",
        4096,
        this,
        TaskPriority,
        &handle,
        TaskCoreNumber
    );
    this->taskHandle = handle;
}

void DbgSyslog::worker(void* pvParameters) {
    DbgSyslog* self = static_cast<DbgSyslog*>(pvParameters);

    #if defined(SYSLOG_CLIENT_USE_WATCHDOG)
        esp_task_wdt_add(NULL);
    #endif /*defined(SYSLOG_CLIENT_USE_WATCHDOG)*/

    while (self->enabled) {
        #if defined(SYSLOG_CLIENT_USE_WATCHDOG)
            esp_task_wdt_reset();
        #endif /*defined(SYSLOG_CLIENT_USE_WATCHDOG)*/

        self->loop();

        vTaskDelay(1);
    }

    self->taskHandle = nullptr;
    vTaskDelete(nullptr);
}

void DbgSyslog::loop(void) {
    auto [buf, lostCnt, overflowCnt] = this->buffer.consume();

    if (!buf.empty()) {
        for (const auto& msg : buf) {
            sendLog(FACILITY_LOCAL0, msg.severity, msg.appName, msg.text);
        }
    }

    if(lostCnt || overflowCnt) {
        this->lostCnt = lostCnt;
        char appName[LogAppNameLength];
        snprintf(appName, sizeof(appName), "Syslog");
        char text[64];
        snprintf(text, sizeof(text), "lostCnt: %lu, overflow %lu", static_cast<unsigned long>(lostCnt), static_cast<unsigned long>(overflowCnt));
        this->sendLog(FACILITY_LOCAL0, PRIORITY_WARNING, appName, text);
    }
}

void DbgSyslog::setNetworkState(bool connected) {
    xSemaphoreTake(udpMutex, portMAX_DELAY);

    if (!connected)
        udp.stop();

    this->networkConnected = connected;

    xSemaphoreGive(udpMutex);
}

void DbgSyslog::callback(const Level& level, const uint64_t& timestampMs, const Function& function, const char* text) {
    if (!this->enabled)
        return;

    uint8_t severity = PRIORITY_DEBUG;
    switch (level) {
        case Level::Error:
            severity = PRIORITY_ERROR;
            break;
        case Level::Warning:
            severity = PRIORITY_WARNING;
            break;
        case Level::Info:
            severity = PRIORITY_NOTICE;
            break;
        case Level::Debug:
            severity = PRIORITY_INFO;
            break;
        default:
            // Verbose
            break;
    }

    LogMessage msg;

    msg.severity = severity;

    // if (function == Function::None) {
    //     strncpy(msg.appName, "-", LogAppNameLength - 1);
    //     msg.appName[LogAppNameLength - 1] = '\0';
    // } else {
        snprintf(msg.appName, LogAppNameLength, "0x%04X", static_cast<uint16_t>(function));
    // }

    size_t lenText = std::min(strlen(text), LogMsgLength - 1);
    strncpy(msg.text, text, lenText);
    msg.text[lenText] = '\0';

    this->buffer.add(std::move(msg));
}

bool DbgSyslog::sendLog(uint8_t facility, uint8_t severity, const char* appName, const char* text) {
    if (xSemaphoreTake(udpMutex, pdMS_TO_TICKS(100)) != pdTRUE)
        return false;

    if (!this->networkConnected) {
        xSemaphoreGive(udpMutex);
        return false;
    }

    if (!udp.beginPacket(this->syslogServerIP, this->syslogPort)) {
        xSemaphoreGive(udpMutex);
        return false;
    }

    int priority = facility * 8 + severity;

    time_t now = time(nullptr);
    struct tm tm;
    gmtime_r(&now, &tm);

    char timestamp[64];
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%dT%H:%M:%SZ", &tm);

    std::string syslogMsg;

    // PRIORITY + VERSION (RFC5424 version=1)
    syslogMsg  = "<" + std::to_string(priority) + ">1";
    syslogMsg += " ";

    // TIMESTAMP
    syslogMsg += timestamp;
    syslogMsg += " ";

    // HOSTNAME
    syslogMsg += this->deviceName;
    syslogMsg += " ";

    // APP-NAME
    syslogMsg += appName;
    syslogMsg += " ";

    // PROCID
    syslogMsg += String(severity).c_str();
    syslogMsg += " ";

    // MSGID
    syslogMsg += "-";
    syslogMsg += " ";

    // STRUCTURED DATA
    syslogMsg += "- ";

    // MESSAGE
    syslogMsg += text;

    udp.write((const uint8_t*)syslogMsg.c_str(), syslogMsg.length());
    bool ok = udp.endPacket() == 1;

    xSemaphoreGive(udpMutex);
    return ok;
}

#endif /*ENABLE_PLUGIN_SYSLOG*/
