//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <algorithm>
#include "Syslog.hpp"

#ifdef ENABLE_SYSLOG

DbgSyslog::DbgSyslog()
    : Component(Type::Syslog)
    , deviceName("Ahoy")
    , syslogServerIP(0, 0, 0, 0)
    , syslogPort(514)
    , networkConnected(false)
    , taskHandle (nullptr)
    , lostCnt(0)
{
    this->preventLoopCall = true; // prevent loop call from component control
}

void DbgSyslog::setup(const std::string devName, bool enabled, uint8_t syslogIp[4], uint16_t syslogPort) {
    this->enabled = enabled;

    if(this->taskHandle != nullptr) {
        if(!enabled) {
            // clear buffer
            this->buffer.consume(); //auto [buf, lostCnt] =
        } else {
            // end old task
            vTaskDelete(this->taskHandle);
        }
    }

    this->deviceName = devName;
    this->syslogServerIP = IPAddress(syslogIp[0], syslogIp[1], syslogIp[2], syslogIp[3]);
    this->syslogPort = syslogPort;

    xTaskCreatePinnedToCore(
        (TaskFunction_t)worker,
        "Syslog",
        4096,
        this,
        TaskPriority,
        &this->taskHandle,
        TaskCoreNumber
    );
}

void DbgSyslog::worker(DbgSyslog* self) {
    #if defined(SYSLOG_CLIENT_USE_WATCHDOG)
        esp_task_wdt_add(NULL);
    #endif /* defined(SYSLOG_CLIENT_USE_WATCHDOG) */

    while(self->enabled) {
        #if defined(SYSLOG_CLIENT_USE_WATCHDOG)
            esp_task_wdt_reset();
        #endif /* defined(SYSLOG_CLIENT_USE_WATCHDOG) */

        self->loop();

        vTaskDelay(1);
    }

    self->taskHandle = nullptr;
    vTaskDelete(nullptr);
}

void DbgSyslog::loop(void) {
    auto [buf, lostCnt, overflowCnt] = this->buffer.consume();

    if(!this->networkConnected)
        return;

    if (buf.empty()) {
        vTaskDelay(1);
        return;
    }

    for (const auto& msg : buf) {
        // Facility 16 = local0
        log(16, msg.severity, msg.text);
    }

    if(lostCnt || overflowCnt) {
        this->lostCnt = lostCnt;
        char warn[20];
        snprintf(warn, 50, "lostCnt: %d, overflow %d", lostCnt, overflowCnt);
        callback(Level::Warning, 0, Function::System, warn);
    }
}

void DbgSyslog::setNetworkState(bool connected) {
    if (connected && this->enabled)
        this->networkConnected = udp.begin(this->syslogPort);
    else {
        this->networkConnected = false;
        udp.stop();
    }
}

void DbgSyslog::callback(const Level& level, const uint64_t& timestampMs, const Function& function, const char* text) {
    if (!this->networkConnected || !this->enabled) {
        return;
    }

    uint8_t severity = 7;
    switch (level) {
        case Level::Error:
            severity = 3;
            break;
        case Level::Warning:
            severity = 4;
            break;
        case Level::Info:
            severity = 5;
            break;
        case Level::Debug:
            severity = 6;
            break;
        default:
            // Verbose / Notice
            break;
    }
    LogMessage msg;
    msg.severity = severity;
    size_t len = std::min(strlen(text), LogMsgLength - 1);
    strncpy(msg.text, text, len);
    msg.text[len] = '\0';

    this->buffer.add(std::move(msg));
}

void DbgSyslog::log(uint8_t facility, uint8_t severity, const char* msg) {
    if (!udp.beginPacket(this->syslogServerIP, this->syslogPort))
        return;

    int pri = facility * 8 + severity;

    time_t now = time(nullptr);
    struct tm tm;
    gmtime_r(&now, &tm);

    char timestamp[64];
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%dT%H:%M:%SZ", &tm);

    #warning AppName muss Function aus Log sein (kommt bereits in callback an)
    String AppName = "";
    const char* colon = strchr(msg, ':');
    if (colon != nullptr) {
        AppName = String(msg).substring(0, colon - msg);
    }

    std::string syslogMsg;

    // PRI + VERSION (RFC5424 version=1)
    syslogMsg  = "<" + std::to_string(pri) + ">1";
    syslogMsg += " ";

    // TIMESTAMP
    syslogMsg += timestamp;
    syslogMsg += " ";

    // HOSTNAME
    syslogMsg += this->deviceName;
    syslogMsg += " ";

    // APP-NAME
    syslogMsg += AppName.c_str();
    syslogMsg += " ";

    // PROCID
    syslogMsg += String(severity).c_str();
    syslogMsg += " ";

    // MSGID
    syslogMsg += "0";
    syslogMsg += " ";

    // STRUCTURED DATA
    syslogMsg += "- ";

    // MESSAGE
    syslogMsg += msg;

    udp.write((const uint8_t*)syslogMsg.c_str(), syslogMsg.length());
    udp.endPacket();
}

#endif /* ENABLE_SYSLOG */
