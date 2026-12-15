//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __NTPUPDATE_HPP__
    #define __NTPUPDATE_HPP__

    #if defined(ESP32)
        #include <AsyncUDP.h>
    #else
        #include <ESPAsyncUDP.h>
    #endif

    #include "core/Component.hpp"

    #if defined(ETHERNET)
        #include <ETH.h>
    #endif
class NtpUpdate : public Component {
    public: /*types*/
        typedef std::function<void(uint32_t utcTimestamp)> OnTimeCB;
        constexpr static uint8_t NtpPacketSize = 48;

    public:
        NtpUpdate(OnTimeCB onTimeCB);
        virtual ~NtpUpdate() = default;

        void setup(const std::string dnsAddr, uint16_t port);
        uint32_t loop();

        void updateTime(bool isWired);

        static void dnsCallback(const char* name, const ip_addr_t* ipaddr, void* pClass);

    private:
        void startNtpUpdate();
        void sendNTPpacket(void);
        void handleNTPPacket(AsyncUDPPacket packet);

    private:
        OnTimeCB onTimeCB;
        uint32_t timeoutMs;
        IPAddress ntpIp;
        bool dnsCallbackReady;
        AsyncUDP udp;
        std::string dnsAddr;
        uint16_t port;
};

#endif /*__NTPUPDATE_HPP__*/
