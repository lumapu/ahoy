//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __NTP_UPDATE_H__
#define __NTP_UPDATE_H__

#if defined(ESP32)
#include <AsyncUDP.h>
#else
#include "ESPAsyncUDP.h"
#endif

#if defined(ETHERNET)
#include <ETH.h>
#endif
class NtpUpdate {
    public: /*types*/
        typedef std::function<void(uint32_t utcTimestamp)> OnTimeCB;
        constexpr static uint8_t NtpPacketSize = 48;

    public:
        NtpUpdate(OnTimeCB onTimeCB);
        ~NtpUpdate();

        void setup(const char* dnsAddr, uint16_t port);
        void tickSecond();

        void updateTime(bool isWired);

        static void dnsCallback(const char *name, const ip_addr_t *ipaddr, void *pClass);

    private:
        void startNtpUpdate();
        void sendNTPpacket(void);
        void handleNTPPacket(AsyncUDPPacket packet);

    private:
        OnTimeCB onTimeCB;
        uint8_t timeoutSec;
        IPAddress ntpIp;
        bool dnsCallbackReady;
        AsyncUDP udp;
        char* dnsAddr;
        uint16_t port;
};

#endif /*__NTP_UPDATE_H__*/