//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include "IPAddress.h"

// sdkconfig value used by HttpClientQueue for its slot counter (ESP-IDF default: 16).
#ifndef CONFIG_LWIP_MAX_ACTIVE_TCP
    #define CONFIG_LWIP_MAX_ACTIVE_TCP 16
#endif

#define ASYNCTCP_VERSION_VAL(major, minor, patch) (((major) << 16) | ((minor) << 8) | (patch))
#define ASYNCTCP_VERSION_NUM ASYNCTCP_VERSION_VAL(3, 6, 1)

class AsyncClient;
using AcConnectHandler = std::function<void(void*, AsyncClient*)>;
using AcDataHandler    = std::function<void(void*, AsyncClient*, void*, size_t)>;
using AcErrorHandler   = std::function<void(void*, AsyncClient*, int8_t)>;

// Scriptable AsyncClient. HttpClientQueue creates its clients internally with
// `new AsyncClient()`, so every live instance registers itself in `instances`
// and the test drives it through the fire*() methods.
class AsyncClient {
    public:
        // ---- global test controls ------------------------------------------------
        static inline std::vector<AsyncClient*> instances; // live clients, creation order
        static inline size_t createdCount    = 0;
        static inline bool connectResult     = true;  // return value of connect()
        static inline bool disconnectOnClose = false; // close() reports onDisconnect synchronously
        static inline bool disconnectOnAbort = false; // abort() reports onError + onDisconnect synchronously

        static void resetMock() {
            instances.clear();
            createdCount      = 0;
            connectResult     = true;
            disconnectOnClose = false;
            disconnectOnAbort = false;
        }
        static AsyncClient* last() { return instances.empty() ? nullptr : instances.back(); }
        static const char* errorToString(int8_t) { return "mock error"; }

        // ---- observable state ------------------------------------------------------
        bool connectCalled   = false;
        uint32_t connectIp   = 0;
        uint16_t connectPort = 0;
        std::vector<std::string> writes;
        std::vector<size_t> acks;
        int ackLaterCalls = 0;
        int closeCalls    = 0;
        int abortCalls    = 0;

        AcConnectHandler connectCb;
        AcConnectHandler disconnectCb;
        AcDataHandler dataCb;
        AcErrorHandler errorCb;
        void* connectArg    = nullptr;
        void* disconnectArg = nullptr;
        void* dataArg       = nullptr;
        void* errorArg      = nullptr;

        AsyncClient() {
            instances.push_back(this);
            ++createdCount;
        }
        ~AsyncClient() {
            auto it = std::find(instances.begin(), instances.end(), this);
            if (it != instances.end())
                instances.erase(it);
        }
        AsyncClient(const AsyncClient&)            = delete;
        AsyncClient& operator=(const AsyncClient&) = delete;

        // ---- AsyncClient API used by AsyncTcpConnection ----------------------------
        void onConnect(AcConnectHandler cb, void* arg = nullptr) {
            connectCb  = std::move(cb);
            connectArg = arg;
        }
        void onDisconnect(AcConnectHandler cb, void* arg = nullptr) {
            disconnectCb  = std::move(cb);
            disconnectArg = arg;
        }
        void onData(AcDataHandler cb, void* arg = nullptr) {
            dataCb  = std::move(cb);
            dataArg = arg;
        }
        void onError(AcErrorHandler cb, void* arg = nullptr) {
            errorCb  = std::move(cb);
            errorArg = arg;
        }

        bool connect(IPAddress ip, uint16_t port) {
            connectCalled = true;
            connectIp     = static_cast<uint32_t>(ip);
            connectPort   = port;
            return connectResult;
        }
        size_t write(const char* data) {
            writes.emplace_back(data);
            return writes.back().size();
        }
        bool ack(size_t len) {
            acks.push_back(len);
            return true;
        }
        void ackLater() { ++ackLaterCalls; }
        void close(bool = false) {
            ++closeCalls;
            if (disconnectOnClose)
                fireDisconnect();
        }
        int8_t abort() {
            ++abortCalls;
            if (disconnectOnAbort) {
                fireError(-13);
                fireDisconnect();
            }
            return 0;
        }

        // ---- test drivers ------------------------------------------------------------
        void fireConnect() {
            auto cb = connectCb;
            if (cb)
                cb(connectArg, this);
        }
        void fireDisconnect() {
            auto cb = disconnectCb;
            if (cb)
                cb(disconnectArg, this);
        }
        void fireError(int8_t error) {
            auto cb = errorCb;
            if (cb)
                cb(errorArg, this, error);
        }
        void fireData(const std::string& data) {
            auto cb = dataCb;
            if (cb)
                cb(dataArg, this, const_cast<char*>(data.data()), data.size());
        }
        size_t totalAcked() const {
            size_t sum = 0;
            for (size_t a : acks)
                sum += a;
            return sum;
        }
};
