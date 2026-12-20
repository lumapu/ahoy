//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

// Integration tests for the real HttpClientQueue: queue, scheduling, slots,
// timeouts, cancel, network loss and OTA, driven through a scriptable AsyncClient
// (mocks/AsyncTCP.h) with injected timer, DNS resolver and OTA flasher.
//
// NOTE: test/mocks/utils/HttpClient/HttpClientQueue.hpp is a *mock* with the same
// class name that test_powermeter.cpp links against. Both live in the same test
// binary, so the real class is renamed while it is included here; otherwise the
// two definitions would silently be merged by the linker (ODR violation).
//
// Tests whose name ends in "...WithoutCallback" pin current behaviour that may
// deserve a decision (see README).

#include <gtest/gtest.h>

#include <Arduino.h>
#include <Update.h>
#include <WiFi.h>
#include <esp_heap_caps.h>

#include <cstdint>
#include <memory>
#include <string>

#include "helpers/HttpClientTestDoubles.hpp"

#define HttpClientQueue RealHttpClientQueue
#include "../utils/HttpClient/HttpClientQueue.hpp" // adjust if the test folder moves
#undef HttpClientQueue

using Queue      = RealHttpClientQueue;
using AcceptType = Queue::AcceptType;
using httptest::makeChunk;
using httptest::makeResponse;

namespace {

constexpr int kCancelled  = static_cast<int>(Queue::Result::Cancelled);
constexpr int kError      = static_cast<int>(Queue::Result::Error);
constexpr int kIncomplete = static_cast<int>(Queue::Result::Incomplete);
constexpr int kOtaFailed  = static_cast<int>(Queue::Result::OtaFailed);
constexpr int kSlots      = CONFIG_LWIP_MAX_ACTIVE_TCP;

const char* const kUrl = "http://meter.local/status";

class HttpClientQueueTest : public ::testing::Test {
    protected:
        void SetUp() override {
            AsyncClient::resetMock();
            WiFi.reset();
            Update.reset();
            mock_heap_caps_calls = 0;
            queue                = Queue::create(timer, dns, &ota);
            queue->onNetworkConnectionChanged(true);
        }
        void TearDown() override {
            queue.reset(); // destroys contexts and with them the AsyncClients
            AsyncClient::resetMock();
        }

        uint32_t add(const std::string& url, httptest::CallbackLog& l, const std::string& auth = "",
                     AcceptType accept = AcceptType::All) {
            return queue->add(url, auth, accept, l.callback());
        }
        uint32_t add(const std::string& url = kUrl) { return add(url, log); }
        void loop() { queue->loop(); }
        void advanceAndLoop(uint32_t ms) {
            timer.advance(ms);
            loop();
        }
        static AsyncClient* last() { return AsyncClient::last(); }
        static size_t liveClients() { return AsyncClient::instances.size(); }

        // add + loop, returns the client that was created for the request
        AsyncClient* start(const std::string& url = kUrl) {
            add(url);
            loop();
            return last();
        }
        AsyncClient* startConnected(const std::string& url = kUrl) {
            AsyncClient* c = start(url);
            if (c)
                c->fireConnect();
            return c;
        }
        AsyncClient* startOta(size_t imageSize, const std::string& firstBody = "") {
            EXPECT_TRUE(queue->addOta("http://fw.local/firmware.bin", log.callback()));
            loop();
            AsyncClient* c = last();
            if (c) {
                c->fireConnect();
                c->fireData("HTTP/1.1 200 OK\r\nContent-Length: " + std::to_string(imageSize) + "\r\n\r\n" + firstBody);
            }
            return c;
        }

        httptest::FakeTimer timer;
        httptest::FakeDns dns;
        httptest::FakeOta ota;
        httptest::CallbackLog log;
        std::shared_ptr<Queue> queue;
};

} // namespace

// ---------------------------------------------------------------------------
// add() / ids / duplicates
// ---------------------------------------------------------------------------

TEST_F(HttpClientQueueTest, AddRejectedWhileNetworkIsDown) {
    auto q = Queue::create(timer, dns, &ota); // network state defaults to "down"
    httptest::CallbackLog l;
    EXPECT_EQ(q->add(kUrl, "", AcceptType::All, l.callback()), 0u);
    EXPECT_FALSE(q->addOta("http://fw/x.bin", l.callback()));
}

