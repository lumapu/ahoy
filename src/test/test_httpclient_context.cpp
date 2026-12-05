//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

// HttpRequestContext in isolation: a FakeTcp stands in for the connection and a
// FakeOta for the flash writer, so every handler can be driven byte by byte.
//
// * tests document known defects (see README, "HttpClient tests").

#include <gtest/gtest.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>

#include "helpers/HttpClientTestDoubles.hpp"
#include "utils/HttpClient/HttpRequestContext.hpp"

using httptest::makeChunk;
using httptest::makeResponse;
using State = HttpRequestContext::RequestState;

namespace {

class HttpRequestContextTest : public ::testing::Test {
protected:
    std::unique_ptr<HttpRequestContext> make(bool isOta = false, const std::string& url = "http://h/p",
                                             const std::string& auth = "",
                                             HttpClientRequest::AcceptType accept = HttpClientRequest::AcceptType::All,
                                             uint32_t requestId = 0) {
        auto conn = std::make_unique<httptest::FakeTcp>();
        tcp       = conn.get();
        HttpClientRequest req(url, auth, log.callback(), accept, isOta);
        req.id = requestId;
        return std::make_unique<HttpRequestContext>(std::move(conn), std::make_shared<SlotGuard>(&slots),
                                                    std::move(req), isOta ? &ota : nullptr);
    }

    static void feed(HttpRequestContext& c, const std::string& s, uint32_t now = 1000) {
        c.handleData(reinterpret_cast<const uint8_t*>(s.data()), s.size(), now);
    }

    static std::string body(const HttpRequestContext& c) { return c.response->substr(c.bodyStart); }

    httptest::CallbackLog log;
    httptest::FakeOta ota;
    httptest::FakeTcp* tcp = nullptr;
    std::atomic<uint8_t> slots {4};
};

} // namespace

// ---------------------------------------------------------------------------
// construction
// ---------------------------------------------------------------------------

TEST_F(HttpRequestContextTest, InitialStateIsRunningAndNotConnected) {
    auto c = make();
    EXPECT_EQ(c->state.load(), State::Running);
    EXPECT_FALSE(c->connected.load());
    EXPECT_FALSE(c->finalize.load());
    EXPECT_EQ(c->timeout.load(), 0u);
    EXPECT_EQ(c->httpCode, 0);
    EXPECT_FALSE(c->headerParsed);
    EXPECT_FALSE(c->responseComplete);
    EXPECT_FALSE(c->cancelled.load());
    ASSERT_NE(c->response, nullptr);
    EXPECT_TRUE(c->response->empty());
}

TEST_F(HttpRequestContextTest, UsesRequestIdWhenSet) {
    EXPECT_EQ(make(false, "http://h/p", "", HttpClientRequest::AcceptType::All, 77)->id, 77u);
}

TEST_F(HttpRequestContextTest, GeneratesConsecutiveIdsWhenRequestHasNone) {
    const uint32_t first  = make()->id;
    const uint32_t second = make()->id;
    EXPECT_EQ(second, first + 1);
}

TEST_F(HttpRequestContextTest, HoldsOneSlotUntilReleased) {
    auto c = make();
    EXPECT_EQ(slots.load(), 3);
    c->releaseSlot();
    EXPECT_EQ(slots.load(), 4);
    c->releaseSlot(); // second call is harmless
    EXPECT_EQ(slots.load(), 4);
}

TEST_F(HttpRequestContextTest, DestructionReturnsSlot) {
    {
        auto c = make();
        EXPECT_EQ(slots.load(), 3);
    }
    EXPECT_EQ(slots.load(), 4);
}

// ---------------------------------------------------------------------------
// connect / error / disconnect
// ---------------------------------------------------------------------------

TEST_F(HttpRequestContextTest, ConnectSendsGetRequest) {
    auto c = make(false, "http://h/p", "", HttpClientRequest::AcceptType::Json);
    c->handleConnect("meter.local", "/status", "");
    EXPECT_TRUE(c->connected.load());
    ASSERT_EQ(tcp->writes.size(), 1u);
    EXPECT_EQ(tcp->writes[0], "GET /status HTTP/1.1\r\nHost: meter.local\r\nUser-Agent: Ahoy\r\n"
                              "Accept: application/json\r\n\r\n");
}

