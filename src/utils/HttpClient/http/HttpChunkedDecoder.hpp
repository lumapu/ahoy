//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __HTTPCHUNKEDDECODER_HPP__
#define __HTTPCHUNKEDDECODER_HPP__

#include <string>

struct ChunkedDecodeResult {
    bool        complete      = false;
    size_t      bodyStart     = 0; // updated bodyStart; 0 when extractedBody is set
    std::string extractedBody;     // non-empty: caller should replace *response with this
};

namespace HttpChunkedDecoder {

inline ChunkedDecodeResult decode(const std::string& response, size_t bodyStart, bool isJson) {
    ChunkedDecodeResult result;
    result.bodyStart = bodyStart;

    if (bodyStart >= response.size()) return result;

    const std::string body = response.substr(bodyStart);
    if (body.empty()) return result;

    std::string assembledBody;
    size_t pos = 0;

    while (pos < body.size()) {
        size_t crlfPos = body.find("\r\n", pos);
        if (crlfPos == std::string::npos) return result;

        size_t chunkSize = 0;
        try {
            chunkSize = std::stoul(body.substr(pos, crlfPos - pos), nullptr, 16);
        } catch (...) {
            return result;
        }

        if (chunkSize == 0) {
            if (crlfPos + 4 > body.size() || body.substr(crlfPos + 2, 2) != "\r\n")
                return result;

            result.complete = true;

            if (isJson) {
                size_t jsonStart = assembledBody.find('{');
                size_t jsonEnd   = assembledBody.rfind('}');
                if (jsonStart != std::string::npos &&
                    jsonEnd   != std::string::npos &&
                    jsonEnd    > jsonStart)
                {
                    result.extractedBody = assembledBody.substr(jsonStart, jsonEnd - jsonStart + 1);
                    result.bodyStart     = 0;
                }
            } else {
                result.extractedBody = "";
            }
            return result;
        }

        // check if the whole chunk with the trailing \r\n is in the buffer
        if (crlfPos + 2 + chunkSize + 2 > body.size())
            return result;

        if (body.substr(crlfPos + 2 + chunkSize, 2) != "\r\n")
            return result;

        assembledBody.append(body.substr(crlfPos + 2, chunkSize));

        // jump behind the chunk and its \r\n
        pos = crlfPos + 2 + chunkSize + 2;
    }

    return result;
}

} // namespace HttpChunkedDecoder

#endif /*__HTTPCHUNKEDDECODER_HPP__*/