TEST_F(HttpClientQueueTest, IdsAreNonZeroAndIncreasing) {
    const uint32_t a = add("http://h/a");
    const uint32_t b = add("http://h/b");
    const uint32_t c = add("http://h/c");
    EXPECT_EQ(a, 1u);
    EXPECT_EQ(b, 2u);
    EXPECT_EQ(c, 3u);
}

TEST_F(HttpClientQueueTest, DuplicateQueuedUrlReturnsExistingId) {
    const uint32_t first  = add("http://h/a");
    const uint32_t second = add("http://h/a");
    EXPECT_EQ(first, second);
    loop();
    EXPECT_EQ(AsyncClient::createdCount, 1u); // only one connection is opened
}

TEST_F(HttpClientQueueTest, DuplicateActiveUrlReturnsExistingId) {
    const uint32_t first = add("http://h/a");
    loop();
    EXPECT_EQ(add("http://h/a"), first);
    loop();
    EXPECT_EQ(AsyncClient::createdCount, 1u);
}

TEST_F(HttpClientQueueTest, SameUrlCanBeRequestedAgainAfterCompletion) {
    const uint32_t first = add("http://h/a");
    loop();
    AsyncClient* c = last();
    c->fireConnect();
    c->fireData(makeResponse("x"));
    loop();
    ASSERT_EQ(log.count(), 1u);

    const uint32_t second = add("http://h/a");
    EXPECT_NE(second, 0u);
    EXPECT_NE(second, first);
}

TEST_F(HttpClientQueueTest, DuplicateUrlSecondCallbackIsDroppedWithoutCallback) {
    // Pins current behaviour: a duplicate add() returns the existing id and the new
    // callback is discarded, so a second consumer polling the same URL never hears back.
    httptest::CallbackLog second;
    const uint32_t id1 = add("http://h/a", log);
    const uint32_t id2 = add("http://h/a", second);
    EXPECT_EQ(id1, id2);
    loop();
    AsyncClient* c = last();
    c->fireConnect();
    c->fireData(makeResponse("x"));
    loop();
    EXPECT_EQ(log.count(), 1u);
    EXPECT_EQ(second.count(), 0u);
}

TEST_F(HttpClientQueueTest, AddRejectedDuringOtaExclusiveMode) {
    queue->prepareForOta();
    EXPECT_EQ(add(), 0u);
}

// ---------------------------------------------------------------------------
// starting requests
// ---------------------------------------------------------------------------

TEST_F(HttpClientQueueTest, LoopStartsRequestWithResolvedAddressAndPort) {
    add("http://meter.local:8080/status");
    loop();
    ASSERT_EQ(AsyncClient::createdCount, 1u);
    AsyncClient* c = last();
    EXPECT_EQ(dns.hosts, std::vector<std::string>({"meter.local"}));
    EXPECT_TRUE(c->connectCalled);
    EXPECT_EQ(c->connectIp, dns.address);
    EXPECT_EQ(c->connectPort, 8080);
    EXPECT_EQ(log.count(), 0u);
}

TEST_F(HttpClientQueueTest, RequestIsSentOnConnectWithUrlPartsAuthAndAccept) {
    queue->add("http://user:pw@meter.local/api?x=1", "", AcceptType::Json, log.callback());
    loop();
    AsyncClient* c = last();
    c->fireConnect();
    ASSERT_EQ(c->writes.size(), 1u);
    EXPECT_EQ(c->writes[0], "GET /api?x=1 HTTP/1.1\r\nHost: meter.local\r\nUser-Agent: Ahoy\r\n"
                            "Accept: application/json\r\nAuthorization: Basic dXNlcjpwdw==\r\n\r\n");
}

TEST_F(HttpClientQueueTest, ExplicitAuthWinsOverUrlCredentials) {
    queue->add("http://urluser:urlpw@h/", "cfg:secret", AcceptType::All, log.callback());
    loop();
    last()->fireConnect();
    EXPECT_NE(last()->writes[0].find("Y2ZnOnNlY3JldA=="), std::string::npos); // cfg:secret
}

