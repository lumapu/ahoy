#include <gtest/gtest.h>
#include "../../../src/utils/HttpClient/http/HttpHeaderParser.hpp"

// ---- tryParse — completeness detection ----------------------------------------

TEST(HttpHeaderParser, IncompleteHeadersReturnNullopt) {
    EXPECT_FALSE(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\n").has_value());
    EXPECT_FALSE(HttpHeaderParser::tryParse("").has_value());
    EXPECT_FALSE(HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\nContent-Length: 5\r\n").has_value());
}

TEST(HttpHeaderParser, CompleteHeadersWithBody) {
    auto r = HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\n\r\nbody");
    ASSERT_TRUE(r.has_value());
}

// ---- HTTP status codes -------------------------------------------------------

TEST(HttpHeaderParser, Status200) {
    auto r = HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\n\r\n");
    ASSERT_TRUE(r.has_value());
    EXPECT_EQ(r->httpCode, 200);
}

TEST(HttpHeaderParser, Status404) {
    auto r = HttpHeaderParser::tryParse("HTTP/1.1 404 Not Found\r\n\r\n");
    ASSERT_TRUE(r.has_value());
    EXPECT_EQ(r->httpCode, 404);
}

TEST(HttpHeaderParser, Status500) {
    auto r = HttpHeaderParser::tryParse("HTTP/1.1 500 Internal Server Error\r\n\r\n");
    ASSERT_TRUE(r.has_value());
    EXPECT_EQ(r->httpCode, 500);
}

TEST(HttpHeaderParser, MalformedStatusLine) {
    auto r = HttpHeaderParser::tryParse("GARBAGE\r\n\r\n");
    ASSERT_TRUE(r.has_value());
    EXPECT_EQ(r->httpCode, 0);
}

// ---- Content-Length ---------------------------------------------------------

TEST(HttpHeaderParser, ContentLength) {
    auto r = HttpHeaderParser::tryParse(
        "HTTP/1.1 200 OK\r\nContent-Length: 42\r\n\r\n");
    ASSERT_TRUE(r.has_value());
    EXPECT_EQ(r->contentLength, 42u);
}

TEST(HttpHeaderParser, ContentLengthWithLeadingSpace) {
    auto r = HttpHeaderParser::tryParse(
        "HTTP/1.1 200 OK\r\nContent-Length:   100\r\n\r\n");
    ASSERT_TRUE(r.has_value());
    EXPECT_EQ(r->contentLength, 100u);
}

TEST(HttpHeaderParser, NoContentLength) {
    auto r = HttpHeaderParser::tryParse("HTTP/1.1 200 OK\r\n\r\n");
    ASSERT_TRUE(r.has_value());
    EXPECT_EQ(r->contentLength, 0u);
}

// ---- Transfer-Encoding ------------------------------------------------------

TEST(HttpHeaderParser, ChunkedEncoding) {
    auto r = HttpHeaderParser::tryParse(
        "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n");
    ASSERT_TRUE(r.has_value());
    EXPECT_TRUE(r->isChunked);
}

TEST(HttpHeaderParser, NotChunked) {
    auto r = HttpHeaderParser::tryParse(
        "HTTP/1.1 200 OK\r\nContent-Length: 10\r\n\r\n");
    ASSERT_TRUE(r.has_value());
    EXPECT_FALSE(r->isChunked);
}

// ---- Content-Type -----------------------------------------------------------

TEST(HttpHeaderParser, ContentTypeJson) {
    auto r = HttpHeaderParser::tryParse(
        "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n");
    ASSERT_TRUE(r.has_value());
    EXPECT_TRUE(r->isJson);
}

TEST(HttpHeaderParser, ContentTypeCsv) {
    auto r = HttpHeaderParser::tryParse(
        "HTTP/1.1 200 OK\r\nContent-Type: text/csv\r\n\r\n");
    ASSERT_TRUE(r.has_value());
    EXPECT_FALSE(r->isJson);
}

// ---- Connection: close ------------------------------------------------------

TEST(HttpHeaderParser, ConnectionClose) {
    auto r = HttpHeaderParser::tryParse(
        "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n");
    ASSERT_TRUE(r.has_value());
    EXPECT_TRUE(r->connectionClose);
}

TEST(HttpHeaderParser, ConnectionCloseNotSetForChunked) {
    // chunked responses ignore Connection header per spec
    auto r = HttpHeaderParser::tryParse(
        "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\nConnection: close\r\n\r\n");
    ASSERT_TRUE(r.has_value());
    EXPECT_FALSE(r->connectionClose); // suppressed when isChunked
}

// ---- Combined headers -------------------------------------------------------

TEST(HttpHeaderParser, AllHeaders) {
    const std::string resp =
        "HTTP/1.1 200 OK\r\n"
        "Content-Length: 7\r\n"
        "Content-Type: application/json\r\n"
        "Connection: close\r\n"
        "\r\n"
        "{\"k\":1}";
    auto r = HttpHeaderParser::tryParse(resp);
    ASSERT_TRUE(r.has_value());
    EXPECT_EQ(r->httpCode, 200);
    EXPECT_EQ(r->contentLength, 7u);
    EXPECT_TRUE(r->isJson);
    EXPECT_TRUE(r->connectionClose);
    EXPECT_FALSE(r->isChunked);
}
