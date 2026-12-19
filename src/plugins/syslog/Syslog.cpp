//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifdef ENABLE_PLUGIN_SYSLOG

    #include <cassert>
    #include <algorithm>
    #include <cerrno>
    #include "plugins/syslog/Syslog.h"
    #include <lwip/ip4.h>

DbgSyslog::DbgSyslog()
    : Component(Type::Syslog)
    , enabled(false)
    , deviceName("Ahoy")
    , syslogServerIP(0, 0, 0, 0)
    , syslogPort(514)
    , networkConnected(false)
    , socketReady(false)
    , bindingMode(BindingMode::Any)
    , udpMutex(xSemaphoreCreateMutex())
    #if defined(ENABLE_PLUGIN_SYSLOG_DIAGNOSTICS)
    , sendAttempts(0)
    , sendMutexTimeouts(0)
    , sendNoNetworkSkips(0)
    , sendNoSocketSkips(0)
    , sendBeginFailures(0)
    , sendWriteFailures(0)
    , sendEndFailures(0)
    , sendOk(0)
    , callbackDrops(0)
    , lastSendErrno(0)
    , routeWgSends(0)
    , routeNonWgSends(0)
    , routeNoRouteSends(0)
    , lastRouteIfCode(0)
    #endif
    , taskHandle(nullptr)
    , lostCnt(0) {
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

    this->enabled        = enabled;
    this->deviceName     = devName;
    this->syslogServerIP = IPAddress(syslogIp[0], syslogIp[1], syslogIp[2], syslogIp[3]);
    this->syslogPort     = syslogPort;
    this->socketReady    = false;
    this->bindingMode    = BindingMode::Any;

    if (!this->enabled) {
        this->buffer.release();
        return;
    }

    this->buffer.allocate();

    TaskHandle_t handle = nullptr;
    xTaskCreatePinnedToCore((TaskFunction_t)worker, "Syslog", 4096, this, TaskPriority, &handle, TaskCoreNumber);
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

uint32_t DbgSyslog::loop(void) {
    auto [buf, lostCnt, overflowCnt] = this->buffer.consume();

    if (!buf.empty()) {
        for (const auto& msg : buf) {
            sendLog(FACILITY_LOCAL0, msg.severity, msg.appName, msg.text);
        }
    }

    if (lostCnt || overflowCnt) {
        this->lostCnt = lostCnt;
        char appName[LogAppNameLength];
        snprintf(appName, sizeof(appName), "Syslog");
        char text[64];
        snprintf(text, sizeof(text), "lostCnt: %lu, overflow %lu", static_cast<unsigned long>(lostCnt),
                 static_cast<unsigned long>(overflowCnt));
        this->sendLog(FACILITY_LOCAL0, PRIORITY_WARNING, appName, text);
    }

    return 0;
}

void DbgSyslog::setNetworkState(bool connected) {
    xSemaphoreTake(udpMutex, portMAX_DELAY);

    if (!connected) {
        udp.stop();
        socketReady = false;
        bindingMode = BindingMode::Any;
    } else if (!socketReady) {
        socketReady = openSocketForCurrentRoute();
    }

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

    if (!this->buffer.add(std::move(msg))) {
    #if defined(ENABLE_PLUGIN_SYSLOG_DIAGNOSTICS)
        this->callbackDrops++;
    #endif
    }
}

void DbgSyslog::getInfos(JsonObject obj) const {
    struct netif* selectedNetif = nullptr;
    bool bindWg                 = shouldBindWireGuard(selectedNetif);

    obj["network_connected"] = this->networkConnected;
    obj["server_ip"]         = this->syslogServerIP.toString();
    obj["server_port"]       = this->syslogPort;
    obj["enabled"]           = this->enabled;
    obj["socket_ready"]      = this->socketReady;
    obj["binding_mode"]      = (this->bindingMode == BindingMode::WireGuard) ? "wg" : "any";
    obj["route_mode"]        = bindWg ? "wg" : "any";
    if (selectedNetif != nullptr) {
        obj["route_if"] = String(selectedNetif->name[0]) + String(selectedNetif->name[1]) + String(selectedNetif->num);
    } else {
        obj["route_if"] = "none";
    }
    #if defined(ENABLE_PLUGIN_SYSLOG_DIAGNOSTICS)
    obj["attempts"]             = this->sendAttempts.load();
    obj["mutex_timeouts"]       = this->sendMutexTimeouts.load();
    obj["no_network_skips"]     = this->sendNoNetworkSkips.load();
    obj["no_socket_skips"]      = this->sendNoSocketSkips.load();
    obj["begin_failures"]       = this->sendBeginFailures.load();
    obj["write_failures"]       = this->sendWriteFailures.load();
    obj["end_failures"]         = this->sendEndFailures.load();
    obj["ok"]                   = this->sendOk.load();
    obj["callback_drops"]       = this->callbackDrops.load();
    obj["last_errno"]           = this->lastSendErrno.load();
    obj["route_wg_sends"]       = this->routeWgSends.load();
    obj["route_non_wg_sends"]   = this->routeNonWgSends.load();
    obj["route_no_route_sends"] = this->routeNoRouteSends.load();

    uint32_t routeCode = this->lastRouteIfCode.load();
    if (routeCode == 0) {
        obj["last_route_if"] = "none";
    } else {
        char ifName[4];
        ifName[0]            = static_cast<char>((routeCode >> 24) & 0xFF);
        ifName[1]            = static_cast<char>((routeCode >> 16) & 0xFF);
        ifName[2]            = static_cast<char>((routeCode >> 8) & 0xFF);
        ifName[3]            = '\0';
        obj["last_route_if"] = ifName;
    }
    #endif
}

bool DbgSyslog::sendLog(uint8_t facility, uint8_t severity, const char* appName, const char* text) {
    #if defined(ENABLE_PLUGIN_SYSLOG_DIAGNOSTICS)
    this->sendAttempts++;
    #endif

    if (xSemaphoreTake(udpMutex, pdMS_TO_TICKS(100)) != pdTRUE) {
    #if defined(ENABLE_PLUGIN_SYSLOG_DIAGNOSTICS)
        this->sendMutexTimeouts++;
    #endif
        return false;
    }

    #if defined(ENABLE_PLUGIN_SYSLOG_DIAGNOSTICS)
    struct netif* selectedRouteNetif = nullptr;
    bool routeViaWg                  = shouldBindWireGuard(selectedRouteNetif);
    if (selectedRouteNetif == nullptr) {
        this->routeNoRouteSends++;
        this->lastRouteIfCode = 0;
    } else {
        uint32_t ifCode       = (static_cast<uint32_t>(selectedRouteNetif->name[0]) << 24) |
                                (static_cast<uint32_t>(selectedRouteNetif->name[1]) << 16) |
                                (static_cast<uint32_t>(selectedRouteNetif->num) << 8);
        this->lastRouteIfCode = ifCode;
        if (routeViaWg) {
            this->routeWgSends++;
        } else {
            this->routeNonWgSends++;
        }
    }
    #endif

    if (!this->networkConnected) {
    #if defined(ENABLE_PLUGIN_SYSLOG_DIAGNOSTICS)
        this->sendNoNetworkSkips++;
    #endif
        xSemaphoreGive(udpMutex);
        return false;
    }

    if (!openSocketForCurrentRoute()) {
    #if defined(ENABLE_PLUGIN_SYSLOG_DIAGNOSTICS)
        this->sendNoSocketSkips++;
        this->sendBeginFailures++;
        this->lastSendErrno = errno;
    #endif
        xSemaphoreGive(udpMutex);
        return false;
    }

    if (!udp.beginPacket(this->syslogServerIP, this->syslogPort)) {
    #if defined(ENABLE_PLUGIN_SYSLOG_DIAGNOSTICS)
        this->sendBeginFailures++;
        this->lastSendErrno = errno;
    #endif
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
    syslogMsg = "<" + std::to_string(priority) + ">1";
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

    size_t written = udp.write((const uint8_t*)syslogMsg.c_str(), syslogMsg.length());
    if (written != syslogMsg.length()) {
    #if defined(ENABLE_PLUGIN_SYSLOG_DIAGNOSTICS)
        this->sendWriteFailures++;
        this->lastSendErrno = errno;
    #endif
        xSemaphoreGive(udpMutex);
        return false;
    }

    bool ok = udp.endPacket() == 1;
    if (ok) {
    #if defined(ENABLE_PLUGIN_SYSLOG_DIAGNOSTICS)
        this->sendOk++;
        this->lastSendErrno = 0;
    #endif
    } else {
    #if defined(ENABLE_PLUGIN_SYSLOG_DIAGNOSTICS)
        this->sendEndFailures++;
        this->lastSendErrno = errno;
    #endif
    }

    xSemaphoreGive(udpMutex);
    return ok;
}

bool DbgSyslog::openSocketForCurrentRoute() {
    struct netif* selectedNetif = nullptr;
    bool bindWg                 = shouldBindWireGuard(selectedNetif);
    BindingMode requiredMode    = bindWg ? BindingMode::WireGuard : BindingMode::Any;

    if (this->socketReady && (this->bindingMode == requiredMode)) {
        return true;
    }

    udp.stop();
    this->socketReady = false;

    if (requiredMode == BindingMode::WireGuard) {
        IPAddress wgIp;
        if (!findWireGuardTunnelIp(wgIp)) {
            this->bindingMode = BindingMode::Any;
            return false;
        }

        this->socketReady = udp.begin(wgIp, 0);
        if (this->socketReady) {
            this->bindingMode = BindingMode::WireGuard;
            return true;
        }

        this->bindingMode = BindingMode::Any;
        return false;
    }

    this->socketReady = udp.begin(0);
    this->bindingMode = BindingMode::Any;
    return this->socketReady;
}

bool DbgSyslog::shouldBindWireGuard(struct netif*& selectedRouteNetif) const {
    selectedRouteNetif = nullptr;

    ip4_addr_t dest4;
    IP4_ADDR(&dest4, this->syslogServerIP[0], this->syslogServerIP[1], this->syslogServerIP[2],
             this->syslogServerIP[3]);
    selectedRouteNetif = ip4_route(&dest4);
    if (selectedRouteNetif == nullptr) {
        return false;
    }

    return (selectedRouteNetif->name[0] == 'w' && selectedRouteNetif->name[1] == 'r');
}

bool DbgSyslog::findWireGuardTunnelIp(IPAddress& wgIp) const {
    for (struct netif* n = netif_list; n != nullptr; n = n->next) {
        if (!(n->name[0] == 'w' && n->name[1] == 'g')) {
            continue;
        }

        const ip4_addr_t* ip4 = ip_2_ip4(&n->ip_addr);
        if (ip4 == nullptr || ip4_addr_isany(ip4)) {
            continue;
        }

        wgIp = IPAddress(ip4_addr1(ip4), ip4_addr2(ip4), ip4_addr3(ip4), ip4_addr4(ip4));
        return true;
    }

    return false;
}

#endif /*ENABLE_PLUGIN_SYSLOG*/