TEST_F(HttpClientQueueTest, LoopWithEmptyQueueIsHarmless) {
    EXPECT_EQ(queue->loop(), 0u);
    EXPECT_EQ(AsyncClient::createdCount, 0u);
}

TEST_F(HttpClientQueueTest, UnsupportedSchemeIsDroppedWithoutCallback) {
    add("https://secure.example/");
    loop();
    loop();
    EXPECT_EQ(AsyncClient::createdCount, 0u);
    EXPECT_EQ(log.count(), 0u); // caller is never told
}

TEST_F(HttpClientQueueTest, DnsFailureReportsErrorOnNextLoop) {
    dns.ok = false;
    add();
    loop();
    EXPECT_EQ(dns.hosts.size(), 1u);
    EXPECT_FALSE(last()->connectCalled);
    EXPECT_EQ(log.count(), 0u); // contexts are processed before the queue is drained

    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, kError);
    EXPECT_EQ(log.last().payload, "");
}

TEST_F(HttpClientQueueTest, ConnectStartFailureReportsErrorOnNextLoop) {
    AsyncClient::connectResult = false;
    add();
    loop();
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, kError);
    EXPECT_GT(mock_heap_caps_calls, 0u); // heap state is logged for this failure
}

// ---------------------------------------------------------------------------
// slots
// ---------------------------------------------------------------------------

TEST_F(HttpClientQueueTest, ConcurrentRequestsAreLimitedBySlots) {
    for (int i = 0; i < kSlots + 3; ++i)
        add("http://h/" + std::to_string(i));
    loop();
    EXPECT_EQ(AsyncClient::createdCount, static_cast<size_t>(kSlots));
}

TEST_F(HttpClientQueueTest, RequestsBeyondSlotsAreDroppedWithoutCallback) {
    for (int i = 0; i < kSlots + 2; ++i)
        add("http://h/" + std::to_string(i));
    loop();
    loop();
    EXPECT_EQ(log.count(), 0u); // neither started nor reported
    EXPECT_EQ(AsyncClient::createdCount, static_cast<size_t>(kSlots));
}

TEST_F(HttpClientQueueTest, SlotIsReturnedWhenRequestCompletes) {
    for (int i = 0; i < kSlots; ++i)
        add("http://h/" + std::to_string(i));
    loop();
    ASSERT_EQ(AsyncClient::createdCount, static_cast<size_t>(kSlots));

    AsyncClient* first = AsyncClient::instances.front();
    first->fireConnect();
    first->fireData(makeResponse("x"));
    loop(); // finalize -> releases the slot

    add("http://h/extra");
    loop();
    EXPECT_EQ(AsyncClient::createdCount, static_cast<size_t>(kSlots) + 1);
}

TEST_F(HttpClientQueueTest, SlotIsReturnedWhenRequestFails) {
    dns.ok = false;
    for (int i = 0; i < kSlots; ++i)
        add("http://h/" + std::to_string(i));
    loop();
    loop(); // Closing branch releases the slots
    EXPECT_EQ(log.count(), static_cast<size_t>(kSlots));

    dns.ok = true;
    add("http://h/again");
    loop();
    EXPECT_EQ(AsyncClient::createdCount, static_cast<size_t>(kSlots) + 1);
}

// ---------------------------------------------------------------------------
// responses
// ---------------------------------------------------------------------------

TEST_F(HttpClientQueueTest, CompleteResponseDeliversBodyOnce) {
    const uint32_t id = add();
    loop();
    AsyncClient* c = last();
    c->fireConnect();
    c->fireData(makeResponse("{\"power\":12}", "Content-Type: application/json\r\n"));

    EXPECT_EQ(log.count(), 0u); // delivery happens from loop(), not from the TCP callback
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().id, id);
    EXPECT_EQ(log.last().code, 200);
    EXPECT_EQ(log.last().payload, "{\"power\":12}");

    loop();
    loop();
    EXPECT_EQ(log.count(), 1u);
}

