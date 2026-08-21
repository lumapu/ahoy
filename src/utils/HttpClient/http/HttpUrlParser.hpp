//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __HTTPURLPARSER_HPP__
#define __HTTPURLPARSER_HPP__

#include <string>
#include <optional>
#include <cstdlib>  // atoi

struct ParsedUrl {
    std::string scheme;       // always "http" when parse() succeeds
    std::string userpass;     // "user:pass" extracted from URL, or empty
    std::string host;
    uint16_t    port = 80;
    std::string path;         // always starts with '/'
};

namespace HttpUrlParser {

// Returns nullopt for unsupported schemes (only "http://" is supported).
inline std::optional<ParsedUrl> parse(const std::string& url) {
    const std::string scheme = "http://";
    if (url.rfind(scheme, 0) != 0)
        return std::nullopt;

    ParsedUrl result;
    result.scheme = "http";

    std::string rest = url.substr(scheme.size());

    // extract optional "user:pass@"
    size_t atPos = rest.find('@');
    if (atPos != std::string::npos) {
        result.userpass = rest.substr(0, atPos);
        rest = rest.substr(atPos + 1);
    }

    // split host[:port] from path
    size_t slash    = rest.find('/');
    std::string hostpart = (slash != std::string::npos) ? rest.substr(0, slash) : rest;
    result.path     = (slash != std::string::npos) ? rest.substr(slash) : "/";

    // extract optional port
    size_t colon = hostpart.find(':');
    if (colon != std::string::npos) {
        result.port = static_cast<uint16_t>(atoi(hostpart.substr(colon + 1).c_str()));
        result.host = hostpart.substr(0, colon);
    } else {
        result.host = hostpart;
        result.port = 80;
    }

    return result;
}

} // namespace HttpUrlParser

#endif /*__HTTPURLPARSER_HPP__*/
