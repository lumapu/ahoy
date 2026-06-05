#ifndef __HTTP_REQUEST_CONTEXT_HPP__
#define __HTTP_REQUEST_CONTEXT_HPP__

#pragma once

#include <algorithm>
#include <functional>
#include <string>
#include <cstring>
#include <atomic>
#include <memory>

#include <freertos/timers.h>

#include <AsyncTCP.h>

class HttpClientRequest {
    public: /*types*/
        using Callback = std::function<void(uint32_t uniqueId, int returnCode, const std::string& payload)>;

        enum class AcceptType : uint8_t {
            All,
            Csv,
            Json
        };

    public:
        HttpClientRequest(std::string url, std::string auth, Callback callback, AcceptType accept, bool isOta = false)
            : url {std::move(url)}
            , auth {std::move(auth)}
            , callback {std::move(callback)}
            , accept {std::move(accept)}
            , isOta {isOta}
        {}
        virtual ~HttpClientRequest() = default;

    public:
        std::string url;
        std::string auth;
        Callback callback;
        AcceptType accept;
        bool isOta;
};

class SlotGuard {
    public:
        explicit SlotGuard(std::atomic<uint8_t>* slots)
            : slots(slots)
            , active(false)
        {
            if(slots) {
                --(*slots);
                active = true;
            }
        }

        ~SlotGuard() {
            if (active && slots)
                ++(*slots);
        }
        void release() noexcept {
            if (active && slots) {
                ++(*slots);
                active = false;
            }
        }

    private:
        std::atomic<uint8_t>* slots;
        bool active;
};

class HttpRequestContext {
    public: /* types */
        enum class RequestState : uint8_t {
            Running,
            Closing,   // intentional close/abort, no callback yet
            Done       // callback fired
        };

    public:
        HttpRequestContext(std::shared_ptr<AsyncClient> client,
                        std::shared_ptr<SlotGuard> slot,
                        HttpClientRequest request
        )
            : id (nextId++)
            , client(std::move(client))
            , connected {false}
            , slot(std::move(slot))
            , request(std::move(request))
            , response(std::make_shared<std::string>())
            , contentLength(0)
            , bodyStart(0)
            , httpCode(0)
            , headerParsed(false)
            , responseComplete(false)
            , connectionClose(false)
            , isChunked(false)
            , isJson(false)

            , state(RequestState::Running)
            , finalize(false)
            , timeout(0)
            , cleanupAt(0)

            , isOtaRequest {false}
            , otaBytes {0}
        {}

        virtual ~HttpRequestContext() = default;

        bool parseHeaders() {
            if (headerParsed) return true;

            auto pos = response->find("\r\n\r\n");
            if (pos == std::string::npos)
                return false; // headers not yet complete

            std::string headers = response->substr(0, pos + 2); // Include \r\n
            headerParsed = true;

            httpCode = parseHttpCode(headers);
            contentLength = parseContentLength(headers);
            isChunked = parseTransferEncoding(headers);
            isJson = parseContentType(headers);
            if(!isChunked)
                connectionClose = shouldCloseConnection(headers);

            return true;
        }

        bool isResponseComplete() {
            if (!headerParsed)
                return false;

            if (responseComplete)
                return true;

            bodyStart = response->find("\r\n\r\n");
            if (bodyStart == std::string::npos)
                return false; // no body

            bodyStart += 4; // Skip \r\n\r\n

            if (isChunked) {
                return isChunkedResponseComplete();
            } else {
                // Check if we have received all expected content
                size_t receivedBodyLength = response->length() - bodyStart;

                if (contentLength > 0) {
                    if (receivedBodyLength >= contentLength) {
                        responseComplete = true;
                        return true;
                    }
                } else {
                    // No Content-Length header: response is complete when connection closes
                    responseComplete = true;
                    return true;
                }
            }

            return false;
        }