TEST_F(HttpClientQueueTest, CompletedRequestAbortsConnection) {
    AsyncClient* c = startConnected();
    c->fireData(makeResponse("ok"));
    loop();
    EXPECT_EQ(c->abortCalls, 1);
    EXPECT_EQ(c->closeCalls, 0);
}

TEST_F(HttpClientQueueTest, SynchronousDisconnectDuringAbortDoesNotProduceSecondCallback) {
    AsyncClient::disconnectOnAbort = true; // abort() reports onError + onDisconnect right away
    AsyncClient* c                 = startConnected();
    c->fireData(makeResponse("ok"));
    loop();
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, 200);
}

TEST_F(HttpClientQueueTest, ResponseWithoutLengthIsDeliveredOnDisconnect) {
    AsyncClient* c = startConnected();
    c->fireData("HTTP/1.0 200 OK\r\nContent-Type: text/plain\r\n\r\nfirst ");
    loop();
    EXPECT_EQ(log.count(), 0u);
    c->fireData("second");
    c->fireDisconnect();
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, 200);
    EXPECT_EQ(log.last().payload, "first second");
}

TEST_F(HttpClientQueueTest, OtaErrorPageIsReportedAndNeverFlashed) {
    EXPECT_TRUE(queue->addOta("http://fw.local/missing.bin", log.callback()));
    loop();
    AsyncClient* c = last();
    c->fireConnect();
    c->fireData(makeResponse("<html>404</html>", "", 404, "Not Found"));
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, kError);
    EXPECT_EQ(ota.beginCalls, 0);
    EXPECT_EQ(ota.endCalls, 0);
}

TEST_F(HttpClientQueueTest, NonSuccessStatusIsDeliveredAsReceived) {
    AsyncClient* c = startConnected();
    c->fireData(makeResponse("boom", "", 500, "Internal Server Error"));
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, 500);
    EXPECT_EQ(log.last().payload, "boom");
}

TEST_F(HttpClientQueueTest, ChunkedResponseAcrossPackets) {
    AsyncClient* c = startConnected();
    c->fireData("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\nContent-Type: application/json\r\n\r\n" +
                makeChunk("{\"a\":"));
    loop();
    EXPECT_EQ(log.count(), 0u);
    EXPECT_EQ(c->ackLaterCalls, 1);

    c->fireData(makeChunk("1}") + "0\r\n\r\n");
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, 200);
    EXPECT_EQ(log.last().payload, "{\"a\":1}");
}

TEST_F(HttpClientQueueTest, BodySplitAcrossPackets) {
    AsyncClient* c         = startConnected();
    const std::string full = makeResponse("0123456789");
    c->fireData(full.substr(0, full.size() - 4));
    loop();
    EXPECT_EQ(log.count(), 0u);
    c->fireData(full.substr(full.size() - 4));
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().payload, "0123456789");
}

TEST_F(HttpClientQueueTest, ServerClosesBeforeBodyIsCompleteReportsIncomplete) {
    AsyncClient* c         = startConnected();
    const std::string full = makeResponse("0123456789");
    c->fireData(full.substr(0, full.size() - 5));
    c->fireDisconnect();
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, kIncomplete);
    EXPECT_EQ(log.last().payload, "");
}

TEST_F(HttpClientQueueTest, ServerClosesWithoutAnyResponseReportsIncomplete) {
    AsyncClient* c = startConnected();
    c->fireDisconnect();
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, kIncomplete);
}

TEST_F(HttpClientQueueTest, DisconnectBeforeConnectReportsError) {
    AsyncClient* c = start();
    c->fireDisconnect();
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, kError);
}

TEST_F(HttpClientQueueTest, TcpErrorReportsErrorAndClosesConnection) {
    AsyncClient* c = startConnected();
    c->fireError(-8);
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, kError);
    EXPECT_EQ(c->closeCalls, 1);
    EXPECT_EQ(c->abortCalls, 0);
}

TEST_F(HttpClientQueueTest, OversizedResponseReportsError) {
    AsyncClient* c = startConnected();
    c->fireData("HTTP/1.1 200 OK\r\nContent-Length: 100000\r\n\r\n");
    c->fireData(std::string(HttpRequestContext::MaxResponseSize, 'x'));
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, kError);
}

