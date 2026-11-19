//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __ASYNCTCPCONNECTION_HPP__
    #define __ASYNCTCPCONNECTION_HPP__

    #include <AsyncTCP.h>
    #include "utils/HttpClient/platform/ITcpConnection.hpp"

    // AsyncTCP 3.6.1 keeps the callback implementation alive for dequeued events.
    #if !defined(ASYNCTCP_VERSION_NUM) || ASYNCTCP_VERSION_NUM < ASYNCTCP_VERSION_VAL(3, 6, 1)
        #error "HttpClientQueue requires AsyncTCP 3.6.1 or later for safe connection teardown"
    #endif

class AsyncTcpConnection : public ITcpConnection {
    public:
        explicit AsyncTcpConnection(AsyncClient* client)
            : mClient(client) {}

        ~AsyncTcpConnection() { delete mClient; }

        AsyncTcpConnection(const AsyncTcpConnection&)            = delete;
        AsyncTcpConnection& operator=(const AsyncTcpConnection&) = delete;

        void onData(DataCallback cb) override {
            mClient->onData([cb = std::move(cb)](void*, AsyncClient*, void* data, size_t len) {
                if (cb)
                    cb(static_cast<const uint8_t*>(data), len);
            });
        }

        void onConnect(ConnectCallback cb) override {
            mClient->onConnect([cb = std::move(cb)](void*, AsyncClient*) {
                if (cb)
                    cb();
            });
        }

        void onError(ErrorCallback cb) override {
            mClient->onError([cb = std::move(cb)](void*, AsyncClient*, int8_t err) {
                if (cb)
                    cb(err);
            });
        }

        void onDisconnect(DisconnectCallback cb) override {
            mClient->onDisconnect([cb = std::move(cb)](void*, AsyncClient*) {
                if (cb)
                    cb();
            });
        }

        bool connect(uint32_t ip, uint16_t port) override { return mClient->connect(IPAddress(ip), port); }

        void close() override {
            if (mClient)
                mClient->close();
        }
        void abort() override {
            if (mClient)
                mClient->abort();
        }
        void write(const char* data) override {
            if (mClient)
                mClient->write(data);
        }
        void ack(size_t len) override {
            if (mClient)
                mClient->ack(len);
        }
        void ackLater() override {
            if (mClient)
                mClient->ackLater();
        }

        void unregisterCallbacks() override {
            if (!mClient)
                return;

            mClient->onData(nullptr);
            mClient->onConnect(nullptr);
            mClient->onError(nullptr);
            mClient->onDisconnect(nullptr);
        }

    private:
        AsyncClient* mClient;
};

#endif /*__ASYNCTCPCONNECTION_HPP__*/
