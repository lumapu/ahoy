//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

// Thin platform adapters of utils/HttpClient/platform: AsyncTcpConnection,
// ArduinoTimer, WiFiDnsResolver, EspOtaFlasher, FreeRtosMutex and the MutexLock
// helper, each checked against the mocks of the underlying Arduino/ESP API.

#include <gtest/gtest.h>

#include <Arduino.h>
#include <AsyncTCP.h>
#include <Update.h>
#include <WiFi.h>
#include <freertos/semphr.h>

#include <memory>
#include <string>

#include "helpers/HttpClientTestDoubles.hpp"
#include "utils/HttpClient/platform/esp32/ArduinoTimer.hpp"
#include "utils/HttpClient/platform/esp32/AsyncTcpConnection.hpp"
#include "utils/HttpClient/platform/esp32/EspOtaFlasher.hpp"
#include "utils/HttpClient/platform/esp32/FreeRtosMutex.hpp"
#include "utils/HttpClient/platform/esp32/WiFiDnsResolver.hpp"

// ============================================================================
// AsyncTcpConnection
// ============================================================================

namespace {

class AsyncTcpConnectionTest : public ::testing::Test {
    protected:
        void SetUp() override {
            AsyncClient::resetMock();
            client = new AsyncClient(); // ownership moves to the connection
            conn   = std::make_unique<AsyncTcpConnection>(client);
        }
        void TearDown() override {
            conn.reset();
            AsyncClient::resetMock();
        }

        AsyncClient* client = nullptr;
        std::unique_ptr<AsyncTcpConnection> conn;
};

} // namespace

TEST_F(AsyncTcpConnectionTest, ForwardsDataToCallback) {
    std::string received;
    conn->onData([&](const uint8_t* d, size_t n) { received.assign(reinterpret_cast<const char*>(d), n); });
    client->fireData("payload");
    EXPECT_EQ(received, "payload");
}

TEST_F(AsyncTcpConnectionTest, ForwardsConnectErrorAndDisconnect) {
    int connects = 0, disconnects = 0;
    int8_t error = 0;
    conn->onConnect([&] { ++connects; });
    conn->onError([&](int8_t e) { error = e; });
    conn->onDisconnect([&] { ++disconnects; });

    client->fireConnect();
    client->fireError(-14);
    client->fireDisconnect();
    EXPECT_EQ(connects, 1);
    EXPECT_EQ(error, -14);
    EXPECT_EQ(disconnects, 1);
}

TEST_F(AsyncTcpConnectionTest, EmptyCallbacksAreSafelyIgnored) {
    conn->onData(nullptr);
    conn->onConnect(nullptr);
    conn->onError(nullptr);
    conn->onDisconnect(nullptr);
    client->fireData("x");
    client->fireConnect();
    client->fireError(-1);
    client->fireDisconnect();
    SUCCEED();
}

TEST_F(AsyncTcpConnectionTest, ConnectPassesAddressAndPortAndReturnsResult) {
    EXPECT_TRUE(conn->connect(0xC0A80101, 8080));
    EXPECT_TRUE(client->connectCalled);
    EXPECT_EQ(client->connectIp, 0xC0A80101u);
    EXPECT_EQ(client->connectPort, 8080);

    AsyncClient::connectResult = false;
    EXPECT_FALSE(conn->connect(1, 2));
}

TEST_F(AsyncTcpConnectionTest, ForwardsWriteAckAndClose) {
    conn->write("GET / HTTP/1.1\r\n\r\n");
    conn->ack(42);
    conn->ackLater();
    conn->close();
    conn->abort();

    ASSERT_EQ(client->writes.size(), 1u);
    EXPECT_EQ(client->writes[0], "GET / HTTP/1.1\r\n\r\n");
    ASSERT_EQ(client->acks.size(), 1u);
    EXPECT_EQ(client->acks[0], 42u);
    EXPECT_EQ(client->ackLaterCalls, 1);
    EXPECT_EQ(client->closeCalls, 1);
    EXPECT_EQ(client->abortCalls, 1);
}

TEST_F(AsyncTcpConnectionTest, UnregisterCallbacksSilencesAllEvents) {
    int calls = 0;
    conn->onData([&](const uint8_t*, size_t) { ++calls; });
    conn->onConnect([&] { ++calls; });
    conn->onError([&](int8_t) { ++calls; });
    conn->onDisconnect([&] { ++calls; });

    conn->unregisterCallbacks();
    client->fireData("x");
    client->fireConnect();
    client->fireError(-1);
    client->fireDisconnect();
    EXPECT_EQ(calls, 0);
}

TEST_F(AsyncTcpConnectionTest, DestructorDeletesTheClient) {
    ASSERT_EQ(AsyncClient::instances.size(), 1u);
    conn.reset();
    EXPECT_TRUE(AsyncClient::instances.empty());
}