TEST_F(HttpClientQueueTest, LateDataAfterCompletionIsIgnored) {
    AsyncClient* c = startConnected();
    c->fireData(makeResponse("first"));
    loop();
    c->fireData(makeResponse("second")); // callbacks are still wired until the context is gone
    c->fireError(-1);
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().payload, "first");
}

// ---------------------------------------------------------------------------
// timeouts
// ---------------------------------------------------------------------------

TEST_F(HttpClientQueueTest, ConnectTimeoutFiresStrictlyAfterFiveSeconds) {
    start();                                                 // armed at 1000 + 5000
    advanceAndLoop(HttpRequestContext::HttpResponseTimeout); // exactly at the deadline
    loop();
    EXPECT_EQ(log.count(), 0u);

    advanceAndLoop(1); // deadline passed -> Closing
    EXPECT_EQ(log.count(), 0u);
    loop(); // Closing branch delivers the error
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, kError);
    EXPECT_EQ(last()->closeCalls, 1);
}

TEST_F(HttpClientQueueTest, ChunkedPacketsRefreshTheTimeout) {
    AsyncClient* c = startConnected();
    timer.advance(4000);
    c->fireData("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n" + makeChunk("ab")); // refresh at 5000 -> 10000
    advanceAndLoop(3000);                                                                   // t = 8000 > original 6000
    advanceAndLoop(1);
    loop();
    EXPECT_EQ(log.count(), 0u);

    advanceAndLoop(2000); // t = 10001 > refreshed deadline
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, kError);
}

TEST_F(HttpClientQueueTest, CompletedResponseCancelsTimeout) {
    AsyncClient* c = startConnected();
    c->fireData(makeResponse("ok"));
    loop();
    advanceAndLoop(60000);
    EXPECT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, 200);
}

TEST_F(HttpClientQueueTest, TimeoutDoesNotDeliverAlreadyFinalizedResponseTwice) {
    AsyncClient* c = startConnected();
    c->fireData(makeResponse("ok"));
    advanceAndLoop(HttpRequestContext::HttpResponseTimeout + 10); // finalize is handled before the timeout check
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, 200);
}

// ---------------------------------------------------------------------------
// cancel
// ---------------------------------------------------------------------------

TEST_F(HttpClientQueueTest, CancelRejectsIdZeroAcceptsAnythingElse) {
    EXPECT_FALSE(queue->cancel(0));
    EXPECT_TRUE(queue->cancel(12345)); // unknown ids are not validated
    loop();
    EXPECT_EQ(log.count(), 0u);
}

TEST_F(HttpClientQueueTest, CancelBeforeStartReportsCancelledWithoutConnecting) {
    const uint32_t id = add();
    EXPECT_TRUE(queue->cancel(id));
    loop();
    EXPECT_EQ(AsyncClient::createdCount, 0u);
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().id, id);
    EXPECT_EQ(log.last().code, kCancelled);
    EXPECT_EQ(log.last().payload, "");

    loop();
    EXPECT_EQ(log.count(), 1u); // the cancel id is consumed
}

TEST_F(HttpClientQueueTest, CancelRunningRequestReportsCancelledAndClosesSocket) {
    const uint32_t id = add();
    loop();
    AsyncClient* c = last();
    c->fireConnect();
    EXPECT_TRUE(queue->cancel(id));
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().id, id);
    EXPECT_EQ(log.last().code, kCancelled);
    EXPECT_EQ(c->closeCalls, 1);
}

TEST_F(HttpClientQueueTest, CancelDropsResponseThatIsCompleteButNotYetDelivered) {
    const uint32_t id = add();
    loop();
    AsyncClient* c = last();
    c->fireConnect();
    c->fireData(makeResponse("fresh data"));
    queue->cancel(id);
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, kCancelled);
    EXPECT_EQ(log.last().payload, "");
}

TEST_F(HttpClientQueueTest, CancelAfterDeliveryHasNoEffect) {
    const uint32_t id = add();
    loop();
    AsyncClient* c = last();
    c->fireConnect();
    c->fireData(makeResponse("ok"));
    loop();
    ASSERT_EQ(log.count(), 1u);

    queue->cancel(id);
    loop();
    loop();
    EXPECT_EQ(log.count(), 1u);
}

