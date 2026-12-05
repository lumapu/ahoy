//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

// Pure protocol logic of utils/HttpClient: URL parser, header parser, chunked
// decoder, request builder, SlotGuard and BufferStream. No platform mocks needed
// except mbedtls/base64.h and Stream.h.

#include <gtest/gtest.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>

#include "utils/HttpClient/HttpClientBufferStream.hpp"
#include "utils/HttpClient/http/HttpChunkedDecoder.hpp"
#include "utils/HttpClient/http/HttpHeaderParser.hpp"
#include "utils/HttpClient/http/HttpRequestBuilder.hpp"
#include "utils/HttpClient/http/HttpTypes.hpp"
#include "utils/HttpClient/http/HttpUrlParser.hpp"

// ============================================================================
// HttpUrlParser
// ============================================================================

TEST(HttpUrlParserTest, HostOnlyUsesDefaultPortAndRootPath) {
    auto url = HttpUrlParser::parse("http://example.com");
    ASSERT_TRUE(url.has_value());
    EXPECT_EQ(url->scheme, "http");
    EXPECT_EQ(url->host, "example.com");
    EXPECT_EQ(url->port, 80);
    EXPECT_EQ(url->path, "/");
    EXPECT_TRUE(url->userpass.empty());
}

TEST(HttpUrlParserTest, ParsesHostPortAndPathWithQuery) {
    auto url = HttpUrlParser::parse("http://192.168.1.10:8080/rpc/Shelly.GetStatus?id=0");
    ASSERT_TRUE(url.has_value());
    EXPECT_EQ(url->host, "192.168.1.10");
    EXPECT_EQ(url->port, 8080);
    EXPECT_EQ(url->path, "/rpc/Shelly.GetStatus?id=0");
}

TEST(HttpUrlParserTest, HostWithTrailingSlashHasRootPath) {
    auto url = HttpUrlParser::parse("http://meter.local/");
    ASSERT_TRUE(url.has_value());
    EXPECT_EQ(url->host, "meter.local");
    EXPECT_EQ(url->path, "/");
}

TEST(HttpUrlParserTest, ExtractsUserInfoFromUrl) {
    auto url = HttpUrlParser::parse("http://user:secret@meter.local/status");
    ASSERT_TRUE(url.has_value());
    EXPECT_EQ(url->userpass, "user:secret");
    EXPECT_EQ(url->host, "meter.local");
    EXPECT_EQ(url->path, "/status");
}

TEST(HttpUrlParserTest, UserInfoCombinedWithPort) {
    auto url = HttpUrlParser::parse("http://u:p@host:81/x");
    ASSERT_TRUE(url.has_value());
    EXPECT_EQ(url->userpass, "u:p");
    EXPECT_EQ(url->host, "host");
    EXPECT_EQ(url->port, 81);
    EXPECT_EQ(url->path, "/x");
}

TEST(HttpUrlParserTest, PortBoundaries) {
    EXPECT_EQ(HttpUrlParser::parse("http://h:1/")->port, 1);
    EXPECT_EQ(HttpUrlParser::parse("http://h:65535/")->port, 65535);
}

TEST(HttpUrlParserTest, OnlyPlainHttpIsSupported) {
    EXPECT_FALSE(HttpUrlParser::parse("https://example.com/").has_value());
    EXPECT_FALSE(HttpUrlParser::parse("ftp://example.com/").has_value());
    EXPECT_FALSE(HttpUrlParser::parse("example.com/path").has_value());
    EXPECT_FALSE(HttpUrlParser::parse("").has_value());
    EXPECT_FALSE(HttpUrlParser::parse("http:/example.com").has_value());
}

TEST(HttpUrlParserTest, SchemeMatchIsCaseSensitive) {
    // Documents current behaviour: "HTTP://" is rejected.
    EXPECT_FALSE(HttpUrlParser::parse("HTTP://example.com/").has_value());
}

TEST(HttpUrlParserTest, EmptyHostIsRejected) {
    EXPECT_FALSE(HttpUrlParser::parse("http:///path").has_value());
    EXPECT_FALSE(HttpUrlParser::parse("http://:80/").has_value());
}