TEST_F(HttpRequestContextTest, ConnectPrefersExplicitAuthOverUrlCredentials) {
    auto c = make(false, "http://h/p", "explicit:cred");
    c->handleConnect("h", "/", "fromurl:pw");
    ASSERT_EQ(tcp->writes.size(), 1u);
    EXPECT_NE(tcp->writes[0].find("Authorization: Basic ZXhwbGljaXQ6Y3JlZA==\r\n"), std::string::npos);
    EXPECT_EQ(tcp->writes[0].find("ZnJvbXVybDpwdw=="), std::string::npos);
}

TEST_F(HttpRequestContextTest, ConnectFallsBackToUrlCredentials) {
    auto c = make();
    c->handleConnect("h", "/", "user:pass");
    ASSERT_EQ(tcp->writes.size(), 1u);
    EXPECT_NE(tcp->writes[0].find("Authorization: Basic dXNlcjpwYXNz\r\n"), std::string::npos);
}

TEST_F(HttpRequestContextTest, ConnectWithoutAnyCredentialsSendsNoAuthHeader) {
    auto c = make();
    c->handleConnect("h", "/", "");
    ASSERT_EQ(tcp->writes.size(), 1u);
    EXPECT_EQ(tcp->writes[0].find("Authorization"), std::string::npos);
}

TEST_F(HttpRequestContextTest, ConnectAfterCloseDoesNotWriteButMarksConnected) {
    auto c   = make();
    c->state = State::Closing;
    c->handleConnect("h", "/", "");
    EXPECT_TRUE(tcp->writes.empty());
    EXPECT_TRUE(c->connected.load()); // needed so the queue closes the socket properly
}

TEST_F(HttpRequestContextTest, ErrorMovesToClosing) {
    auto c = make();
    c->handleError(-8);
    EXPECT_EQ(c->state.load(), State::Closing);
}

TEST_F(HttpRequestContextTest, DisconnectBeforeConnectIsAnError) {
    auto c = make();
    c->handleDisconnect();
    EXPECT_EQ(c->state.load(), State::Closing);
    EXPECT_FALSE(c->finalize.load());
}

TEST_F(HttpRequestContextTest, DisconnectAfterConnectFinalizes) {
    auto c = make();
    c->handleConnect("h", "/", "");
    c->handleDisconnect();
    EXPECT_EQ(c->state.load(), State::Running);
    EXPECT_TRUE(c->finalize.load());
}

TEST_F(HttpRequestContextTest, DisconnectIsIgnoredOnceNoLongerRunning) {
    auto c = make();
    c->handleConnect("h", "/", "");
    c->state = State::Done;
    c->handleDisconnect();
    EXPECT_EQ(c->state.load(), State::Done);
    EXPECT_FALSE(c->finalize.load());
}

// ---------------------------------------------------------------------------
// plain (Content-Length) responses
// ---------------------------------------------------------------------------

TEST_F(HttpRequestContextTest, CompleteResponseInSinglePacket) {
    auto c                  = make();
    const std::string data = makeResponse("{\"power\":12}");
    feed(*c, data);

    EXPECT_TRUE(c->headerParsed);
    EXPECT_TRUE(c->responseComplete);
    EXPECT_EQ(c->httpCode, 200);
    EXPECT_EQ(body(*c), "{\"power\":12}");
    EXPECT_TRUE(c->finalize.load());
    ASSERT_EQ(tcp->acks.size(), 1u);
    EXPECT_EQ(tcp->acks[0], data.size());
    EXPECT_EQ(tcp->ackLaterCalls, 0);
}