TEST_F(HttpClientQueueTest, CancelTwiceReportsOnce) {
    const uint32_t id = add();
    queue->cancel(id);
    queue->cancel(id);
    loop();
    EXPECT_EQ(log.count(), 1u);
}

TEST_F(HttpClientQueueTest, CancelOnlyAffectsTheNamedRequest) {
    httptest::CallbackLog other;
    const uint32_t a = add("http://h/a", log);
    add("http://h/b", other);
    loop();
    queue->cancel(a);
    loop();
    EXPECT_EQ(log.count(), 1u);
    EXPECT_EQ(other.count(), 0u);

    AsyncClient* b = AsyncClient::instances.back();
    b->fireConnect();
    b->fireData(makeResponse("b-body"));
    loop();
    ASSERT_EQ(other.count(), 1u);
    EXPECT_EQ(other.last().payload, "b-body");
}

// ---------------------------------------------------------------------------
// network state
// ---------------------------------------------------------------------------

TEST_F(HttpClientQueueTest, NetworkLossClearsQueuedRequestsWithoutCallback) {
    add("http://h/a");
    add("http://h/b");
    queue->onNetworkConnectionChanged(false);
    queue->onNetworkConnectionChanged(true);
    loop();
    EXPECT_EQ(AsyncClient::createdCount, 0u);
    EXPECT_EQ(log.count(), 0u);
}

TEST_F(HttpClientQueueTest, NetworkLossFailsRunningRequests) {
    AsyncClient* c = startConnected();
    c->fireData(makeResponse("complete but not yet delivered"));
    queue->onNetworkConnectionChanged(false);
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, kError); // even a complete response is discarded
    EXPECT_EQ(c->closeCalls, 1);
}

TEST_F(HttpClientQueueTest, NothingStartsWhileNetworkIsDown) {
    add();
    queue->onNetworkConnectionChanged(false);
    EXPECT_EQ(add("http://h/other"), 0u);
    loop();
    EXPECT_EQ(AsyncClient::createdCount, 0u);
}

TEST_F(HttpClientQueueTest, QueueWorksAgainAfterNetworkReturns) {
    queue->onNetworkConnectionChanged(false);
    queue->onNetworkConnectionChanged(true);
    AsyncClient* c = startConnected();
    ASSERT_NE(c, nullptr);
    c->fireData(makeResponse("back"));
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().payload, "back");
}

// ---------------------------------------------------------------------------
// context lifetime
// ---------------------------------------------------------------------------

TEST_F(HttpClientQueueTest, ContextIsKeptUntilTcpLayerReportsDisconnect) {
    AsyncClient* c = startConnected();
    c->fireData(makeResponse("ok"));
    loop(); // Done, cleanupAt = now + 100, abort() issued but no disconnect reported yet
    ASSERT_EQ(liveClients(), 1u);

    advanceAndLoop(5000);
    EXPECT_EQ(liveClients(), 1u); // still retained: AsyncTCP may still call back into it

    c->fireDisconnect();
    advanceAndLoop(1);
    EXPECT_EQ(liveClients(), 0u);
}

TEST_F(HttpClientQueueTest, ContextIsRemovedAfterRetentionOnceDisconnected) {
    AsyncClient::disconnectOnAbort = true;
    AsyncClient* c                 = startConnected();
    c->fireData(makeResponse("ok"));
    loop(); // cleanupAt = 1000 + 100
    EXPECT_EQ(liveClients(), 1u);

    advanceAndLoop(100); // cleanupAt < now is false at exactly 100 ms
    EXPECT_EQ(liveClients(), 1u);
    advanceAndLoop(1);
    EXPECT_EQ(liveClients(), 0u);
}

TEST_F(HttpClientQueueTest, FailedRequestIsRetainedForFailedClientRetainTime) {
    dns.ok = false; // sets tcpDisconnected immediately
    add();
    loop();
    loop(); // Closing branch: cleanupAt = now + 1500
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(liveClients(), 1u);

    advanceAndLoop(Queue::FailedClientRetainTime);
    EXPECT_EQ(liveClients(), 1u);
    advanceAndLoop(1);
    EXPECT_EQ(liveClients(), 0u);
}

