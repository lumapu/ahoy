//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

// Test doubles for the HttpClient platform interfaces (ITcpConnection, ITimer,
// IDnsResolver, IOtaFlasher, IMutex). Shared by test_httpclient_*.cpp.

#include <algorithm>
#include <cstdio>
#include <cstdint>
#include <functional>
#include <limits>
#include <string>
#include <vector>

#include "utils/HttpClient/http/HttpTypes.hpp"
#include "utils/HttpClient/platform/IDnsResolver.hpp"
#include "utils/HttpClient/platform/IMutex.hpp"
#include "utils/HttpClient/platform/IOtaFlasher.hpp"
#include "utils/HttpClient/platform/ITcpConnection.hpp"
#include "utils/HttpClient/platform/ITimer.hpp"

namespace httptest {

struct CallbackRecord {
        uint32_t id;
        int code;
        std::string payload;
};

// Records every invocation of a request callback.
class CallbackLog {
    public:
        HttpClientRequest::Callback callback() {
            return [this](uint32_t id, int code, const std::string& payload) { calls.push_back({id, code, payload}); };
        }
        size_t count() const { return calls.size(); }
        const CallbackRecord& last() const { return calls.back(); }

        std::vector<CallbackRecord> calls;
};

class FakeTcp : public ITcpConnection {
    public:
        void onData(DataCallback cb) override { dataCb = std::move(cb); }
        void onConnect(ConnectCallback cb) override { connectCb = std::move(cb); }
        void onError(ErrorCallback cb) override { errorCb = std::move(cb); }
        void onDisconnect(DisconnectCallback cb) override { disconnectCb = std::move(cb); }

        bool connect(uint32_t ip, uint16_t port) override {
            connectIp   = ip;
            connectPort = port;
            return connectResult;
        }
        void close() override { ++closeCalls; }
        void abort() override { ++abortCalls; }
        void write(const char* data) override { writes.emplace_back(data); }
        void ack(size_t len) override { acks.push_back(len); }
        void ackLater() override { ++ackLaterCalls; }
        void unregisterCallbacks() override {
            ++unregisterCalls;
            dataCb       = nullptr;
            connectCb    = nullptr;
            errorCb      = nullptr;
            disconnectCb = nullptr;
        }

        size_t totalAcked() const {
            size_t sum = 0;
            for (size_t a : acks)
                sum += a;
            return sum;
        }

        DataCallback dataCb;
        ConnectCallback connectCb;
        ErrorCallback errorCb;
        DisconnectCallback disconnectCb;

        bool connectResult   = true;
        uint32_t connectIp   = 0;
        uint16_t connectPort = 0;
        std::vector<std::string> writes;
        std::vector<size_t> acks;
        int ackLaterCalls   = 0;
        int closeCalls      = 0;
        int abortCalls      = 0;
        int unregisterCalls = 0;
};

class FakeTimer : public ITimer {
    public:
        uint32_t now() const override { return current; }
        void yield() override { ++yields; }
        void advance(uint32_t ms) { current += ms; }

        uint32_t current = 1000;
        int yields       = 0;
};

class FakeDns : public IDnsResolver {
    public:
        bool resolve(const std::string& host, uint32_t& outIpv4) override {
            hosts.push_back(host);
            if (!ok)
                return false;
            outIpv4 = address;
            return true;
        }

        bool ok          = true;
        uint32_t address = 0xC0A80164; // 192.168.1.100
        std::vector<std::string> hosts;
};

class FakeOta : public IOtaFlasher {
    public:
        bool begin(size_t totalSize) override {
            ++beginCalls;
            lastBeginSize = totalSize;
            return beginResult;
        }
        size_t write(const uint8_t* data, size_t len) override {
            writeSizes.push_back(len);
            const size_t accepted = std::min(len, writeLimit);
            written.append(reinterpret_cast<const char*>(data), accepted);
            return accepted;
        }
        bool end(bool evenIfPartial) override {
            ++endCalls;
            lastEndEvenIfPartial = evenIfPartial;
            return endResult;
        }
        const char* errorString() override { return "fake ota error"; }

        bool beginResult          = true;
        bool endResult            = true;
        size_t writeLimit         = std::numeric_limits<size_t>::max(); // bytes accepted per write() call
        int beginCalls            = 0;
        int endCalls              = 0;
        size_t lastBeginSize      = 0;
        bool lastEndEvenIfPartial = false;
        std::vector<size_t> writeSizes;
        std::string written;
};

class FakeMutex : public IMutex {
    public:
        bool lock(uint32_t timeoutMs) override {
            ++lockCalls;
            lastTimeout = timeoutMs;
            return grant;
        }
        void unlock() override { ++unlockCalls; }

        bool grant           = true;
        int lockCalls        = 0;
        int unlockCalls      = 0;
        uint32_t lastTimeout = 0;
};

// Builds "HTTP/1.1 <code> <reason>" responses for feeding handleData().
inline std::string makeResponse(const std::string& body, const std::string& extraHeaders = "", int code = 200,
                                const char* reason = "OK") {
    return "HTTP/1.1 " + std::to_string(code) + " " + reason + "\r\n" +
           "Content-Length: " + std::to_string(body.size()) + "\r\n" + extraHeaders + "\r\n" + body;
}

inline std::string makeChunk(const std::string& data) {
    char size[24];
    snprintf(size, sizeof(size), "%zx", data.size());
    return std::string(size) + "\r\n" + data + "\r\n";
}

} // namespace httptest
