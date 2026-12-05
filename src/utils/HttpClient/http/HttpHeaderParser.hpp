//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __HTTPHEADERPARSER_HPP__
#define __HTTPHEADERPARSER_HPP__

#include <string>
#include <optional>
#include <algorithm>
#include <cctype>
#include <charconv>
#include <string_view>

struct ParsedHeaders {
    int    httpCode        = 0;
    size_t contentLength   = 0;
    bool   hasContentLength = false; // false: body ends when the connection closes (or is empty)
    bool   isChunked       = false;
    bool   isJson          = false;
    bool   connectionClose = false;
};

namespace HttpHeaderParser {

namespace detail { // logically like private methods, but exposed for unit testing

    inline bool startsWithIgnoreCase(const std::string& text, size_t pos, const std::string& prefix) {
        if (pos + prefix.size() > text.size()) return false;
        for (size_t i = 0; i < prefix.size(); ++i) {
            if (std::tolower(static_cast<unsigned char>(text[pos + i])) !=
                std::tolower(static_cast<unsigned char>(prefix[i])))
                return false;
        }
        return true;
    }

    // Finds a header line by name (including the ':'), case-insensitively and only at the
    // start of a line, and returns the position of its value (leading blanks skipped).
    inline size_t findValueStart(const std::string& headers, const std::string& name) {
        size_t line = 0;
        while (line < headers.size()) {
            if (startsWithIgnoreCase(headers, line, name)) {
                size_t pos = line + name.size();
                while (pos < headers.size() && (headers[pos] == ' ' || headers[pos] == '\t'))
                    ++pos;
                return pos;
            }
            const size_t next = headers.find("\r\n", line);
            if (next == std::string::npos) break;
            line = next + 2;
        }
        return std::string::npos;
    }

    // Case-insensitive comparison of a header value (up to the next \r) against expected.
    // Parameters after ';' (e.g. "; charset=utf-8") and surrounding blanks are ignored.
    inline bool valueEquals(const std::string& headers, size_t start, const std::string& expected) {
        if (start == std::string::npos) return false;
        size_t end = headers.find('\r', start);
        if (end == std::string::npos) end = headers.size();
        const size_t semi = headers.find(';', start);
        if (semi != std::string::npos && semi < end) end = semi;
        while (end > start && (headers[end - 1] == ' ' || headers[end - 1] == '\t'))
            --end;
        std::string val = headers.substr(start, end - start);
        std::transform(val.begin(), val.end(), val.begin(), ::tolower);
        return val == expected;
    }

    inline int parseHttpCode(const std::string& headers) {
        size_t pos = headers.find("HTTP/");
        if (pos == std::string::npos) return 0;
        pos = headers.find(' ', pos);
        if (pos == std::string::npos) return 0;
        ++pos;
        size_t end = headers.find(' ', pos);
        if (end == std::string::npos) return 0;
        const std::string_view code(headers.data() + pos, end - pos);
        int value = 0;
        const auto [ptr, ec] = std::from_chars(code.data(), code.data() + code.size(), value, 10);
        if (ec != std::errc{} || ptr != code.data() + code.size())
             return 0;
        return value;
    }

    inline bool parseContentLength(const std::string& headers, size_t& out) {
        out = 0;
        size_t pos = findValueStart(headers, "Content-Length:");
        if (pos == std::string::npos) return false;
        const std::string_view rest(headers.data() + pos, headers.size() - pos);
        size_t value = 0;
        const auto [ptr, ec] = std::from_chars(rest.data(), rest.data() + rest.size(), value, 10);
        if (ec != std::errc{})
            return false;
        out = value;
        return true;
    }

} // namespace detail

// Returns nullopt when the end-of-headers marker (\r\n\r\n) is not yet in buf.
inline std::optional<ParsedHeaders> tryParse(const std::string& response) {
    size_t pos = response.find("\r\n\r\n");
    if (pos == std::string::npos) return std::nullopt;

    // include the trailing \r\n so header-value searches work correctly
    const std::string headers = response.substr(0, pos + 2);

    ParsedHeaders result;
    result.httpCode      = detail::parseHttpCode(headers);
    result.hasContentLength = detail::parseContentLength(headers, result.contentLength);

    size_t tePos         = detail::findValueStart(headers, "Transfer-Encoding:");
    result.isChunked     = detail::valueEquals(headers, tePos, "chunked");

    size_t ctPos         = detail::findValueStart(headers, "Content-Type:");
    result.isJson        = detail::valueEquals(headers, ctPos, "application/json");

    if (!result.isChunked) {
        size_t connPos       = detail::findValueStart(headers, "Connection:");
        result.connectionClose = detail::valueEquals(headers, connPos, "close");
    }

    return result;
}

} // namespace HttpHeaderParser

#endif /*__HTTPHEADERPARSER_HPP__*/
