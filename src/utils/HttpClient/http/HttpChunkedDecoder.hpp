//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __HTTPCHUNKEDDECODER_HPP__
#define __HTTPCHUNKEDDECODER_HPP__

#include <string>
#include <string_view>
#include <charconv>

struct ChunkedDecodeResult {
    bool        complete      = false;
    size_t      bodyStart     = 0; // updated bodyStart; 0 when the response was decoded
    std::string extractedBody;     // decoded body (may be empty when complete); caller replaces *response with it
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
        {
            const std::string_view sizeLine(body.data() + pos, crlfPos - pos);
            const auto [ptr, ec] = std::from_chars(sizeLine.data(), sizeLine.data() + sizeLine.size(), chunkSize, 16);
            if (ec != std::errc{} || (ptr != sizeLine.data() + sizeLine.size() && *ptr != ';'))
                return result;
        }

        if (chunkSize == 0) {
            // The last chunk is followed by optional trailer fields and a final empty
            // line (RFC 7230 4.1.2). Trailers are skipped; wait until the empty line is in.
            size_t trailerPos = crlfPos + 2;
            for (;;) {
                const size_t lineEnd = body.find("\r\n", trailerPos);
                if (lineEnd == std::string::npos)
                    return result;
                if (lineEnd == trailerPos)
                    break; // empty line: end of message
                trailerPos = lineEnd + 2;
            }

            result.complete = true;

            if (isJson) {
                // strip anything around the outermost JSON object
                size_t jsonStart = assembledBody.find('{');
                size_t jsonEnd   = assembledBody.rfind('}');
                if (jsonStart != std::string::npos &&
                    jsonEnd   != std::string::npos &&
                    jsonEnd    > jsonStart)
                {
                    assembledBody = assembledBody.substr(jsonStart, jsonEnd - jsonStart + 1);
                }
            }

            // Always hand back the decoded body (also for non-JSON, e.g. SML/binary).
            // The body is now the whole buffer, so bodyStart is 0.
            result.extractedBody = std::move(assembledBody);
            result.bodyStart     = 0;
            return result;
        }

        // Check if the whole chunk with the trailing \r\n is in the buffer. Written as a
        // subtraction so that a huge chunk size cannot overflow size_t (32 bit on ESP32).
        const size_t available = body.size() - (crlfPos + 2); // crlfPos + 2 <= body.size()
        if (chunkSize > available || available - chunkSize < 2)
            return result;

        if (body.substr(crlfPos + 2 + chunkSize, 2) != "\r\n")
            return result;

        assembledBody.append(body, crlfPos + 2, chunkSize);

        // jump behind the chunk and its \r\n
        pos = crlfPos + 2 + chunkSize + 2;
    }

    return result;
}

} // namespace HttpChunkedDecoder

#endif /*__HTTPCHUNKEDDECODER_HPP__*/
