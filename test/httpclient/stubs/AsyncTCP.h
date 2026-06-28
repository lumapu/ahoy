#pragma once
// Minimal AsyncTCP stub — sufficient for HttpRequestContext.hpp compilation.
// Integration tests use MockTcpConnection (ITcpConnection) instead.
#include <cstdint>
#include <cstdlib>
#include <functional>

class AsyncClient {
public:
    // no-op stubs — overridden by mocks in integration tests
    void onData(void*) {}
    void onConnect(void*) {}
    void onError(void*) {}
    void onDisconnect(void*) {}
    bool connect(uint32_t, uint16_t) { return false; }
    void close() {}
    void write(const char*) {}
    void ack(size_t) {}
    void ackLater() {}
};