TEST(HttpUrlParserTest, EmptyPortKeepsDefault) {
    auto url = HttpUrlParser::parse("http://host:/x");
    ASSERT_TRUE(url.has_value());
    EXPECT_EQ(url->port, 80);
    EXPECT_EQ(url->host, "host");
}

TEST(HttpUrlParserTest, FragmentIsNotSent) {
    EXPECT_EQ(HttpUrlParser::parse("http://h/p?x=1#frag")->path, "/p?x=1");
    EXPECT_EQ(HttpUrlParser::parse("http://h#frag")->path, "/");
    EXPECT_EQ(HttpUrlParser::parse("http://h")->host, "h");
}

TEST(HttpUrlParserTest, UserInfoWithQueryContainingAtSign) {
    auto url = HttpUrlParser::parse("http://u:p@host/a?m=x@y");
    ASSERT_TRUE(url.has_value());
    EXPECT_EQ(url->userpass, "u:p");
    EXPECT_EQ(url->host, "host");
    EXPECT_EQ(url->path, "/a?m=x@y");
}

// --- regression tests for defects that have been fixed --------------------------

// '@' is searched in the whole remainder, so an '@' in path/query is mistaken for
// the user-info delimiter and the host becomes garbage.
TEST(HttpUrlParserTest, AtSignInQueryIsNotUserInfo) {
    auto url = HttpUrlParser::parse("http://host/path?mail=a@b.c");
    ASSERT_TRUE(url.has_value());
    EXPECT_EQ(url->host, "host");
    EXPECT_TRUE(url->userpass.empty());
    EXPECT_EQ(url->path, "/path?mail=a@b.c");
}

// Without a '/' before '?' the query ends up in the host name.
TEST(HttpUrlParserTest, QueryWithoutPathSeparatesHost) {
    auto url = HttpUrlParser::parse("http://host?x=1");
    ASSERT_TRUE(url.has_value());
    EXPECT_EQ(url->host, "host");
    EXPECT_EQ(url->path, "/?x=1");
}

// atoi() + cast: "abc" -> port 0, 99999 -> 34463. Invalid ports should be rejected.
TEST(HttpUrlParserTest, InvalidPortIsRejected) {
    EXPECT_FALSE(HttpUrlParser::parse("http://host:abc/").has_value());
    EXPECT_FALSE(HttpUrlParser::parse("http://host:99999/").has_value());
    EXPECT_FALSE(HttpUrlParser::parse("http://host:0/").has_value());
}

// ============================================================================
// HttpHeaderParser
// ============================================================================

