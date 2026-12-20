//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __ITCPCONNECTION_HPP__
    #define __ITCPCONNECTION_HPP__

    #include <functional>
    #include <cstdint>
    #include <cstdlib>

// Abstraction over AsyncClient — injectable for integration tests.
class ITcpConnection {
    public:
        using DataCallback       = std::function<void(const uint8_t*, size_t)>;
        using ConnectCallback    = std::function<void()>;
        using ErrorCallback      = std::function<void(int8_t)>;
        using DisconnectCallback = std::function<void()>;

        virtual ~ITcpConnection() = default;

        virtual void onData(DataCallback cb)             = 0;
        virtual void onConnect(ConnectCallback cb)       = 0;
        virtual void onError(ErrorCallback cb)           = 0;
        virtual void onDisconnect(DisconnectCallback cb) = 0;

        virtual bool connect(uint32_t ip, uint16_t port) = 0;
        virtual void close()                             = 0;
        // Ends the connection with RST, no TIME_WAIT on our side. Default: close().
        virtual void abort() { close(); }
        virtual void write(const char* data) = 0;
        virtual void ack(size_t len)         = 0;
        virtual void ackLater()              = 0;
        virtual void unregisterCallbacks()   = 0;
};

#endif /*__ITCPCONNECTION_HPP__*/
