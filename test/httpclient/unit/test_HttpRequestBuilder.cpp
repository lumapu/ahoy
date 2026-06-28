#include <gtest/gtest.h>
#include "../../../src/utils/HttpClient/http/HttpRequestBuilder.hpp"

// ---- base64Encode -----------------------------------------------------------

TEST(HttpRequestBuilder, Base64EmptyString) {
    EXPECT_EQ(HttpRequestBuilder::base64Encode(""), "");
}

TEST(HttpRequestBuilder, Base64KnownValue) {
    // "user:pass" -> "dXNlcjpwYXNz"
    EXPECT_EQ(HttpRequestBuilder::base64Encode("user:pass"), "dXNlcjpwYXNz");
}

TEST(HttpRequestBuilder, Base64SingleChar) {
    // "A" -> "QQ=="
    EXPECT_EQ(HttpRequestBuilder::base64Encode("A"), "QQ==");
}

// ---- acceptTypeToString -----------------------------------------------------

TEST(HttpRequestBuilder, AcceptAll) {
    EXPECT_EQ(HttpRequestBuilder::acceptTypeToString(HttpClientRequest::AcceptType::All), "*/*");
}

TEST(HttpRequestBuilder, AcceptCsv) {
    EXPECT_EQ(HttpRequestBuilder::acceptTypeToString(HttpClientRequest::AcceptType::Csv), "text/csv");
}

TEST(HttpRequestBuilder, AcceptJson) {
    EXPECT_EQ(HttpRequestBuilder::acceptTypeToString(HttpClientRequest::AcceptType::Json), "application/json");
}

// ---- buildGetRequest --------------------------------------------------------

TEST(HttpRequestBuilder, ContainsRequestLine) {
    auto req = HttpRequestBuilder::buildGetRequest("/api/data", "myhost", "*/*", "");
    EXPECT_NE(req.find("GET /api/data HTTP/1.1\r\n"), std::string::npos);
}

TEST(HttpRequestBuilder, ContainsHostHeader) {
    auto req = HttpRequestBuilder::buildGetRequest("/", "myhost", "*/*", "");
    EXPECT_NE(req.find("Host: myhost\r\n"), std::string::npos);
}

TEST(HttpRequestBuilder, ContainsUserAgent) {
    auto req = HttpRequestBuilder::buildGetRequest("/", "host", "*/*", "");
    EXPECT_NE(req.find("User-Agent: Ahoy\r\n"), std::string::npos);
}

TEST(HttpRequestBuilder, ContainsAcceptHeader) {
    auto req = HttpRequestBuilder::buildGetRequest("/", "host", "application/json", "");
    EXPECT_NE(req.find("Accept: application/json\r\n"), std::string::npos);
}

TEST(HttpRequestBuilder, AuthorizationHeaderWhenCredentialsProvided) {
    auto req = HttpRequestBuilder::buildGetRequest("/", "host", "*/*", "user:pass");
    EXPECT_NE(req.find("Authorization: Basic dXNlcjpwYXNz\r\n"), std::string::npos);
}

TEST(HttpRequestBuilder, NoAuthorizationHeaderWhenNoCredentials) {
    auto req = HttpRequestBuilder::buildGetRequest("/", "host", "*/*", "");
    EXPECT_EQ(req.find("Authorization:"), std::string::npos);
}

TEST(HttpRequestBuilder, EndsWithBlankLine) {
    auto req = HttpRequestBuilder::buildGetRequest("/", "host", "*/*", "");
    EXPECT_TRUE(req.size() >= 2);
    EXPECT_EQ(req.substr(req.size() - 2), "\r\n");
    // The blank line is \r\n\r\n at the end
    EXPECT_NE(req.find("\r\n\r\n"), std::string::npos);
}