TEST(TcpConnectionInterfaceTest, AbortDefaultsToClose) {
    struct CloseOnly : ITcpConnection {
            void onData(DataCallback) override {}
            void onConnect(ConnectCallback) override {}
            void onError(ErrorCallback) override {}
            void onDisconnect(DisconnectCallback) override {}
            bool connect(uint32_t, uint16_t) override { return true; }
            void close() override { ++closes; }
            void write(const char*) override {}
            void ack(size_t) override {}
            void ackLater() override {}
            void unregisterCallbacks() override {}
            int closes = 0;
    } conn;
    conn.abort();
    EXPECT_EQ(conn.closes, 1);
}

// ============================================================================
// ArduinoTimer
// ============================================================================

TEST(ArduinoTimerTest, NowFollowsMillis) {
    ArduinoTimer timer;
    mock_millis = 1234;
    EXPECT_EQ(timer.now(), 1234u);
    mock_millis = 4000000000u; // beyond 2^31, still unsigned
    EXPECT_EQ(timer.now(), 4000000000u);
    mock_millis = 0;
}

TEST(ArduinoTimerTest, YieldIsCallable) {
    ArduinoTimer timer;
    timer.yield();
    SUCCEED();
}

// ============================================================================
// WiFiDnsResolver
// ============================================================================

TEST(WiFiDnsResolverTest, ReturnsResolvedAddress) {
    WiFi.reset();
    WiFi.resolvedAddress = 0xC0A80164;
    WiFiDnsResolver dns;
    uint32_t ip = 0;
    EXPECT_TRUE(dns.resolve("meter.local", ip));
    EXPECT_EQ(ip, 0xC0A80164u);
    EXPECT_EQ(WiFi.lastHost, "meter.local");
    EXPECT_EQ(WiFi.hostByNameCalls, 1);
}

TEST(WiFiDnsResolverTest, FailureLeavesOutputUntouched) {
    WiFi.reset();
    WiFi.hostByNameResult = false;
    WiFiDnsResolver dns;
    uint32_t ip = 0xDEADBEEF;
    EXPECT_FALSE(dns.resolve("unknown.invalid", ip));
    EXPECT_EQ(ip, 0xDEADBEEFu);
}

// ============================================================================
// EspOtaFlasher
// ============================================================================

TEST(EspOtaFlasherTest, ForwardsToUpdate) {
    Update.reset();
    EspOtaFlasher flasher;

    EXPECT_TRUE(flasher.begin(4096));
    EXPECT_EQ(Update.lastBeginSize, 4096u);

    const uint8_t data[3] = {1, 2, 3};
    EXPECT_EQ(flasher.write(data, 3), 3u);
    EXPECT_EQ(Update.bytesWritten, 3u);

    EXPECT_TRUE(flasher.end(true));
    EXPECT_TRUE(Update.lastEndEvenIfPartial);
    EXPECT_STREQ(flasher.errorString(), "mock update error");
}

TEST(EspOtaFlasherTest, PropagatesFailures) {
    Update.reset();
    Update.beginResult = false;
    Update.failWrites  = true;
    Update.endResult   = false;
    EspOtaFlasher flasher;
    const uint8_t data[1] = {0};
    EXPECT_FALSE(flasher.begin(1));
    EXPECT_EQ(flasher.write(data, 1), 0u);
    EXPECT_FALSE(flasher.end(false));
    EXPECT_FALSE(Update.lastEndEvenIfPartial);
}

// ============================================================================
// FreeRtosMutex / MutexLock
// ============================================================================

TEST(FreeRtosMutexTest, LockAndUnlockFollowSemaphoreAvailability) {
    mock_semaphore_available = true;
    FreeRtosMutex mutex;
    EXPECT_TRUE(mutex.lock(100));
    mutex.unlock();

    mock_semaphore_available = false;
    EXPECT_FALSE(mutex.lock(100));
    mock_semaphore_available = true;
}

TEST(MutexLockTest, UnlocksOnScopeExitWhenHeld) {
    httptest::FakeMutex m;
    {
        MutexLock lock(m, 250);
        EXPECT_TRUE(static_cast<bool>(lock));
        EXPECT_EQ(m.lastTimeout, 250u);
        EXPECT_EQ(m.unlockCalls, 0);
    }
    EXPECT_EQ(m.lockCalls, 1);
    EXPECT_EQ(m.unlockCalls, 1);
}

TEST(MutexLockTest, DoesNotUnlockWhenLockFailed) {
    httptest::FakeMutex m;
    m.grant = false;
    {
        MutexLock lock(m, 10);
        EXPECT_FALSE(static_cast<bool>(lock));
    }
    EXPECT_EQ(m.lockCalls, 1);
    EXPECT_EQ(m.unlockCalls, 0);
}