TEST_F(HttpRequestContextTest, BodySplitAcrossPackets) {
    auto c                  = make();
    const std::string full = makeResponse("0123456789");
    const size_t headerLen = full.find("\r\n\r\n") + 4;

    feed(*c, full.substr(0, headerLen + 4));
    EXPECT_TRUE(c->headerParsed);
    EXPECT_FALSE(c->responseComplete);
    EXPECT_FALSE(c->finalize.load());
    EXPECT_TRUE(tcp->acks.empty());

    feed(*c, full.substr(headerLen + 4));
    EXPECT_TRUE(c->responseComplete);
    EXPECT_TRUE(c->finalize.load());
    EXPECT_EQ(body(*c), "0123456789");
}

TEST_F(HttpRequestContextTest, HeadersSplitAcrossPackets) {
    auto c                  = make();
    const std::string full = makeResponse("abc");

    feed(*c, full.substr(0, 20));
    EXPECT_FALSE(c->headerParsed);
    EXPECT_FALSE(c->finalize.load());

    feed(*c, full.substr(20));
    EXPECT_TRUE(c->headerParsed);
    EXPECT_TRUE(c->responseComplete);
    EXPECT_EQ(body(*c), "abc");
}

TEST_F(HttpRequestContextTest, ByteWiseDeliveryYieldsSameResult) {
    auto c                  = make();
    const std::string full = makeResponse("hello world");
    for (char ch : full) feed(*c, std::string(1, ch));
    EXPECT_TRUE(c->responseComplete);
    EXPECT_EQ(c->httpCode, 200);
    EXPECT_EQ(body(*c), "hello world");
}

TEST_F(HttpRequestContextTest, NonSuccessStatusIsStillACompleteResponse) {
    auto c = make();
    feed(*c, makeResponse("nope", "", 404, "Not Found"));
    EXPECT_TRUE(c->responseComplete);
    EXPECT_EQ(c->httpCode, 404);
    EXPECT_EQ(body(*c), "nope");
}

TEST_F(HttpRequestContextTest, ZeroContentLengthCompletesWithEmptyBody) {
    auto c = make();
    feed(*c, makeResponse("", "", 204, "No Content"));
    EXPECT_TRUE(c->responseComplete);
    EXPECT_EQ(c->httpCode, 204);
    EXPECT_TRUE(body(*c).empty());
    EXPECT_TRUE(c->finalize.load());
}

TEST_F(HttpRequestContextTest, ResponseWithoutLengthWaitsForDisconnectAndKeepsBody) {
    auto c = make();
    c->handleConnect("h", "/", "");
    feed(*c, "HTTP/1.0 200 OK\r\n\r\npart1,");
    EXPECT_FALSE(c->finalize.load());
    feed(*c, "part2");
    EXPECT_FALSE(c->finalize.load());
    c->handleDisconnect();
    EXPECT_TRUE(c->finalize.load());
    EXPECT_TRUE(c->responseComplete);
    EXPECT_EQ(body(*c), "part1,part2");
}

TEST_F(HttpRequestContextTest, DisconnectBeforeHeadersAreCompleteStaysIncomplete) {
    auto c = make();
    c->handleConnect("h", "/", "");
    feed(*c, "HTTP/1.0 200 OK\r\nContent-Ty");
    c->handleDisconnect();
    EXPECT_TRUE(c->finalize.load());
    EXPECT_FALSE(c->responseComplete);
}

TEST_F(HttpRequestContextTest, BodylessStatusWithoutLengthCompletesImmediately) {
    for (int code : {204, 304, 100}) {
        auto c = make();
        feed(*c, "HTTP/1.1 " + std::to_string(code) + " X\r\n\r\n");
        EXPECT_TRUE(c->responseComplete) << code;
        EXPECT_TRUE(c->finalize.load()) << code;
    }
}

TEST_F(HttpRequestContextTest, ExtraBytesBeyondContentLengthAreKept) {
    auto c = make();
    feed(*c, makeResponse("abc") + "TRAILING");
    EXPECT_TRUE(c->responseComplete);
    EXPECT_EQ(body(*c), "abcTRAILING"); // body is not trimmed to Content-Length
}

