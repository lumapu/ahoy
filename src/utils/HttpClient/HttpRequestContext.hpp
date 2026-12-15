//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __HTTPREQUESTCONTEXT_HPP__
    #define __HTTPREQUESTCONTEXT_HPP__

    #include <string>
    #include <atomic>
    #include <memory>
    #include <mutex>

    #include "utils/HttpClient/http/HttpTypes.hpp"
    #include "utils/HttpClient/http/HttpHeaderParser.hpp"
    #include "utils/HttpClient/http/HttpChunkedDecoder.hpp"
    #include "utils/HttpClient/http/HttpRequestBuilder.hpp"
    #include "utils/HttpClient/platform/ITcpConnection.hpp"
    #include "utils/HttpClient/platform/IOtaFlasher.hpp"

class HttpRequestContext {
    public: /* types */
        enum class RequestState : uint8_t {
            Running,
            Closing, // intentional close/abort, no callback yet
            Done     // callback fired
        };

        static constexpr uint16_t HttpResponseTimeout = 5000;      // ms
        static constexpr uint16_t OTATimeout          = 20000;     // ms
        static constexpr size_t MaxResponseSize       = 64 * 1024; // 64 KB
        static constexpr size_t OtaAckPacingBytes     = 4096;

    public:
        HttpRequestContext(std::unique_ptr<ITcpConnection> conn, std::shared_ptr<SlotGuard> slot,
                           HttpClientRequest request, IOtaFlasher* ota = nullptr)
            : id((0 != request.id) ? request.id : nextId++)
            , conn(std::move(conn))
            , connected {false}
            , slot(std::move(slot))
            , request(std::move(request))
            , response(std::make_shared<std::string>())
            , contentLength(0)
            , hasContentLength(false)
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
            , tcpDisconnected {false}
            , isOtaRequest(this->request.isOta)
            , otaBytes(0)
            , lastReportedOtaBytes(0)
            , pendingAckBytes {0}
            , ota(ota)
            , cancelled {false} {}

        virtual ~HttpRequestContext() = default;

        // ---- Callback handlers (called from one-liner lambdas in HttpClientQueue) ----

        void handleConnect(const std::string& host, const std::string& path, const std::string& userpass) {
            connected.store(true);
            if (state.load() != RequestState::Running)
                return;
            const std::string& authCred = !request.auth.empty() ? request.auth : userpass;
            const std::string accept    = HttpRequestBuilder::acceptTypeToString(request.accept);
            conn->write(HttpRequestBuilder::buildGetRequest(path, host, accept, authCred).c_str());
        }

        void handleError(int8_t /*error*/) { state = RequestState::Closing; }

        void handleDisconnect() {
            if (state.load() != RequestState::Running)
                return;
            if (!connected.load()) {
                // TCP layer failed before logical connect completed
                state = RequestState::Closing;
                return;
            }
            // A body without Content-Length / chunking is delimited by the connection close.
            if (headerParsed && !isChunked && !hasContentLength && !isOtaRequest)
                responseComplete = true;
            finalize.store(true);
        }

        // `now` = millis() or ITimer::now() — passed in to keep context platform-agnostic.
        void handleData(const uint8_t* data, size_t len, uint32_t now) {
            if (state.load() != RequestState::Running)
                return;

            if (isOtaRequest) {
                handleOtaData(data, len, now);
                return;
            }

            if (response->size() + len > MaxResponseSize) {
                state = RequestState::Closing;
                return;
            }
            response->append(reinterpret_cast<const char*>(data), len);

            if (!parseHeaders())
                return;

            if (isResponseComplete()) {
                conn->ack(len);
                finalize.store(true);
            } else if (isChunked) {
                conn->ackLater();
                timeout.store(now + HttpResponseTimeout);
            }
        }

        // ---- Header / completion helpers ----

        bool parseHeaders() {
            if (headerParsed)
                return true;

            auto parsed = HttpHeaderParser::tryParse(*response);
            if (!parsed)
                return false;

            headerParsed     = true;
            httpCode         = parsed->httpCode;
            contentLength    = parsed->contentLength;
            hasContentLength = parsed->hasContentLength;
            isChunked        = parsed->isChunked;
            isJson           = parsed->isJson;
            connectionClose  = parsed->connectionClose;
            return true;
        }

        bool isResponseComplete() {
            if (!headerParsed)
                return false;
            if (responseComplete)
                return true;

            bodyStart = response->find("\r\n\r\n");
            if (bodyStart == std::string::npos)
                return false;
            bodyStart += 4; // skip \r\n\r\n

            if (isChunked)
                return isChunkedResponseComplete();

            size_t receivedBodyLength = response->length() - bodyStart;
            if (hasContentLength) {
                if (receivedBodyLength >= contentLength) {
                    responseComplete = true;
                    return true;
                }
            } else if (httpCode == 204 || httpCode == 304 || (httpCode >= 100 && httpCode < 200)) {
                // these responses never carry a body
                responseComplete = true;
                return true;
            }
            // No Content-Length: the body ends when the connection closes (see handleDisconnect)
            return false;
        }

