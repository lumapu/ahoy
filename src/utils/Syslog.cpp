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
}

void DbgSyslog::setNetworkState(bool connected) {
    if (connected && this->enabled)
        this->connected = udp.begin(syslogPort);
    else {
        this->connected = false;
        udp.stop();
    }
}

void DbgSyslog::callback(Level level, uint64_t timestampMs, const char* msg) {
    if(!this->connected || !this->enabled)
        return;

    uint8_t severity = 5;
    switch (level) {
        case Level::Error: severity = 3; break;
        case Level::Warning: severity = 4; break;
        case Level::Info: severity = 6; break;
        case Level::Debug: severity = 7; break;
        default: break; // Verbose / Notice
    }

    // Facility 16 = local0
    log(16, severity, msg);

}

void DbgSyslog::log(uint8_t facility, uint8_t severity, const char* msg) {
    if (!udp.beginPacket(syslogServerIP, syslogPort))
        return;

    int pri = facility * 8 + severity;
    std::string syslogMsg = "<" + std::to_string(pri) + ">";
    syslogMsg += this->deviceName + ": ";
    syslogMsg += msg;

    udp.write((const uint8_t*)syslogMsg.c_str(), syslogMsg.length());
    udp.endPacket();
}

#endif