TEST_F(HttpRequestContextTest, DataIsIgnoredWhenNotRunning) {
    auto c   = make();
    c->state = State::Closing;
    feed(*c, makeResponse("abc"));
    EXPECT_TRUE(c->response->empty());
    EXPECT_FALSE(c->finalize.load());
    EXPECT_TRUE(tcp->acks.empty());
}

TEST_F(HttpRequestContextTest, ResponseExactlyAtLimitIsAcceptedOneByteMoreCloses) {
    auto c = make();
    feed(*c, std::string(HttpRequestContext::MaxResponseSize, 'x')); // no header terminator -> just buffered
    EXPECT_EQ(c->state.load(), State::Running);
    EXPECT_EQ(c->response->size(), HttpRequestContext::MaxResponseSize);

    feed(*c, "y");
    EXPECT_EQ(c->state.load(), State::Closing);
    EXPECT_EQ(c->response->size(), HttpRequestContext::MaxResponseSize); // oversize chunk not appended
}

TEST_F(HttpRequestContextTest, LargeBodyWithinLimitCompletes) {
    auto c = make();
    feed(*c, makeResponse(std::string(60 * 1024, 'a')));
    EXPECT_TRUE(c->responseComplete);
    EXPECT_EQ(body(*c).size(), 60u * 1024u);
}

TEST_F(HttpRequestContextTest, NonChunkedPartialDataDoesNotRefreshTimeout) {
    auto c                  = make();
    const std::string full = makeResponse("0123456789");
    c->timeout.store(5000);
    feed(*c, full.substr(0, full.size() - 3), 4000);
    EXPECT_EQ(c->timeout.load(), 5000u); // total budget, not an inactivity timeout
}

// ---------------------------------------------------------------------------
// chunked responses
// ---------------------------------------------------------------------------