        bool isChunkedResponseComplete() {
            if (responseComplete)
                return true;

            auto result = HttpChunkedDecoder::decode(*response, bodyStart, isJson);
            if (!result.complete)
                return false;

            responseComplete = true;
            // Always replace the raw (chunked) buffer with the decoded body,
            // also for non-JSON content and empty bodies.
            *response = std::move(result.extractedBody);
            bodyStart = 0;
            return true;
        }

        void releaseSlot() {
            if (slot) {
                slot->release();
                slot.reset();
            }
        }

    private:
        void handleOtaData(const uint8_t* data, size_t len, uint32_t now) {
            if (!headerParsed) {
                // First chunk: may contain headers + start of body
                response->append(reinterpret_cast<const char*>(data), len);
                if (!parseHeaders())
                    return;
                isResponseComplete(); // computes bodyStart

                if (httpCode < 200 || httpCode >= 300) {
                    state = RequestState::Closing;
                    return;
                }

                size_t alreadyBuffered   = response->size() - len;
                size_t bodyOffsetInChunk = (bodyStart > alreadyBuffered) ? (bodyStart - alreadyBuffered) : 0;
                size_t bodyLen           = len - bodyOffsetInChunk;
                const uint8_t* bodyPtr   = data + bodyOffsetInChunk;

                size_t totalSize = contentLength > 0 ? contentLength : 0xFFFFFFFF;

                if (!ota || !ota->begin(totalSize)) {
                    state = RequestState::Closing;
                    return;
                }

                response->clear();
                response->shrink_to_fit();

                if (bodyLen > 0) {
                    const size_t written = ota->write(bodyPtr, bodyLen);
                    if (written != bodyLen) {
                        state.store(RequestState::Closing);
                        return;
                    }
                    otaBytes += written;
                }

                timeout.store(now + OTATimeout);
                conn->ack(len); // first chunk: ack immediately, pacing starts afterwards

                if ((contentLength > 0) && (otaBytes >= contentLength))
                    finalize.store(true);
            } else {
                // Subsequent chunks: pure body data
                if (!ota) {
                    state.store(RequestState::Closing);
                    return;
                }

                const size_t written = ota->write(data, len);
                if (written != len) {
                    state.store(RequestState::Closing);
                    return;
                }

                otaBytes += written;
                timeout.store(now + OTATimeout);

                // Rate-limit: defer the TCP ack instead of firing it after every
                // single chunk. This holds the receive window down, so the remote
                // server/TCP stack backs off and sends less data per second
                pendingAckBytes += len;
                if (pendingAckBytes >= OtaAckPacingBytes) {
                    conn->ack(pendingAckBytes);
                    pendingAckBytes = 0;
                } else {
                    conn->ackLater();
                }

                if (contentLength > 0 && otaBytes >= contentLength) {
                    if (pendingAckBytes > 0) { // don't leave anything un-acked before closing
                        conn->ack(pendingAckBytes);
                        pendingAckBytes = 0;
                    }
                    finalize.store(true);
                } else {
                    const uint32_t stepBytes = (contentLength > 0)
                                                   ? std::max<uint32_t>(static_cast<uint32_t>(contentLength) / 50, 4096)
                                                   : 32768;

                    if (otaBytes - lastReportedOtaBytes >= stepBytes) {
                        lastReportedOtaBytes = otaBytes;
                        request.callback(id, static_cast<int>(contentLength), std::to_string(otaBytes));
                    }
                }
            }
        }

    public:
        std::recursive_mutex callbackMutex;
        uint32_t id;
        std::unique_ptr<ITcpConnection> conn;
        std::atomic<bool> connected;
        std::shared_ptr<SlotGuard> slot;
        HttpClientRequest request;
        std::shared_ptr<std::string> response;
        size_t contentLength;
        bool hasContentLength;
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
        std::atomic<uint32_t> cleanupAt;
        std::atomic<bool> tcpDisconnected;

        bool isOtaRequest;
        uint32_t otaBytes;
        uint32_t lastReportedOtaBytes;
        size_t pendingAckBytes;
        IOtaFlasher* ota; // nullable; non-null for OTA requests

        std::atomic<bool> cancelled;

        static inline std::atomic<uint32_t> nextId = 0;
};

#endif /*__HTTPREQUESTCONTEXT_HPP__*/
