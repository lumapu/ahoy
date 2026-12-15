//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __HTTPURLPARSER_HPP__
    #define __HTTPURLPARSER_HPP__

    #include <string>
    #include <optional>
    #include <charconv>
    #include <cstdint>

struct ParsedUrl {
        std::string scheme;   // always "http" when parse() succeeds
        std::string userpass; // "user:pass" extracted from URL, or empty
        std::string host;
        uint16_t port = 80;
        std::string path; // always starts with '/'
};

namespace HttpUrlParser {

// Returns nullopt for unsupported schemes (only "http://" is supported).
inline std::optional<ParsedUrl> parse(const std::string& url) {
    const std::string scheme = "http://";
    if (url.rfind(scheme, 0) != 0)
        return std::nullopt;

    ParsedUrl result;
    result.scheme = "http";

    const std::string rest = url.substr(scheme.size());

    // authority = everything up to the first '/', '?' or '#'
    const size_t authorityEnd = rest.find_first_of("/?#");
    std::string authority     = rest.substr(0, authorityEnd);
    std::string remainder     = (authorityEnd == std::string::npos) ? "" : rest.substr(authorityEnd);

    // extract optional "user:pass@" (only inside the authority, so an '@' in path/query is harmless)
    const size_t atPos = authority.rfind('@');
    if (atPos != std::string::npos) {
        result.userpass = authority.substr(0, atPos);
        authority       = authority.substr(atPos + 1);
    }

    // path: always starts with '/', the fragment is never sent to the server
    if (!remainder.empty() && remainder[0] == '#')
        remainder.clear();
    const size_t fragment = remainder.find('#');
    if (fragment != std::string::npos)
        remainder.erase(fragment);
    if (remainder.empty())
        result.path = "/";
    else if (remainder[0] == '?')
        result.path = "/" + remainder;
    else
        result.path = remainder;

    // host[:port]
    const size_t colon = authority.find(':');
    result.host        = authority.substr(0, colon);
    result.port        = 80;
    if (colon != std::string::npos && colon + 1 < authority.size()) { // "host:" keeps the default port
        const std::string portStr = authority.substr(colon + 1);
        unsigned int port         = 0;
        const auto [ptr, ec]      = std::from_chars(portStr.data(), portStr.data() + portStr.size(), port, 10);
        if (ec != std::errc {} || ptr != portStr.data() + portStr.size() || port == 0 || port > 65535)
            return std::nullopt;
        result.port = static_cast<uint16_t>(port);
    }

    if (result.host.empty())
        return std::nullopt;

    return result;
}

} // namespace HttpUrlParser

#endif /*__HTTPURLPARSER_HPP__*/