TEST_F(HttpRequestContextTest, ChunkedResponseCompleteInOnePacket) {
    auto c = make();
    feed(*c, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n" + makeChunk("hello") + "0\r\n\r\n");
    EXPECT_TRUE(c->isChunked);
    EXPECT_TRUE(c->responseComplete);
    EXPECT_EQ(*c->response, "hello"); // raw chunk framing replaced by the decoded body
    EXPECT_EQ(c->bodyStart, 0u);
    EXPECT_TRUE(c->finalize.load());
    EXPECT_EQ(tcp->acks.size(), 1u);
}

TEST_F(HttpRequestContextTest, ChunkedPartialPacketsDeferAckAndRefreshTimeout) {
    auto c = make();
    feed(*c, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n" + makeChunk("hel"), 2000);
    EXPECT_FALSE(c->responseComplete);
    EXPECT_FALSE(c->finalize.load());
    EXPECT_EQ(tcp->ackLaterCalls, 1);
    EXPECT_TRUE(tcp->acks.empty());
    EXPECT_EQ(c->timeout.load(), 2000u + HttpRequestContext::HttpResponseTimeout);

    feed(*c, makeChunk("lo") + "0\r\n\r\n", 3000);
    EXPECT_TRUE(c->responseComplete);
    EXPECT_EQ(*c->response, "hello");
    EXPECT_TRUE(c->finalize.load());
}

TEST_F(HttpRequestContextTest, ChunkedHeaderOnlyPacketDefersAck) {
    auto c = make();
    feed(*c, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n", 500);
    EXPECT_TRUE(c->headerParsed);
    EXPECT_FALSE(c->responseComplete);
    EXPECT_EQ(tcp->ackLaterCalls, 1);
}

TEST_F(HttpRequestContextTest, ChunkedJsonIsTrimmedToOutermostObject) {
    auto c = make();
    feed(*c, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\nContent-Type: application/json\r\n\r\n" +
                 makeChunk("\n  {\"a\":1}\n") + "0\r\n\r\n");
    EXPECT_TRUE(c->responseComplete);
    EXPECT_EQ(*c->response, "{\"a\":1}");
}

TEST_F(HttpRequestContextTest, ChunkedEmptyBodyCompletes) {
    auto c = make();
    feed(*c, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n0\r\n\r\n");
    EXPECT_TRUE(c->responseComplete);
    EXPECT_TRUE(c->response->empty());
}

// ---------------------------------------------------------------------------
// isResponseComplete / parseHeaders helpers
// ---------------------------------------------------------------------------

TEST_F(HttpRequestContextTest, ParseHeadersIsIdempotent) {
    auto c = make();
    feed(*c, "HTTP/1.1 200 OK\r\nContent-Length: 50\r\n\r\n");
    ASSERT_TRUE(c->headerParsed);
    c->httpCode = 999; // would be overwritten on a re-parse
    EXPECT_TRUE(c->parseHeaders());
    EXPECT_EQ(c->httpCode, 999);
}

TEST_F(HttpRequestContextTest, IsResponseCompleteIsFalseBeforeHeaders) {
    auto c = make();
    EXPECT_FALSE(c->parseHeaders());
    EXPECT_FALSE(c->isResponseComplete());
}

// ---------------------------------------------------------------------------
// OTA
// ---------------------------------------------------------------------------

namespace {
std::string otaHeaders(size_t contentLength) {
    return "HTTP/1.1 200 OK\r\nContent-Length: " + std::to_string(contentLength) + "\r\n\r\n";
}
} // namespace

TEST_F(HttpRequestContextTest, OtaFirstPacketWithHeadersAndBodyStartsFlashing) {
    auto c                = make(true);
    const std::string pkt = otaHeaders(100) + std::string(10, 'a');
    feed(*c, pkt, 1000);

    EXPECT_EQ(ota.beginCalls, 1);
    EXPECT_EQ(ota.lastBeginSize, 100u);
    EXPECT_EQ(ota.written, std::string(10, 'a'));
    EXPECT_EQ(c->otaBytes, 10u);
    EXPECT_TRUE(c->response->empty()); // header buffer released
    EXPECT_EQ(c->timeout.load(), 1000u + HttpRequestContext::OTATimeout);
    ASSERT_EQ(tcp->acks.size(), 1u);
    EXPECT_EQ(tcp->acks[0], pkt.size()); // first packet is acked in full
    EXPECT_FALSE(c->finalize.load());
}

TEST_F(HttpRequestContextTest, OtaFirstPacketWithHeadersOnly) {
    auto c = make(true);
    feed(*c, otaHeaders(100));
    EXPECT_EQ(ota.beginCalls, 1);
    EXPECT_TRUE(ota.writeSizes.empty());
    EXPECT_EQ(c->otaBytes, 0u);
    EXPECT_EQ(tcp->acks.size(), 1u);
}

TEST_F(HttpRequestContextTest, OtaHeadersSplitAcrossPacketsWritesOnlyBodyBytes) {
    auto c                  = make(true);
    const std::string head = otaHeaders(100);

    feed(*c, head.substr(0, 15)); // incomplete headers
    EXPECT_EQ(ota.beginCalls, 0);
    EXPECT_FALSE(c->headerParsed);

    feed(*c, head.substr(15) + "BODY");
    EXPECT_EQ(ota.beginCalls, 1);
    EXPECT_EQ(ota.written, "BODY");
    EXPECT_EQ(c->otaBytes, 4u);
}

TEST_F(HttpRequestContextTest, OtaUnknownContentLengthUsesUnboundedBegin) {
    auto c = make(true);
    feed(*c, "HTTP/1.1 200 OK\r\n\r\nXYZ");
    EXPECT_EQ(ota.lastBeginSize, 0xFFFFFFFFu);
    EXPECT_EQ(ota.written, "XYZ");
}

TEST_F(HttpRequestContextTest, OtaRejectsRedirectsAndServerErrors) {
    for (int code : {301, 404, 500}) {
        auto c = make(true);
        feed(*c, makeResponse("x", "", code, "Err"));
        EXPECT_EQ(c->state.load(), State::Closing) << code;
    }
    EXPECT_EQ(ota.beginCalls, 0);
}

TEST_F(HttpRequestContextTest, OtaCompleteInFirstPacketFinalizes) {
    auto c = make(true);
    feed(*c, otaHeaders(4) + "ABCD");
    EXPECT_EQ(c->otaBytes, 4u);
    EXPECT_TRUE(c->finalize.load());
}

TEST_F(HttpRequestContextTest, OtaBeginFailureClosesWithoutWriting) {
    ota.beginResult = false;
    auto c          = make(true);
    feed(*c, otaHeaders(100) + "ABC");
    EXPECT_EQ(c->state.load(), State::Closing);
    EXPECT_TRUE(ota.writeSizes.empty());
    EXPECT_TRUE(tcp->acks.empty());
}

TEST_F(HttpRequestContextTest, OtaWithoutFlasherCloses) {
    auto c = make(true);
    c->ota = nullptr;
    feed(*c, otaHeaders(100) + "ABC");
    EXPECT_EQ(c->state.load(), State::Closing);
}

TEST_F(HttpRequestContextTest, OtaShortWriteInFirstPacketCloses) {
    ota.writeLimit = 2;
    auto c         = make(true);
    feed(*c, otaHeaders(100) + "ABCDE");
    EXPECT_EQ(c->state.load(), State::Closing);
}

TEST_F(HttpRequestContextTest, OtaShortWriteInLaterPacketCloses) {
    auto c = make(true);
    feed(*c, otaHeaders(100));
    ota.writeLimit = 3;
    feed(*c, "ABCDEF");
    EXPECT_EQ(c->state.load(), State::Closing);
}

TEST_F(HttpRequestContextTest, OtaFlasherLostAfterFirstPacketCloses) {
    auto c = make(true);
    feed(*c, otaHeaders(100));
    c->ota = nullptr;
    feed(*c, "ABC");
    EXPECT_EQ(c->state.load(), State::Closing);
}

TEST_F(HttpRequestContextTest, OtaAckPacingDefersSmallChunksAndFlushesAtThreshold) {
    auto c = make(true);
    feed(*c, otaHeaders(200000)); // first packet: acked immediately
    ASSERT_EQ(tcp->acks.size(), 1u);

    const std::string chunk(1000, 'x');
    for (int i = 0; i < 4; ++i) feed(*c, chunk); // 4000 bytes pending < 4096
    EXPECT_EQ(tcp->ackLaterCalls, 4);
    EXPECT_EQ(tcp->acks.size(), 1u);

    feed(*c, chunk); // 5000 >= 4096 -> flush everything that is pending
    ASSERT_EQ(tcp->acks.size(), 2u);
    EXPECT_EQ(tcp->acks[1], 5000u);
    EXPECT_EQ(c->pendingAckBytes, 0u);

    feed(*c, chunk);
    EXPECT_EQ(tcp->ackLaterCalls, 5); // counting restarts after the flush
    EXPECT_EQ(c->otaBytes, 6000u);
}

TEST_F(HttpRequestContextTest, OtaAckPacingFlushesExactlyAtThreshold) {
    auto c = make(true);
    feed(*c, otaHeaders(200000));
    feed(*c, std::string(HttpRequestContext::OtaAckPacingBytes - 1, 'x'));
    EXPECT_EQ(tcp->ackLaterCalls, 1); // one byte short: still deferred
    EXPECT_EQ(tcp->acks.size(), 1u);

    feed(*c, "x"); // pending == 4096 exactly
    ASSERT_EQ(tcp->acks.size(), 2u);
    EXPECT_EQ(tcp->acks[1], HttpRequestContext::OtaAckPacingBytes);
}

TEST_F(HttpRequestContextTest, OtaLaterPacketsRefreshTimeout) {
    auto c = make(true);
    feed(*c, otaHeaders(100000), 1000);
    feed(*c, std::string(100, 'x'), 9000);
    EXPECT_EQ(c->timeout.load(), 9000u + HttpRequestContext::OTATimeout);
}

TEST_F(HttpRequestContextTest, OtaFinalPacketFlushesPendingAckAndFinalizes) {
    auto c = make(true);
    feed(*c, otaHeaders(1500));
    feed(*c, std::string(1000, 'a')); // pending 1000 -> ackLater
    EXPECT_EQ(tcp->ackLaterCalls, 1);

    feed(*c, std::string(500, 'b')); // completes the image
    EXPECT_TRUE(c->finalize.load());
    EXPECT_EQ(c->otaBytes, 1500u);
    ASSERT_EQ(tcp->acks.size(), 2u);
    EXPECT_EQ(tcp->acks[1], 1500u); // nothing left un-acked before close
    EXPECT_EQ(c->pendingAckBytes, 0u);
}

TEST_F(HttpRequestContextTest, OtaReportsProgressInSteps) {
    auto c = make(true);
    feed(*c, otaHeaders(200000)); // step = max(200000/50, 4096) = 4096
    const std::string chunk(1000, 'x');
    for (int i = 0; i < 4; ++i) feed(*c, chunk);
    EXPECT_EQ(log.count(), 0u); // 4000 < step

    feed(*c, chunk); // 5000 >= 4096
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, 200000);       // callback code carries the total size
    EXPECT_EQ(log.last().payload, "5000");    // payload carries bytes written so far

    for (int i = 0; i < 3; ++i) feed(*c, chunk);
    EXPECT_EQ(log.count(), 1u); // 3000 more < step
    feed(*c, chunk);            // 4000 more < 4096 ...
    EXPECT_EQ(log.count(), 1u);
    feed(*c, chunk);            // 5000 more >= 4096
    EXPECT_EQ(log.count(), 2u);
    EXPECT_EQ(log.last().payload, "10000");
}

TEST_F(HttpRequestContextTest, OtaProgressStepIsTwoPercentForLargeImages) {
    auto c = make(true);
    feed(*c, otaHeaders(1000000)); // step = 20000
    feed(*c, std::string(19999, 'x'));
    EXPECT_EQ(log.count(), 0u);
    feed(*c, "x");
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().payload, "20000");
}

TEST_F(HttpRequestContextTest, OtaUnknownLengthReportsEvery32K) {
    auto c = make(true);
    feed(*c, "HTTP/1.1 200 OK\r\n\r\n");
    feed(*c, std::string(32767, 'x'));
    EXPECT_EQ(log.count(), 0u);
    feed(*c, "x");
    ASSERT_EQ(log.count(), 1u);
    EXPECT_EQ(log.last().code, 0);
    EXPECT_EQ(log.last().payload, "32768");
}

TEST_F(HttpRequestContextTest, NonOtaRequestNeverTouchesFlasher) {
    auto c = make(false);
    c->ota = &ota; // even if one were attached
    feed(*c, makeResponse("abc"));
    EXPECT_EQ(ota.beginCalls, 0);
    EXPECT_TRUE(ota.writeSizes.empty());
}


// handleOtaData never looks at the HTTP status. A 404/301/500 page is streamed into
// the flash writer; today only Update's magic-byte check on the first byte saves the
// device. The status should be validated before ota->begin().
TEST_F(HttpRequestContextTest, OtaRejectsNonSuccessStatusBeforeFlashing) {
    auto c = make(true);
    feed(*c, makeResponse("<html>not found</html>", "", 404, "Not Found"));
    EXPECT_EQ(ota.beginCalls, 0);
    EXPECT_TRUE(ota.writeSizes.empty());
    EXPECT_EQ(c->state.load(), State::Closing);
}

// The comment in HttpRequestContext says "No Content-Length: complete when
// connection closes", but the context completes as soon as the headers are in. A
// close-delimited body (HTTP/1.0 style) that arrives in a later packet is lost.
TEST_F(HttpRequestContextTest, CloseDelimitedBodyWaitsForDisconnect) {
    auto c = make();
    c->handleConnect("h", "/", "");
    feed(*c, "HTTP/1.0 200 OK\r\nContent-Type: text/plain\r\n\r\n");
    EXPECT_FALSE(c->finalize.load()); // must keep waiting for the body

    feed(*c, "late body");
    c->handleDisconnect();
    EXPECT_TRUE(c->responseComplete);
    EXPECT_EQ(body(*c), "late body");
}