TEST(HttpHeaderParserTest, ReturnsNulloptUntilHeadersAreComplete) {
    EXPECT_FALSE(HttpHeaderParser::tryParse("").has_value());
    EXPECT_FALSE(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\n").has_value());
    EXPECT_FALSE(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r").has_value());
    EXPECT_TRUE(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\n\r\n").has_value());
}

TEST(HttpHeaderParserTest, ParsesStatusLengthAndContentType) {
    auto h = HttpHeaderParser::tryParse(
        "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 42\r\n\r\n{\"a\":1}");
    ASSERT_TRUE(h.has_value());
    EXPECT_EQ(h->httpCode, 200);
    EXPECT_EQ(h->contentLength, 42u);
    EXPECT_TRUE(h->isJson);
    EXPECT_FALSE(h->isChunked);
    EXPECT_FALSE(h->connectionClose);
}

TEST(HttpHeaderParserTest, ParsesVariousStatusCodes) {
    EXPECT_EQ(HttpHeaderParser::tryParse("HTTP/1.1 404 Not Found\r\n\r\n")->httpCode, 404);
    EXPECT_EQ(HttpHeaderParser::tryParse("HTTP/1.0 500 Internal Server Error\r\n\r\n")->httpCode, 500);
    EXPECT_EQ(HttpHeaderParser::tryParse("HTTP/1.1 204 No Content\r\n\r\n")->httpCode, 204);
}

TEST(HttpHeaderParserTest, MalformedStatusLineYieldsZero) {
    EXPECT_EQ(HttpHeaderParser::tryParse("garbage\r\n\r\n")->httpCode, 0);
    EXPECT_EQ(HttpHeaderParser::tryParse("HTTP/1.1\r\n\r\n")->httpCode, 0);
    EXPECT_EQ(HttpHeaderParser::tryParse("HTTP/1.1 abc OK\r\n\r\n")->httpCode, 0);
    EXPECT_EQ(HttpHeaderParser::tryParse("HTTP/1.1 20x OK\r\n\r\n")->httpCode, 0);
    // status line without reason phrase (no second space) is not recognised
    EXPECT_EQ(HttpHeaderParser::tryParse("HTTP/1.1 200\r\n\r\n")->httpCode, 0);
}

TEST(HttpHeaderParserTest, ContentLengthEdgeCases) {
    EXPECT_EQ(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\n\r\n")->contentLength, 0u);
    EXPECT_EQ(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n")->contentLength, 0u);
    EXPECT_EQ(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\nContent-Length:7\r\n\r\n")->contentLength, 7u);
    EXPECT_EQ(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\nContent-Length: \t 9\r\n\r\n")->contentLength, 9u);
    EXPECT_EQ(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\nContent-Length: abc\r\n\r\n")->contentLength, 0u);
    EXPECT_EQ(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\nContent-Length: -5\r\n\r\n")->contentLength, 0u);
    EXPECT_EQ(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\nContent-Length: 99999999999999999999999\r\n\r\n")->contentLength, 0u);
}

TEST(HttpHeaderParserTest, ContentLengthInMiddleOfHeaderBlock) {
    auto h = HttpHeaderParser::tryParse(
        "HTTP/1.1 200 OK\r\nServer: x\r\nContent-Length: 123\r\nX-Other: y\r\n\r\n");
    ASSERT_TRUE(h.has_value());
    EXPECT_EQ(h->contentLength, 123u);
}

TEST(HttpHeaderParserTest, HasContentLengthDistinguishesMissingFromZero) {
    EXPECT_FALSE(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\n\r\n")->hasContentLength);
    EXPECT_TRUE(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n")->hasContentLength);
    EXPECT_FALSE(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\nContent-Length: abc\r\n\r\n")->hasContentLength);
}

TEST(HttpHeaderParserTest, ContentTypeParametersAreIgnored) {
    EXPECT_TRUE(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\nContent-Type: application/json;charset=utf-8\r\n\r\n")->isJson);
    EXPECT_TRUE(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\nContent-Type: application/json \r\n\r\n")->isJson);
    EXPECT_FALSE(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\nContent-Type: application/jsonx; a=b\r\n\r\n")->isJson);
}

TEST(HttpHeaderParserTest, ChunkedTransferEncoding) {
    auto h = HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n");
    ASSERT_TRUE(h.has_value());
    EXPECT_TRUE(h->isChunked);
    EXPECT_EQ(h->contentLength, 0u);
}

TEST(HttpHeaderParserTest, ChunkedValueIsMatchedCaseInsensitively) {
    EXPECT_TRUE(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\nTransfer-Encoding: Chunked\r\n\r\n")->isChunked);
    EXPECT_FALSE(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\nTransfer-Encoding: gzip\r\n\r\n")->isChunked);
}

TEST(HttpHeaderParserTest, ConnectionCloseDetected) {
    EXPECT_TRUE(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n")->connectionClose);
    EXPECT_TRUE(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\nConnection:Close\r\n\r\n")->connectionClose);
    EXPECT_FALSE(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\nConnection: keep-alive\r\n\r\n")->connectionClose);
}

TEST(HttpHeaderParserTest, ConnectionCloseIsIgnoredForChunkedResponses) {
    auto h = HttpHeaderParser::tryParse(
        "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\nConnection: close\r\n\r\n");
    ASSERT_TRUE(h.has_value());
    EXPECT_TRUE(h->isChunked);
    EXPECT_FALSE(h->connectionClose);
}

TEST(HttpHeaderParserTest, JsonContentTypeValueIsCaseInsensitive) {
    EXPECT_TRUE(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\nContent-Type: Application/JSON\r\n\r\n")->isJson);
    EXPECT_FALSE(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n")->isJson);
    EXPECT_FALSE(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\n\r\n")->isJson);
}

TEST(HttpHeaderParserTest, OnlyHeaderBlockIsInspectedNotTheBody) {
    auto h = HttpHeaderParser::tryParse(
        "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nContent-Length: 999\r\nTransfer-Encoding: chunked\r\n");
    ASSERT_TRUE(h.has_value());
    EXPECT_EQ(h->contentLength, 5u);
    EXPECT_FALSE(h->isChunked);
}

TEST(HttpHeaderParserDetailTest, ValueEqualsHandlesMissingHeaderAndMissingCr) {
    using namespace HttpHeaderParser::detail;
    EXPECT_FALSE(valueEquals("abc", std::string::npos, "abc"));
    EXPECT_TRUE(valueEquals("Connection: close", 12, "close")); // no trailing \r -> up to end
    EXPECT_FALSE(valueEquals("Connection: close\r\n", 12, "clos"));
}

TEST(HttpHeaderParserDetailTest, FindValueStartSkipsSpacesAndTabs) {
    using namespace HttpHeaderParser::detail;
    const std::string h = "A: 1\r\nContent-Length: \t 12\r\n";
    const size_t pos    = findValueStart(h, "Content-Length:");
    ASSERT_NE(pos, std::string::npos);
    EXPECT_EQ(h[pos], '1');
    EXPECT_EQ(findValueStart(h, "Missing:"), std::string::npos);
}

// --- regression tests for defects that have been fixed --------------------------

// RFC 7230 3.2: header field names are case-insensitive. Servers that send
// lower-case names (HTTP/2 style proxies, some embedded stacks) are not understood,
// which makes the response look "complete" after the first packet.
TEST(HttpHeaderParserTest, HeaderNamesAreCaseInsensitive) {
    auto h = HttpHeaderParser::tryParse(
        "HTTP/1.1 200 OK\r\ncontent-length: 5\r\ncontent-type: application/json\r\n\r\n");
    ASSERT_TRUE(h.has_value());
    EXPECT_EQ(h->contentLength, 5u);
    EXPECT_TRUE(h->isJson);

    auto c = HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\ntransfer-encoding: chunked\r\n\r\n");
    ASSERT_TRUE(c.has_value());
    EXPECT_TRUE(c->isChunked);
}

// Substring search: "X-Content-Length" is picked up as "Content-Length".
TEST(HttpHeaderParserTest, HeaderNameMatchesWholeNameOnly) {
    auto h = HttpHeaderParser::tryParse(
        "HTTP/1.1 200 OK\r\nX-Content-Length: 99\r\nContent-Length: 5\r\n\r\n");
    ASSERT_TRUE(h.has_value());
    EXPECT_EQ(h->contentLength, 5u);
}

// "application/json; charset=utf-8" (Home Assistant, aiohttp, Express, ...) is not
// recognised as JSON because the whole value is compared. Low impact: only skips the
// "strip around outermost object" step of the chunked decoder.
TEST(HttpHeaderParserTest, JsonContentTypeWithCharsetIsDetected) {
    auto h = HttpHeaderParser::tryParse(
        "HTTP/1.1 200 OK\r\nContent-Type: application/json; charset=utf-8\r\n\r\n");
    ASSERT_TRUE(h.has_value());
    EXPECT_TRUE(h->isJson);
}

// ============================================================================
// HttpChunkedDecoder
// ============================================================================

namespace {
// A response buffer is "<headers>\r\n\r\n<chunked body>"; decode() starts at bodyStart.
const std::string kHeaders = "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n";
ChunkedDecodeResult decodeBody(const std::string& chunked, bool isJson = false) {
    return HttpChunkedDecoder::decode(kHeaders + chunked, kHeaders.size(), isJson);
}
std::string chunkOf(const std::string& data) {
    char size[24];
    snprintf(size, sizeof(size), "%zx", data.size());
    return std::string(size) + "\r\n" + data + "\r\n";
}
} // namespace

TEST(HttpChunkedDecoderTest, SingleChunk) {
    auto r = decodeBody("5\r\nhello\r\n0\r\n\r\n");
    EXPECT_TRUE(r.complete);
    EXPECT_EQ(r.extractedBody, "hello");
    EXPECT_EQ(r.bodyStart, 0u);
}

TEST(HttpChunkedDecoderTest, MultipleChunksAreConcatenated) {
    auto r = decodeBody("5\r\nhello\r\n6\r\n world\r\n0\r\n\r\n");
    EXPECT_TRUE(r.complete);
    EXPECT_EQ(r.extractedBody, "hello world");
}

TEST(HttpChunkedDecoderTest, HexSizesAreCaseInsensitive) {
    auto lower = decodeBody("a\r\n0123456789\r\n0\r\n\r\n");
    auto upper = decodeBody("A\r\n0123456789\r\n0\r\n\r\n");
    EXPECT_TRUE(lower.complete);
    EXPECT_TRUE(upper.complete);
    EXPECT_EQ(lower.extractedBody, "0123456789");
    EXPECT_EQ(upper.extractedBody, "0123456789");
}

TEST(HttpChunkedDecoderTest, ChunkExtensionIsIgnored) {
    auto r = decodeBody("5;name=value\r\nhello\r\n0\r\n\r\n");
    EXPECT_TRUE(r.complete);
    EXPECT_EQ(r.extractedBody, "hello");
}

TEST(HttpChunkedDecoderTest, EmptyBodyIsCompleteAndEmpty) {
    auto r = decodeBody("0\r\n\r\n");
    EXPECT_TRUE(r.complete);
    EXPECT_TRUE(r.extractedBody.empty());
    EXPECT_EQ(r.bodyStart, 0u);
}

TEST(HttpChunkedDecoderTest, ChunkPayloadMayContainCrLf) {
    auto r = decodeBody("6\r\na\r\nb\r\n\r\n0\r\n\r\n");
    EXPECT_TRUE(r.complete);
    EXPECT_EQ(r.extractedBody, "a\r\nb\r\n");
}

TEST(HttpChunkedDecoderTest, BinaryPayloadIsPreserved) {
    const std::string bin("\x00\x01\xff\xfe\r\n\x00", 7);
    char size[8];
    snprintf(size, sizeof(size), "%zx", bin.size());
    auto d = decodeBody(std::string(size) + "\r\n" + bin + "\r\n0\r\n\r\n");
    EXPECT_TRUE(d.complete);
    EXPECT_EQ(d.extractedBody, bin);
}

TEST(HttpChunkedDecoderTest, IncompleteInputsAreReportedAsNotComplete) {
    // no terminating chunk yet
    EXPECT_FALSE(decodeBody("5\r\nhello\r\n").complete);
    // chunk data truncated
    EXPECT_FALSE(decodeBody("5\r\nhel").complete);
    // chunk data complete but trailing CRLF missing
    EXPECT_FALSE(decodeBody("5\r\nhello").complete);
    // size line without CRLF
    EXPECT_FALSE(decodeBody("5").complete);
    // last chunk without the final CRLF
    EXPECT_FALSE(decodeBody("5\r\nhello\r\n0\r\n").complete);
    EXPECT_FALSE(decodeBody("5\r\nhello\r\n0\r\n\r").complete);
}

TEST(HttpChunkedDecoderTest, IncompleteResultKeepsBodyStartAndBody) {
    auto r = decodeBody("5\r\nhello\r\n");
    EXPECT_FALSE(r.complete);
    EXPECT_EQ(r.bodyStart, kHeaders.size());
    EXPECT_TRUE(r.extractedBody.empty());
}

TEST(HttpChunkedDecoderTest, NothingAfterHeadersIsIncomplete) {
    EXPECT_FALSE(HttpChunkedDecoder::decode(kHeaders, kHeaders.size(), false).complete);
    EXPECT_FALSE(HttpChunkedDecoder::decode(kHeaders, kHeaders.size() + 10, false).complete); // bodyStart past end
}

TEST(HttpChunkedDecoderTest, MalformedSizeLinesNeverComplete) {
    EXPECT_FALSE(decodeBody("zz\r\nhello\r\n0\r\n\r\n").complete);
    EXPECT_FALSE(decodeBody("\r\nhello\r\n0\r\n\r\n").complete);   // empty size line
    EXPECT_FALSE(decodeBody("5 \r\nhello\r\n0\r\n\r\n").complete); // blank before CRLF
    EXPECT_FALSE(decodeBody("-5\r\nhello\r\n0\r\n\r\n").complete);
}

TEST(HttpChunkedDecoderTest, ChunkNotFollowedByCrLfIsRejected) {
    EXPECT_FALSE(decodeBody("5\r\nhelloXX0\r\n\r\n").complete);
}

TEST(HttpChunkedDecoderTest, JsonModeStripsGarbageAroundOutermostObject) {
    auto r = decodeBody(chunkOf("xx{\"a\":{\"b\":1}}yy") + "0\r\n\r\n", true);
    EXPECT_TRUE(r.complete);
    EXPECT_EQ(r.extractedBody, "{\"a\":{\"b\":1}}");
}

TEST(HttpChunkedDecoderTest, NonJsonModeKeepsBodyUntouched) {
    auto r = decodeBody(chunkOf("xx{\"a\":1}yy") + "0\r\n\r\n", false);
    EXPECT_TRUE(r.complete);
    EXPECT_EQ(r.extractedBody, "xx{\"a\":1}yy");
}

TEST(HttpChunkedDecoderTest, JsonModeLeavesNonObjectBodiesUntouched) {
    auto arr = decodeBody(chunkOf("[1,2,3]") + "0\r\n\r\n", true);
    EXPECT_TRUE(arr.complete);
    EXPECT_EQ(arr.extractedBody, "[1,2,3]");

    auto reversed = decodeBody(chunkOf("}{") + "0\r\n\r\n", true);
    EXPECT_TRUE(reversed.complete);
    EXPECT_EQ(reversed.extractedBody, "}{");
}

TEST(HttpChunkedDecoderTest, JsonObjectSplitAcrossChunks) {
    auto r = decodeBody(chunkOf("{\"power\":") + chunkOf("-12.5}") + "0\r\n\r\n", true);
    EXPECT_TRUE(r.complete);
    EXPECT_EQ(r.extractedBody, "{\"power\":-12.5}");
}

TEST(HttpChunkedDecoderTest, BodyStartOfZeroDecodesBufferThatHasNoHeaders) {
    auto r = HttpChunkedDecoder::decode("3\r\nabc\r\n0\r\n\r\n", 0, false);
    EXPECT_TRUE(r.complete);
    EXPECT_EQ(r.extractedBody, "abc");
}

// --- regression tests for defects that have been fixed --------------------------

// The bounds check `crlfPos + 2 + chunkSize + 2 > body.size()` overflows for huge
// sizes. With chunk size 0xFF..FE the sum wraps to crlfPos+2, the follow-up check
// compares the size line's own CRLF, and the "chunk" that is appended is whatever
// follows - a hostile server gets a bogus body accepted as complete. (On the ESP32
// the same happens with a 32 bit size of FFFFFFFE.)
TEST(HttpChunkedDecoderTest, OversizedChunkLengthIsRejected) {
    const std::string size = sizeof(size_t) == 8 ? "FFFFFFFFFFFFFFFE" : "FFFFFFFE";
    auto r                 = decodeBody(size + "\r\n0\r\n\r\n");
    EXPECT_FALSE(r.complete);
}

// RFC 7230 4.1.2: trailer fields may follow the last chunk. Currently the response
// never completes and runs into the timeout. Rare in practice.
TEST(HttpChunkedDecoderTest, TrailerAfterLastChunkIsAccepted) {
    auto r = decodeBody("5\r\nhello\r\n0\r\nX-Checksum: 1\r\n\r\n");
    EXPECT_TRUE(r.complete);
    EXPECT_EQ(r.extractedBody, "hello");
}

TEST(HttpChunkedDecoderTest, IncompleteTrailerIsNotComplete) {
    EXPECT_FALSE(decodeBody("5\r\nhello\r\n0\r\nX-Checksum: 1\r\n").complete);
    EXPECT_FALSE(decodeBody("5\r\nhello\r\n0\r\nX-Checksum: 1\r\n\r").complete);
}

TEST(HttpChunkedDecoderTest, ChunkSizeJustBeyondBufferIsIncomplete) {
    EXPECT_FALSE(decodeBody("6\r\nhello\r\n").complete);   // needs 6 + CRLF, has 5 + CRLF
    EXPECT_FALSE(decodeBody("5\r\nhello\r").complete);
    EXPECT_FALSE(decodeBody("FFFFFFFF\r\n0\r\n\r\n").complete);
}

// ============================================================================
// HttpRequestBuilder
// ============================================================================

namespace {
std::string decodeBase64(const std::string& in) {
    std::string out(in.size() + 1, '\0');
    size_t len = 0;
    int rc = mbedtls_base64_decode(reinterpret_cast<unsigned char*>(&out[0]), out.size(), &len,
                                   reinterpret_cast<const unsigned char*>(in.data()), in.size());
    EXPECT_EQ(rc, 0);
    out.resize(len);
    return out;
}
} // namespace

TEST(HttpRequestBuilderTest, Base64MatchesRfc4648Vectors) {
    EXPECT_EQ(HttpRequestBuilder::base64Encode(""), "");
    EXPECT_EQ(HttpRequestBuilder::base64Encode("f"), "Zg==");
    EXPECT_EQ(HttpRequestBuilder::base64Encode("fo"), "Zm8=");
    EXPECT_EQ(HttpRequestBuilder::base64Encode("foo"), "Zm9v");
    EXPECT_EQ(HttpRequestBuilder::base64Encode("foob"), "Zm9vYg==");
    EXPECT_EQ(HttpRequestBuilder::base64Encode("fooba"), "Zm9vYmE=");
    EXPECT_EQ(HttpRequestBuilder::base64Encode("foobar"), "Zm9vYmFy");
}

TEST(HttpRequestBuilderTest, Base64OfCredentials) {
    EXPECT_EQ(HttpRequestBuilder::base64Encode("user:pass"), "dXNlcjpwYXNz");
    EXPECT_EQ(HttpRequestBuilder::base64Encode("admin:"), "YWRtaW46");
}

TEST(HttpRequestBuilderTest, Base64HandlesBinaryAndLongInput) {
    EXPECT_EQ(HttpRequestBuilder::base64Encode(std::string("\x00\xff\xfe", 3)), "AP/+");

    std::string longInput(300, 'x');
    for (size_t i = 0; i < longInput.size(); ++i) longInput[i] = static_cast<char>(i * 7);
    const std::string enc = HttpRequestBuilder::base64Encode(longInput);
    EXPECT_EQ(enc.size(), (longInput.size() + 2) / 3 * 4);
    EXPECT_EQ(enc.find('\n'), std::string::npos); // no line breaks
    EXPECT_EQ(decodeBase64(enc), longInput);
}

TEST(HttpRequestBuilderTest, AcceptTypeMapping) {
    using A = HttpClientRequest::AcceptType;
    EXPECT_EQ(HttpRequestBuilder::acceptTypeToString(A::All), "*/*");
    EXPECT_EQ(HttpRequestBuilder::acceptTypeToString(A::Csv), "text/csv");
    EXPECT_EQ(HttpRequestBuilder::acceptTypeToString(A::Json), "application/json");
    EXPECT_EQ(HttpRequestBuilder::acceptTypeToString(static_cast<A>(42)), "*/*");
}

TEST(HttpRequestBuilderTest, GetRequestWithoutAuthIsExact) {
    EXPECT_EQ(HttpRequestBuilder::buildGetRequest("/status", "meter.local", "application/json", ""),
              "GET /status HTTP/1.1\r\n"
              "Host: meter.local\r\n"
              "User-Agent: Ahoy\r\n"
              "Accept: application/json\r\n"
              "\r\n");
}

TEST(HttpRequestBuilderTest, GetRequestWithAuthAddsBasicHeader) {
    EXPECT_EQ(HttpRequestBuilder::buildGetRequest("/a?b=1", "h", "*/*", "user:pass"),
              "GET /a?b=1 HTTP/1.1\r\n"
              "Host: h\r\n"
              "User-Agent: Ahoy\r\n"
              "Accept: */*\r\n"
              "Authorization: Basic dXNlcjpwYXNz\r\n"
              "\r\n");
}

TEST(HttpRequestBuilderTest, GetRequestIsTerminatedByBlankLine) {
    const std::string req = HttpRequestBuilder::buildGetRequest("/", "h", "*/*", "");
    ASSERT_GE(req.size(), 4u);
    EXPECT_EQ(req.substr(req.size() - 4), "\r\n\r\n");
    EXPECT_EQ(req.find("\r\n\r\n"), req.size() - 4); // exactly one blank line
}

TEST(HttpRequestBuilderTest, HostWithPortIsPassedThroughVerbatim) {
    // The caller decides what goes into Host; the builder does not add the port.
    EXPECT_NE(HttpRequestBuilder::buildGetRequest("/", "10.0.0.5:8080", "*/*", "").find("Host: 10.0.0.5:8080\r\n"),
              std::string::npos);
}

// ============================================================================
// HttpClientRequest / SlotGuard
// ============================================================================

TEST(HttpTypesTest, RequestStoresConstructorArguments) {
    bool called = false;
    HttpClientRequest req("http://h/p", "u:p", [&](uint32_t, int, const std::string&) { called = true; },
                          HttpClientRequest::AcceptType::Json);
    EXPECT_EQ(req.url, "http://h/p");
    EXPECT_EQ(req.auth, "u:p");
    EXPECT_EQ(req.accept, HttpClientRequest::AcceptType::Json);
    EXPECT_FALSE(req.isOta);
    EXPECT_EQ(req.id, 0u);
    req.callback(1, 200, "");
    EXPECT_TRUE(called);

    HttpClientRequest ota("http://h/fw.bin", "", nullptr, HttpClientRequest::AcceptType::All, true);
    EXPECT_TRUE(ota.isOta);
}

TEST(HttpTypesTest, SlotGuardTakesAndReturnsSlot) {
    std::atomic<uint8_t> slots {3};
    {
        SlotGuard guard(&slots);
        EXPECT_EQ(slots.load(), 2);
    }
    EXPECT_EQ(slots.load(), 3);
}

TEST(HttpTypesTest, SlotGuardReleaseIsIdempotent) {
    std::atomic<uint8_t> slots {3};
    {
        SlotGuard guard(&slots);
        guard.release();
        EXPECT_EQ(slots.load(), 3);
        guard.release();
        EXPECT_EQ(slots.load(), 3);
    } // destructor must not return the slot a second time
    EXPECT_EQ(slots.load(), 3);
}

TEST(HttpTypesTest, SlotGuardWithNullCounterIsNoop) {
    SlotGuard guard(nullptr);
    guard.release();
    SUCCEED();
}

TEST(HttpTypesTest, MultipleGuardsAccountIndependently) {
    std::atomic<uint8_t> slots {2};
    auto a = std::make_unique<SlotGuard>(&slots);
    auto b = std::make_unique<SlotGuard>(&slots);
    EXPECT_EQ(slots.load(), 0);
    a.reset();
    EXPECT_EQ(slots.load(), 1);
    b.reset();
    EXPECT_EQ(slots.load(), 2);
}

// ============================================================================
// BufferStream
// ============================================================================

TEST(BufferStreamTest, ReadsByteWiseAndReportsAvailable) {
    const uint8_t data[] = {1, 2, 3};
    BufferStream s(data, sizeof(data));
    EXPECT_EQ(s.available(), 3);
    EXPECT_EQ(s.peek(), 1);
    EXPECT_EQ(s.read(), 1);
    EXPECT_EQ(s.read(), 2);
    EXPECT_EQ(s.available(), 1);
    EXPECT_EQ(s.read(), 3);
    EXPECT_EQ(s.available(), 0);
    EXPECT_EQ(s.read(), -1);
    EXPECT_EQ(s.peek(), -1);
}

TEST(BufferStreamTest, BlockReadIsClampedToRemainingBytes) {
    const uint8_t data[] = {10, 20, 30, 40, 50};
    BufferStream s(data, sizeof(data));
    uint8_t buf[8] = {};
    EXPECT_EQ(s.read(buf, 2), 2u);
    EXPECT_EQ(buf[0], 10);
    EXPECT_EQ(buf[1], 20);
    EXPECT_EQ(s.read(buf, 8), 3u);
    // buf[0..2] now hold 30,40,50
    EXPECT_EQ(buf[0], 30);
    EXPECT_EQ(buf[2], 50);
    EXPECT_EQ(s.read(buf, 8), 0u);
}

TEST(BufferStreamTest, EmptyBufferAndWriteIsRejected) {
    BufferStream s(nullptr, 0);
    EXPECT_EQ(s.available(), 0);
    EXPECT_EQ(s.read(), -1);
    uint8_t buf[1];
    EXPECT_EQ(s.read(buf, 1), 0u);
    EXPECT_EQ(s.write(0x42), 0u);
}