TEST_F(HttpClientQueueTest, FailedRequestWithOpenSocketIsKeptUntilDisconnect) {
    AsyncClient* c = startConnected();
    c->fireError(-1);
    loop();
    advanceAndLoop(10000);
    EXPECT_EQ(liveClients(), 1u);
    c->fireDisconnect();
    advanceAndLoop(1);
    EXPECT_EQ(liveClients(), 0u);
}

TEST_F(HttpClientQueueTest, DestroyingQueueWithActiveRequestsIsSafe) {
    startConnected();
    queue.reset();
    EXPECT_EQ(liveClients(), 0u);
}

// ---------------------------------------------------------------------------
// diagnostics
// ---------------------------------------------------------------------------

TEST_F(HttpClientQueueTest, DiagnosticsAreLoggedOncePerIntervalAfterFirstRequest) {
    timer.current = 70000;
    loop();
    EXPECT_EQ(mock_heap_caps_calls, 0u); // no request started yet

    timer.current = 1000; // start of the "first" interval
    start();
    EXPECT_EQ(mock_heap_caps_calls, 0u);

    advanceAndLoop(Queue::DiagnosticsInterval - 1000); // t = 60000
    EXPECT_EQ(mock_heap_caps_calls, 4u);               // free + largest for internal and DMA heap
    advanceAndLoop(1);
    EXPECT_EQ(mock_heap_caps_calls, 4u);
    advanceAndLoop(Queue::DiagnosticsInterval);
    EXPECT_EQ(mock_heap_caps_calls, 8u);
}

// ---------------------------------------------------------------------------
// OTA
// ---------------------------------------------------------------------------

TEST_F(HttpClientQueueTest, OtaSuccessReportsZeroAndNinesPayload) {
    AsyncClient* c = startOta(10, "0123456789");
    ASSERT_NE(c, nullptr);
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, 0);
    EXPECT_EQ(log.last().payload, "9999999");
    EXPECT_EQ(ota.lastBeginSize, 10u);
    EXPECT_EQ(ota.written, "0123456789");
    EXPECT_EQ(ota.endCalls, 1);
    EXPECT_TRUE(ota.lastEndEvenIfPartial);
    EXPECT_EQ(c->closeCalls, 1); // OTA connections are closed, not aborted
    EXPECT_EQ(c->abortCalls, 0);
}

TEST_F(HttpClientQueueTest, OtaStreamedInSeveralPacketsReportsProgressThenSuccess) {
    AsyncClient* c = startOta(20000);
    ASSERT_NE(c, nullptr);
    c->fireData(std::string(5000, 'a')); // step = max(20000/50, 4096) = 4096
    c->fireData(std::string(5000, 'b'));
    c->fireData(std::string(10000, 'c'));
    loop();

    ASSERT_GE(log.count(), 3u);
    EXPECT_EQ(log.calls[0].code, 20000);
    EXPECT_EQ(log.calls[0].payload, "5000");
    EXPECT_EQ(log.calls[1].payload, "10000");
    EXPECT_EQ(log.last().code, 0);
    EXPECT_EQ(log.last().payload, "9999999");
    EXPECT_EQ(ota.written.size(), 20000u);
}

TEST_F(HttpClientQueueTest, OtaEndFailureReportsOtaFailedWithFlasherError) {
    ota.endResult = false;
    startOta(4, "ABCD");
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, kOtaFailed);
    EXPECT_EQ(log.last().payload, "fake ota error");
}

TEST_F(HttpClientQueueTest, OtaDisconnectWithoutAnyBytesReportsOtaFailed) {
    AsyncClient* c = startOta(1000);
    c->fireDisconnect();
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, kOtaFailed);
    EXPECT_EQ(ota.endCalls, 0); // nothing was written, nothing to finish
}

