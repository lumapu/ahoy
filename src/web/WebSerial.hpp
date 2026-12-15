//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __WEBSERIAL_HPP__
    #define __WEBSERIAL_HPP__

    #if defined(FEATURE_WEBSERIAL)

        #include <functional>
        #include <atomic>
        #include "core/Component.hpp"
        #include "utils/DebugPrint.hpp"

class WebSerial : public Component {
    public: /*types*/
        using Callback   = std::function<void(const String&)>;
        using LogMessage = DebugPrint::LogMessage;

    private: /*types*/
        static constexpr TickType_t LogTimeout     = DebugPrint::LogTimeout;
        static constexpr uint32_t Timeout          = 50;   // ms
        static constexpr uint32_t MaxBatchDelay    = 250;  // ms
        static constexpr uint32_t HeartBeatTimeout = 1000; // ms
        static constexpr uint16_t JsonBufSize      = 4096;
        static constexpr uint16_t ThesholdSend     = 300;

    public:
        WebSerial(Callback send2Websocket);

        void setup();
        uint32_t loop();
        void add(LogMessage msg);
        void setNetworkState(bool connected);
        void activate();
        void deactivate();

    private:
        SwapBuffer<LogMessage, DebugPrint::LogBufferSize, LogTimeout> buffer;
        std::atomic<uint32_t> lastAddTime;
        std::atomic<bool> requested {false};
        uint32_t lastConsumeTime;
        std::atomic<bool> logPending;
        Callback send2Websocket;
        std::atomic<bool> networkState;
        uint8_t idTimer;
};

    #endif /*FEATURE_WEBSERIAL*/

#endif /*__WEBSERIAL_HPP__*/
