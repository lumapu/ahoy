//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __HTTPREQUESTBUILDER_HPP__
    #define __HTTPREQUESTBUILDER_HPP__

    #include <string>
    #include <mbedtls/base64.h>
    #include "utils/HttpClient/http/HttpTypes.hpp"

// mbedtls/base64.h is the only non-STL dependency, available on both
// ESP32 and PC (libmbedtls-dev).
namespace HttpRequestBuilder {

inline std::string base64Encode(const std::string& in) {
    if (in.empty())
        return "";

    size_t outLen = (in.size() + 2) / 3 * 4 + 1;
    std::string out(outLen, '\0');
    size_t actual = 0;
    int res       = mbedtls_base64_encode(reinterpret_cast<unsigned char*>(&out[0]), outLen, &actual,
                                          reinterpret_cast<const unsigned char*>(in.data()), in.size());

    if (res != 0)
        return {};
    out.resize(actual);
    return out;
}

inline std::string acceptTypeToString(HttpClientRequest::AcceptType accept) {
    switch (accept) {
        case HttpClientRequest::AcceptType::Csv:
            return "text/csv";
        case HttpClientRequest::AcceptType::Json:
            return "application/json";
        default:
            return "*/*";
    }
}

// Builds a complete HTTP/1.1 GET request string.
// authCredentials: raw "user:pass" (will be base64-encoded), or empty for no auth.
inline std::string buildGetRequest(const std::string& path, const std::string& host, const std::string& accept,
                                   const std::string& authCredentials) {
    std::string req = "GET " + path + " HTTP/1.1\r\n" + "Host: " + host + "\r\n" + "User-Agent: Ahoy\r\n" +
                      "Accept: " + accept + "\r\n";

    if (!authCredentials.empty())
        req += "Authorization: Basic " + base64Encode(authCredentials) + "\r\n";

    req += "\r\n";
    return req;
}

} // namespace HttpRequestBuilder

#endif /*__HTTPREQUESTBUILDER_HPP__*/