TEST_F(HttpClientQueueTest, OtaPrematureDisconnectFinishesPartialImage) {
    AsyncClient* c = startOta(1000, "partial");
    c->fireDisconnect();
    loop();
    // Pins current behaviour: end(true) is asked to accept the partial image; with the real
    // Update class the image verification is what rejects it.
    EXPECT_EQ(ota.endCalls, 1);
    EXPECT_TRUE(ota.lastEndEvenIfPartial);
}

TEST_F(HttpClientQueueTest, OtaBeginFailureIsReportedAsGenericError) {
    ota.beginResult = false;
    startOta(100, "abc");
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, kError); // not kOtaFailed: failure is routed through the Closing branch
}

TEST_F(HttpClientQueueTest, OtaTimeoutIsTwentySeconds) {
    EXPECT_TRUE(queue->addOta("http://fw.local/firmware.bin", log.callback()));
    loop();
    advanceAndLoop(HttpRequestContext::OTATimeout);
    loop();
    EXPECT_EQ(log.count(), 0u);
    advanceAndLoop(1);
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, kError);
}

TEST_F(HttpClientQueueTest, OtaWithoutInjectedFlasherUsesDefaultUpdate) {
    auto q = Queue::create(timer, dns); // no IOtaFlasher -> falls back to EspOtaFlasher / Update
    q->onNetworkConnectionChanged(true);
    EXPECT_TRUE(q->addOta("http://fw.local/firmware.bin", log.callback()));
    q->loop();
    AsyncClient* c = last();
    ASSERT_NE(c, nullptr);
    c->fireConnect();
    c->fireData("HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\nabc");
    q->loop();
    EXPECT_EQ(Update.beginCalls, 1);
    EXPECT_EQ(Update.lastBeginSize, 3u);
    EXPECT_EQ(Update.bytesWritten, 3u);
    EXPECT_EQ(Update.endCalls, 1);
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, 0);
}

TEST_F(HttpClientQueueTest, AddOtaRejectedWhileNetworkIsDown) {
    queue->onNetworkConnectionChanged(false);
    EXPECT_FALSE(queue->addOta("http://fw/x.bin", log.callback()));
}

TEST_F(HttpClientQueueTest, PrepareForOtaAbortsActiveRequestsAndDropsQueuedOnes) {
    httptest::CallbackLog active, queued;
    add("http://h/active", active);
    loop();
    AsyncClient* c = last();
    c->fireConnect();
    add("http://h/queued", queued);

    queue->prepareForOta();
    EXPECT_TRUE(queue->addOta("http://fw.local/firmware.bin", log.callback()));
    loop();

    ASSERT_EQ(active.count(), 1u);
    EXPECT_EQ(active.last().code, kError); // aborted from loop(), never from a TCP callback
    EXPECT_EQ(c->closeCalls, 1);
    EXPECT_EQ(queued.count(), 0u);            // removed without callback
    EXPECT_EQ(AsyncClient::createdCount, 2u); // only the OTA request was started in addition
}

TEST_F(HttpClientQueueTest, PrepareForOtaKeepsAlreadyQueuedOtaRequest) {
    EXPECT_TRUE(queue->addOta("http://fw.local/firmware.bin", log.callback()));
    add("http://h/other");
    queue->prepareForOta();
    loop();
    ASSERT_EQ(AsyncClient::createdCount, 1u);
    EXPECT_EQ(dns.hosts, std::vector<std::string>({"fw.local"}));
}

TEST_F(HttpClientQueueTest, PrepareForOtaDropsActiveCompleteResponse) {
    AsyncClient* c = startConnected();
    c->fireData(makeResponse("complete"));
    queue->prepareForOta();
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, kError);
}

TEST_F(HttpClientQueueTest, AfterFailedOtaTheQueueStaysInExclusiveMode) {
    // Pins current behaviour: there is no way to leave OTA mode again (only a reboot does).
    queue->prepareForOta();
    ota.beginResult = false;
    EXPECT_TRUE(queue->addOta("http://fw.local/firmware.bin", log.callback()));
    loop();
    AsyncClient* c = last();
    c->fireConnect();
    c->fireData("HTTP/1.1 200 OK\r\nContent-Length: 10\r\n\r\nabc");
    loop();
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(add("http://h/normal"), 0u);
}