        bool isChunkedResponseComplete() {
            if(responseComplete)
                return true;

            std::string body = response->substr(bodyStart);
            if (body.empty()) {
                return false; // Empty body means chunks not received yet
            }
            size_t pos = 0;

            while (pos < body.length()) {
                // Find the end of the chunk size line
                size_t crlfPos = body.find("\r\n", pos);
                if (crlfPos == std::string::npos) {
                    return false; // Incomplete chunk size
                }

                // Parse chunk size
                std::string sizeStr = body.substr(pos, crlfPos - pos);
                size_t chunkSize;
                try {
                    chunkSize = std::stoul(sizeStr, nullptr, 16);
                } catch (...) {
                    return false; // Invalid chunk size
                }

                if (chunkSize == 0) {
                    // End of chunks, check for final \r\n\r\n
                    if (body.substr(crlfPos + 2, 2) == "\r\n") {
                        responseComplete = true;
                        size_t newBodyStart = response->find('{', bodyStart);
                        size_t end = response->rfind('}');
                        if (newBodyStart != std::string::npos && end != std::string::npos && end > newBodyStart)
                            *response = response->substr(0, end + 1);
                        bodyStart = newBodyStart;
                        return true;
                    } else {
                        return false;
                    }
                }

                // Move past \r\n and chunk data
                pos = crlfPos + 2 + chunkSize;
                if (pos + 2 > body.length() || body.substr(pos, 2) != "\r\n") {
                    return false; // Incomplete chunk
                }
                pos += 2; // Skip \r\n after chunk
            }

            return false; // Not complete
        }

        void releaseSlot() {
            if (slot) { slot->release(); slot.reset(); }
        }

    private:
        size_t getPosOfStr(const std::string& payload, const std::string& searchStr) {
            size_t pos = payload.find(searchStr);
            if (pos == std::string::npos)
                return 0;

            pos += searchStr.length();
            // Skip whitespace
            while (pos < payload.length() && (payload[pos] == ' ' || payload[pos] == '\t')) {
                pos++;
            }

            return pos;
        }

        bool compareStr(const std::string& payload, const size_t& start, const std::string& searchStr) {
            size_t endPos = payload.find('\r', start);
            if (endPos == std::string::npos)
                endPos = payload.length();

            std::string value = payload.substr(start, endPos - start);
            // Convert to lowercase for comparison
            std::transform(value.begin(), value.end(), value.begin(), ::tolower);
            return (value == searchStr);
        }

        int parseHttpCode(const std::string& headers) {
            std::string searchStr = "HTTP/";
            auto pos = headers.find(searchStr);
            if (pos == std::string::npos)
                return 0;

            pos = headers.find(' ', pos);
            if (pos == std::string::npos)
                return 0;

            pos++; // move past space

            auto endPos = headers.find(' ', pos);
            if (endPos == std::string::npos)
                return 0;

            try {
                return std::stoi(headers.substr(pos, endPos - pos));
            } catch (...) {
                return 0;
            }
        }

        size_t parseContentLength(const std::string& headers) {
            size_t pos = getPosOfStr(headers, "Content-Length:");

            try {
                return std::stoul(headers.substr(pos));
            } catch (...) {
                return 0;
            }
        }

        bool parseTransferEncoding(const std::string& headers) {
            size_t pos = getPosOfStr(headers, "Transfer-Encoding:");
            return compareStr(headers, pos, "chunked");
        }

        bool parseContentType(const std::string& headers) {
            size_t pos = getPosOfStr(headers, "Content-Type:");
            return compareStr(headers, pos, "application/json");
        }

        bool shouldCloseConnection(const std::string& headers) {
            size_t pos = getPosOfStr(headers, "Connection:");
            return compareStr(headers, pos, "close");
        }

    public:
        uint32_t id;
        std::shared_ptr<AsyncClient> client;
        std::atomic<bool> connected;
        std::shared_ptr<SlotGuard> slot;
        HttpClientRequest request;
        std::shared_ptr<std::string> response;
        size_t contentLength;
        size_t bodyStart;
        int httpCode;
        bool headerParsed;
        bool responseComplete;
        bool connectionClose;
        bool isChunked;
        bool isJson;

        std::atomic<RequestState> state;
        std::atomic<bool> finalize;
        std::atomic<uint32_t> timeout;
        // true while we intentionally close/abort the client, e.g. after timeout.
        // onDisconnect must not turn that into a successful/finalized response.
        std::atomic<uint32_t> cleanupAt;

        bool isOtaRequest;
        uint32_t otaBytes;

        static inline uint32_t nextId = 0;
};

#endif /* __HTTP_REQUEST_CONTEXT_HPP__ */
