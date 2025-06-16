//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <Arduino.h>
#include <lwip/dns.h>
#include "NtpUpdate.h"

#include "../utils/DebugPrint.hpp"
#include "Network.h"

NtpUpdate::NtpUpdate(OnTimeCB onTimeCB)
    : Component("Ntp")
    , onTimeCB {onTimeCB}
    , timeoutMs {0}
    , ntpIp {IPADDR_NONE}
    , dnsCallbackReady {false}
    , udp {}
    , dnsAddr {nullptr}
    , port {123}
{
}

NtpUpdate::~NtpUpdate() {
    if(nullptr != this->dnsAddr)
        delete[] this->dnsAddr;
}

// if setup is not called the local network NTP on the gateway IP will be used
void NtpUpdate::setup(const char* dnsAddr, uint16_t port) {
    if(nullptr != this->dnsAddr)
        delete[] this->dnsAddr;
    uint8_t len = strlen(dnsAddr);
    this->dnsAddr = new char[len + 1];
    memcpy(this->dnsAddr, dnsAddr, len);

    this->port = port;
}

void NtpUpdate::loop() {
    if(this->dnsCallbackReady) {
        this->dnsCallbackReady = false;
        startNtpUpdate();
    }

    if(this->timeoutMs) {
        if(millis() > this->timeoutMs) {
            this->timeoutMs = 0; // clear timeout
            this->onTimeCB(0); // timeout
        }
    }
}

void NtpUpdate::updateTime(bool isWired) {
    if(this->ntpIp != IPADDR_NONE) {
        startNtpUpdate();
        return;
    }

    this->timeoutMs = millis() + 30000; // 30s

    ip_addr_t ipaddr;
    this->ntpIp = WiFi.gatewayIP();
    #if defined(ETHERNET)
    if(isWired)
        this->ntpIp = ETH.gatewayIP();
    #endif

    if(nullptr == this->dnsAddr)
        return;

    // dns_gethostbyname runs asynchronous and sets the member ntpIp which is then checked on
    // next call of updateTime
    err_t err = dns_gethostbyname(this->dnsAddr, &ipaddr, dnsCallback, this);

    if (err == ERR_OK) {
        #if defined(ESP32)
        this->ntpIp = ipaddr.u_addr.ip4.addr;
        #else
        this->ntpIp = ipaddr.addr;
        #endif
        startNtpUpdate();
    }
}

void NtpUpdate::dnsCallback(const char *name, const ip_addr_t *ipaddr, void *pClass) {
    NtpUpdate *obj = static_cast<NtpUpdate*>(pClass);
    if (ipaddr) {
        #if defined(ESP32)
        obj->ntpIp = ipaddr->u_addr.ip4.addr;
        #else
        obj->ntpIp = ipaddr->addr;
        #endif
    }
    obj->dnsCallbackReady = true;
}

void NtpUpdate::startNtpUpdate() {
    Log.info("get time from: %s", this->ntpIp.toString().c_str());
    if (!this->udp.connected()) {
        if (!this->udp.connect(this->ntpIp, this->port)) {
            this->onTimeCB(0);
            return;
        }
    }

    this->udp.onPacket([this](AsyncUDPPacket packet) {
        this->handleNTPPacket(packet);
    });
    sendNTPpacket();

    // reset to start with DNS lookup next time again
    this->ntpIp = IPADDR_NONE;
}

void NtpUpdate::sendNTPpacket(void) {
    uint8_t buf[NtpPacketSize];
    memset(buf, 0, NtpPacketSize);

    buf[0] = 0b11100011; // LI, Version, Mode
    buf[1] = 0;          // Stratum
    buf[2] = 6;          // Max Interval between messages in seconds
    buf[3] = 0xEC;       // Clock Precision

    this->udp.write(buf, NtpPacketSize);
}

void NtpUpdate::handleNTPPacket(AsyncUDPPacket packet) {
    char buf[80];

    memcpy(buf, packet.data(), sizeof(buf));

    unsigned long highWord = word(buf[40], buf[41]);
    unsigned long lowWord = word(buf[42], buf[43]);

    // combine the four bytes (two words) into a long integer
    // this is NTP time (seconds since Jan 1 1900):
    unsigned long secsSince1900 = highWord << 16 | lowWord;

    this->udp.close();
    this->timeoutMs = 0; // clear timeout
    this->onTimeCB(secsSince1900 - 2208988800UL);
}