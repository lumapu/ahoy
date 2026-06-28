#include <gtest/gtest.h>
#include "../../../src/utils/HttpClient/http/HttpUrlParser.hpp"

TEST(HttpUrlParser, BasicUrl) {
    auto r = HttpUrlParser::parse("http://example.com/api");
    ASSERT_TRUE(r.has_value());
    EXPECT_EQ(r->host, "example.com");
    EXPECT_EQ(r->path, "/api");
    EXPECT_EQ(r->port, 80);
    EXPECT_TRUE(r->userpass.empty());
}

TEST(HttpUrlParser, CustomPort) {
    auto r = HttpUrlParser::parse("http://192.168.1.1:8080/data");
    ASSERT_TRUE(r.has_value());
    EXPECT_EQ(r->host, "192.168.1.1");
    EXPECT_EQ(r->port, 8080);
    EXPECT_EQ(r->path, "/data");
}

TEST(HttpUrlParser, Credentials) {
    auto r = HttpUrlParser::parse("http://admin:secret@mydevice/status");
    ASSERT_TRUE(r.has_value());
    EXPECT_EQ(r->userpass, "admin:secret");
    EXPECT_EQ(r->host, "mydevice");
    EXPECT_EQ(r->path, "/status");
}

TEST(HttpUrlParser, CredentialsWithPort) {
    auto r = HttpUrlParser::parse("http://user:pw@host:1234/path");
    ASSERT_TRUE(r.has_value());
    EXPECT_EQ(r->userpass, "user:pw");
    EXPECT_EQ(r->host, "host");
    EXPECT_EQ(r->port, 1234);
    EXPECT_EQ(r->path, "/path");
}

TEST(HttpUrlParser, NoPathDefaultsToSlash) {
    auto r = HttpUrlParser::parse("http://example.com");
    ASSERT_TRUE(r.has_value());
    EXPECT_EQ(r->path, "/");
}

TEST(HttpUrlParser, HttpsSchemeNotSupported) {
    EXPECT_FALSE(HttpUrlParser::parse("https://example.com/").has_value());
}

TEST(HttpUrlParser, NoSchemeNotSupported) {
    EXPECT_FALSE(HttpUrlParser::parse("example.com/path").has_value());
}

TEST(HttpUrlParser, EmptyStringNotSupported) {
    EXPECT_FALSE(HttpUrlParser::parse("").has_value());
}

TEST(HttpUrlParser, RootPath) {
    auto r = HttpUrlParser::parse("http://host/");
    ASSERT_TRUE(r.has_value());
    EXPECT_EQ(r->path, "/");
}
