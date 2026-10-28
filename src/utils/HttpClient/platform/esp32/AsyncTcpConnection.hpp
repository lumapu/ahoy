//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __ASYNCTCPCONNECTION_HPP__
#define __ASYNCTCPCONNECTION_HPP__

#include <AsyncTCP.h>
#include "utils/HttpClient/platform/ITcpConnection.hpp"

// Wraps an AsyncClient* as ITcpConnection.
// Owns the AsyncClient via raw pointer; clears all callbacks in destructor
// to prevent use-after-free if AsyncTCP fires after this object is destroyed.
class AsyncTcpConnection : public ITcpConnection {
public:
    explicit AsyncTcpConnection(AsyncClient* client) : mClient(client) {}

    ~AsyncTcpConnection() {
        clearAll();
    }

    // Non-copyable, non-movable (lambda captures this)
    AsyncTcpConnection(const AsyncTcpConnection&) = delete;
    AsyncTcpConnection& operator=(const AsyncTcpConnection&) = delete;

    void onData(DataCallback cb) override {
        mOnData = std::move(cb);
        mClient->onData([this](void*, AsyncClient*, void* data, size_t len) {
            if (mOnData) mOnData(static_cast<const uint8_t*>(data), len);
        });
    }

    void onConnect(ConnectCallback cb) override {
        mOnConnect = std::move(cb);
        mClient->onConnect([this](void*, AsyncClient*) {
            if (mOnConnect) mOnConnect();
        });
    }

    void onError(ErrorCallback cb) override {
        mOnError = std::move(cb);
        mClient->onError([this](void*, AsyncClient*, int8_t err) {
            if (mOnError) mOnError(err);
        });
    }

    void onDisconnect(DisconnectCallback cb) override {
        mOnDisconnect = std::move(cb);
        mClient->onDisconnect([this](void*, AsyncClient*) {
            if (mOnDisconnect) mOnDisconnect();
        });
    }

    bool connect(uint32_t ip, uint16_t port) override {
        return mClient->connect(IPAddress(ip), port);
    }

    void close() override  { if (mClient) mClient->close(); }
    void abort() override  { if (mClient) mClient->abort(); }
    void write(const char* data) override { if (mClient) mClient->write(data); }
    void ack(size_t len) override   { if (mClient) mClient->ack(len); }
    void ackLater() override        { if (mClient) mClient->ackLater(); }

    void unregisterCallbacks() override {
        if (!mClient) return;

        mClient->onData(nullptr);
        mClient->onConnect(nullptr);
        mClient->onError(nullptr);
        mClient->onDisconnect(nullptr);

        mOnData = nullptr;
        mOnConnect = nullptr;
        mOnError = nullptr;
        mOnDisconnect = nullptr;
    }

    void clearAll() {
        if (!mClient)
            return;

        unregisterCallbacks();

        if (mClient->connected() || mClient->connecting()) {
            mClient->abort(); // destructor fallback; normal queue cleanup waits for disconnect
        }

        delete mClient;
        mClient = nullptr;
    }

private:
    AsyncClient* mClient;
    DataCallback       mOnData;
    ConnectCallback    mOnConnect;
    ErrorCallback      mOnError;
    DisconnectCallback mOnDisconnect;
};

#endif /*__ASYNCTCPCONNECTION_HPP__*/
