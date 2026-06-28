#include <gtest/gtest.h>
#include "../../../src/utils/HttpClient/http/HttpChunkedDecoder.hpp"

static const std::string HDR = "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n";
static const size_t BODY_OFF = HDR.size();

// ---- Completeness detection ------------------------------------------------

TEST(HttpChunkedDecoder, EmptyBodyNotComplete) {
    auto r = HttpChunkedDecoder::decode(HDR, BODY_OFF, false);
    EXPECT_FALSE(r.complete);
}

TEST(HttpChunkedDecoder, IncompleteChunkNotComplete) {
    // chunk size declared but data missing
    std::string resp = HDR + "5\r\nHel";
    auto r = HttpChunkedDecoder::decode(resp, BODY_OFF, false);
    EXPECT_FALSE(r.complete);
}

TEST(HttpChunkedDecoder, MissingTerminalChunk) {
    std::string resp = HDR + "5\r\nHello\r\n";
    auto r = HttpChunkedDecoder::decode(resp, BODY_OFF, false);
    EXPECT_FALSE(r.complete);
}

TEST(HttpChunkedDecoder, SingleChunkComplete) {
    std::string resp = HDR + "5\r\nHello\r\n0\r\n\r\n";
    auto r = HttpChunkedDecoder::decode(resp, BODY_OFF, false);
    EXPECT_TRUE(r.complete);
}

TEST(HttpChunkedDecoder, MultipleChunksComplete) {
    std::string resp = HDR + "3\r\nFoo\r\n4\r\nBarZ\r\n0\r\n\r\n";
    auto r = HttpChunkedDecoder::decode(resp, BODY_OFF, false);
    EXPECT_TRUE(r.complete);
}

TEST(HttpChunkedDecoder, MalformedChunkSizeNotComplete) {
    std::string resp = HDR + "ZZ\r\ndata\r\n";
    auto r = HttpChunkedDecoder::decode(resp, BODY_OFF, false);
    EXPECT_FALSE(r.complete);
}

// ---- JSON extraction -------------------------------------------

TEST(HttpChunkedDecoder, JsonExtractionOnlyWhenIsJsonTrue) {
    // Contains JSON in chunked body
    std::string resp = HDR + "7\r\n{\"k\":1}\r\n0\r\n\r\n";

    // isJson = false: no extraction
    auto r1 = HttpChunkedDecoder::decode(resp, BODY_OFF, false);
    EXPECT_TRUE(r1.complete);
    EXPECT_TRUE(r1.extractedBody.empty()); // Bug 3: no extraction for non-JSON

    // isJson = true: extraction
    auto r2 = HttpChunkedDecoder::decode(resp, BODY_OFF, true);
    EXPECT_TRUE(r2.complete);
    EXPECT_EQ(r2.extractedBody, "{\"k\":1}");
    EXPECT_EQ(r2.bodyStart, 0u);
}

TEST(HttpChunkedDecoder, JsonExtractionFindsOutermostBraces) {
    // Multiple chunks, JSON spread across them
    std::string resp = HDR + "4\r\n{\"k\"\r\n5\r\n:123}\r\n0\r\n\r\n";
    auto r = HttpChunkedDecoder::decode(resp, BODY_OFF, true);
    EXPECT_TRUE(r.complete);
    EXPECT_EQ(r.extractedBody, "{\"k\":123}");
}

TEST(HttpChunkedDecoder, NoJsonBracesLeavesBodyUnchanged) {
    // isJson = true but no { } in response → no extraction, bodyStart unchanged
    std::string resp = HDR + "5\r\nHello\r\n0\r\n\r\n";
    auto r = HttpChunkedDecoder::decode(resp, BODY_OFF, true);
    EXPECT_TRUE(r.complete);
    EXPECT_TRUE(r.extractedBody.empty());
    EXPECT_EQ(r.bodyStart, BODY_OFF);
}

// ---- Side-effect freedom ----------------------------------------

TEST(HttpChunkedDecoder, CalledTwiceReturnsSameResult) {
    std::string resp = HDR + "3\r\nabc\r\n0\r\n\r\n";
    auto r1 = HttpChunkedDecoder::decode(resp, BODY_OFF, false);
    auto r2 = HttpChunkedDecoder::decode(resp, BODY_OFF, false);
    EXPECT_EQ(r1.complete, r2.complete);
    EXPECT_EQ(r1.bodyStart, r2.bodyStart);
    // resp is unchanged after both calls
    EXPECT_TRUE(resp.find("3\r\nabc") != std::string::npos);
}
