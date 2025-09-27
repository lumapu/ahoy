//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <algorithm>
#include "Syslog.hpp"

#ifdef ENABLE_SYSLOG

DbgSyslog::DbgSyslog()
    : Component("Syslog")
    , deviceName("Ahoy")
    , syslogServerIP(0, 0, 0, 0)
    , syslogPort(514)
    , connected(false)
{
    this->preventLoopCall = true; // prevent loop call from component control
}

void DbgSyslog::setup(const std::string devName, bool enabled, uint8_t syslogIp[4], uint16_t syslogPort) {
    this->deviceName = devName;
    this->syslogServerIP = IPAddress(syslogIp[0], syslogIp[1], syslogIp[2], syslogIp[3]);
    this->syslogPort = syslogPort;
    this->enabled = enabled;

    xTaskCreatePinnedToCore(
        (TaskFunction_t)worker,
        "Syslog",
        4096,
        this,
        TaskPriority,
        &this->taskHandle,
        TaskCoreNumber
    );
    // xTaskCreate(
    //     (TaskFunction_t)worker,
    //     "Syslog",
    //     4096,
    //     this,
    //     TaskPriority,
    //     &this->taskHandle
    // );
}

void DbgSyslog::worker(DbgSyslog* c) {
    #if defined(SYSLOG_CLIENT_USE_WATCHDOG)
        esp_task_wdt_add(NULL);
    #endif /* defined(SYSLOG_CLIENT_USE_WATCHDOG) */

    for(;;) {
        #if defined(SYSLOG_CLIENT_USE_WATCHDOG)
            esp_task_wdt_reset();
        #endif /* defined(SYSLOG_CLIENT_USE_WATCHDOG) */

        c->loop();

        vTaskDelay(1);
    }
}

void DbgSyslog::loop(void) {
    auto [buf, lostCnt] = this->buffer.consume();

    if (buf.empty()) {
        vTaskDelay(1);
        return;
    }

    for (const auto& msg : buf) {
        // Facility 16 = local0
        log(16, msg.severity, msg.text);
    }

    if(lostCnt != this->lostCnt) {
        this->lostCnt = lostCnt;
//        warn("Lost %u log messages in the buffer", this->lostCnt);
#warning("log to syslog")
    }
}

void DbgSyslog::setNetworkState(bool connected) {
    if (connected && this->enabled) {
        this->connected = udp.begin(this->syslogPort);
    }
    else {
        this->connected = false;
        udp.stop();
    }
}

void DbgSyslog::callback(Level level, uint64_t timestampMs, const char* text) {
    if (!this->connected || !this->enabled) {
        return;
    }

    uint8_t severity = 5;
    switch (level) {
        case Level::Error:
            severity = 3;
            break;
        case Level::Warning:
            severity = 4;
            break;
        case Level::Info:
            severity = 6;
            break;
        case Level::Debug:
            severity = 7;
            break;
        default:
            // Verbose / Notice
            break;
    }

    LogMessage msg;
    msg.severity = severity;
    const char* input = text;
    strncpy(msg.text, input, LogMsgLength - 1);
    msg.text[LogMsgLength - 1] = '\0';

    this->buffer.add(std::move(msg));
}

void DbgSyslog::log(uint8_t facility, uint8_t severity, const char* msg) {
    if (!udp.beginPacket(this->syslogServerIP, this->syslogPort)) {
        return;
    }

    int pri = facility * 8 + severity;
    std::string syslogMsg = "<" + std::to_string(pri) + ">";
    syslogMsg += this->deviceName + ": ";
    syslogMsg += msg;

    udp.write((const uint8_t*)syslogMsg.c_str(), syslogMsg.length());
    udp.endPacket();
}

#endif /* ENABLE_SYSLOG */
