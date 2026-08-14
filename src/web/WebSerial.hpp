//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __WEBSERIAL_H__
#define __WEBSERIAL_H__

#pragma once


#if defined (FEATURE_WEBSERIAL)

#include <functional>
#include <atomic>
#include "../core/Component.hpp"
#include "../utils/DebugPrint.hpp"

class WebSerial : public Component {
    public: /*types*/
        using Callback = std::function<void(String)>;
        using LogMessage = DebugPrint::LogMessage;

    private: /*types*/
        static constexpr TickType_t LogTimeout = DebugPrint::LogTimeout;
        static constexpr uint32_t Timeout = 50; // ms
        static constexpr uint32_t HeartBeatTimeout = 1000; // ms
        static constexpr uint16_t JsonBufSize = 4096;
        static constexpr uint16_t ThesholdSend = 300;

    public:
        WebSerial(Callback send2Websocket);

        void setup();
        void loop();
        void add(LogMessage msg);
        void setNetworkState(bool connected);

    private:
        SwapBuffer<LogMessage, DebugPrint::LogBufferSize, LogTimeout> buffer;
        uint32_t lastAddTime;
        uint32_t lastConsumeTime;
        std::atomic<bool> logPending;
        Callback send2Websocket;
        bool networkState;
};

#endif

#endif /* __WEBSERIAL_H__ */
