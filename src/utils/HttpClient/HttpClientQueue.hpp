//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __HTTP_CLIENT_QUEUE_HPP__
#define __HTTP_CLIENT_QUEUE_HPP__

#include <algorithm>
#include <vector>
#include <deque>
#include <queue>
#include <string>
#include <cstring>
#include <cstdlib>
#include <cctype>

#include <Arduino.h>
#include <WiFi.h>
#include "Update.h"

#include <mbedtls/base64.h>

#include <freertos/timers.h>

#include "../../core/Component.hpp"
#include "../../utils/SemaphoreLock.hpp"
#include "../../utils/DebugPrint.hpp"

#include "HttpRequestContext.hpp"
#include "HttpClientBufferStream.hpp"



// @todo: add counters for statistics (requests, failures, timeouts, etc.)

class HttpClientQueue : public Component {
    public: /*types*/
        static constexpr TickType_t MutexTimeout = 2000; // ms
        static constexpr uint16_t HttpResponseTimeout = 5000; // ms
        static constexpr uint16_t OTATimeout = 20000; // ms
        static constexpr uint16_t FailedClientRetainTime = 60000; // ms: keep AsyncClient alive after forced close

        using Callback = HttpClientRequest::Callback;
        using AcceptType = HttpClientRequest::AcceptType;
        using RequestState = HttpRequestContext::RequestState;

    public:
        HttpClientQueue()
            : Component {Type::HttpQueue}
            , networkConnected {false}
            , remainingSlots {CONFIG_LWIP_MAX_ACTIVE_TCP}
        {
            requestMutex = xSemaphoreCreateBinaryStatic(&requestMutexBuffer);

            xSemaphoreGive(requestMutex);
        }
        ~HttpClientQueue() {
            vSemaphoreDelete(requestMutex);
        };

        void setup() { }

        void loop() {
            std::deque<HttpClientRequest> localQueue;
            {
                SemaphoreLock lock(requestMutex, MutexTimeout);
                if(lock) {
                    if(!requestQueue.empty())
                        std::swap(localQueue, requestQueue);
                }
            }

            const uint32_t now = millis();

            for (auto it = activeRequests.begin(); it != activeRequests.end(); ) {
                auto ctx = *it;

                if (!ctx) {
                    it = activeRequests.erase(it);
                    continue;
                }

                // A failed request is kept alive for a grace period so AsyncTCP/lwIP
                // cannot call back into an already destroyed AsyncClient.
                if (ctx->state.load() == RequestState::Done) {
                    uint32_t cleanupAt = ctx->cleanupAt.load();
                    if (cleanupAt && (cleanupAt < now)) {
                        it = activeRequests.erase(it);
                        Log.debug(DebugPrint::Function::HttpQueue, "removed request");
                        continue;
                    }
                    ++it;
                    continue;
                }

                if (ctx->state.load() != RequestState::Running) {
                    ctx->timeout.store(0);

                    ctx->releaseSlot();

                    if (ctx->state.exchange(RequestState::Done) != RequestState::Done)
                        ctx->request.callback(-1, ctx->id, ""); // error occurred

                    ctx->cleanupAt.store(millis() + FailedClientRetainTime);
                    ++it;
                    continue;
                }

                if (ctx->finalize.exchange(false)) {
                    ctx->timeout.store(0);

                    if (ctx->client && ctx->connected.load())
                        ctx->client->close();

                    ctx->releaseSlot();

                    if (ctx->state.exchange(RequestState::Done) != RequestState::Done) {
                        if (ctx->isOtaRequest) {
                            if (ctx->otaBytes > 0 && Update.end(true)) {
                                Log.info(DebugPrint::Function::HttpQueue, "Update success, wrote: %u bytes", ctx->otaBytes);
                                ctx->request.callback(0, ctx->id, "9999999");
                            } else {
                                Log.error(DebugPrint::Function::HttpQueue, "Update failed: %s", Update.errorString());
                                ctx->request.callback(-3, ctx->id, Update.errorString());
                            }
                        } else {
                            ctx->parseHeaders();
                            if(ctx->responseComplete) {
                                std::string body = ctx->response->substr(ctx->bodyStart);
                                ctx->request.callback(ctx->httpCode, ctx->id, body);
                            } else {
                                ctx->request.callback(-2, ctx->id, ""); // response not complete
                            }
                        }
                    }

                    ctx->cleanupAt.store(millis() + FailedClientRetainTime);
                    ++it;
                    continue;
                }

                uint32_t timeout = ctx->timeout.load();
                if(timeout && (timeout < now)) {
                    ctx->finalize.store(false); // prevent zombie-finalize
                    ctx->state = RequestState::Closing;
                    Log.warn(DebugPrint::Function::HttpQueue, "HTTP timer fired for URL: %s", ctx->request.url.c_str());

                    // Important: do not destroy the AsyncClient here. Also avoid close()
                    // while the TCP connection is still pending
                    if (ctx->client && ctx->connected.load())
                        ctx->client->close();

                    ++it;
                    continue;
                }

                ++it;
                yield();
            }

            while (!localQueue.empty()) {
                auto req = std::move(localQueue.front());
                localQueue.pop_front();

                if (!networkConnected.load()) continue;

                if(this->remainingSlots > 0)
                    startAsyncRequest(req);
                else
                    Log.error(DebugPrint::Function::HttpQueue, "all slots are used! requestQ: %d, activeQ: %d", this->requestQueue.size(), this->activeRequests.size());
                yield();
            }
        }

        bool add(const std::string& url, const std::string& auth, const AcceptType& accept, Callback callback) {
            if(!this->networkConnected.load())
                return false; // do not accept requests when network is down

            SemaphoreLock lock(requestMutex, MutexTimeout);
            if (lock) {
                bool exists = std::any_of(
                    std::begin(requestQueue), std::end(requestQueue),
                    [&](const HttpClientRequest& r){ return r.url == url; }
                );

                if (!exists) {
                    exists = std::any_of(
                        std::begin(activeRequests), std::end(activeRequests),
                        [&](const std::shared_ptr<HttpRequestContext>& ctx){
                            return ctx && (ctx->state.load() == RequestState::Running) && ctx->request.url == url;
                        }
                    );
                }

                if (!exists)
                    requestQueue.emplace_back(url, std::move(auth), std::move(callback), std::move(accept));
                else
                    Log.warn(DebugPrint::Function::HttpQueue, "HTTP Client: detected duplicate: %s", url.c_str());

                return true;
            }

            return false;
        }

        bool addOta(const std::string& url, Callback callback) {
            if (!this->networkConnected.load())
                return false;

            SemaphoreLock lock(requestMutex, MutexTimeout);
            if (lock) {
                requestQueue.emplace_back(url, "", std::move(callback), AcceptType::All, true);
                return true;
            }
            return false;
        }

        void onNetworkConnectionChanged(bool connected) {
            this->networkConnected.store(connected);
            if (!connected) {
                SemaphoreLock lock(requestMutex, MutexTimeout);
                if (lock) {
                    // clear queue on disconnect
                    std::deque<HttpClientRequest> empty;
                    std::swap(this->requestQueue, empty);
                }
            }
        }

    private:
        void startAsyncRequest(const HttpClientRequest& req) {
            const std::string scheme = "http://";
            std::string host, path;
            uint16_t port = 80;
            std::string userpass;

            if (req.url.rfind(scheme, 0) == 0) {
                auto rest = req.url.substr(scheme.size());

                size_t atPos = rest.find('@');
                if (atPos != std::string::npos) {
                    userpass = rest.substr(0, atPos); // "admin:pwd"
                    rest = rest.substr(atPos + 1); // "host:port"
                }

                // split off path
                size_t slash = rest.find('/');
                std::string hostpart = (slash != std::string::npos) ? rest.substr(0, slash) : rest;
                path = (slash != std::string::npos) ? rest.substr(slash) : "/";

                // handle optional port ---
                size_t colon = hostpart.find(':');
                if (colon != std::string::npos) {
                    port = atoi(hostpart.substr(colon + 1).c_str());
                    host = hostpart.substr(0, colon);
                } else {
                    host = hostpart;
                }
            } else {
                Log.error(DebugPrint::Function::HttpQueue, "Unsupported URL scheme: %s", req.url.c_str());
                return;
            }

            auto client = std::make_shared<AsyncClient>();
            auto slot = std::make_shared<SlotGuard>(&remainingSlots);

            auto context = std::make_shared<HttpRequestContext>(
                client, slot, req
            );

            context->isOtaRequest = req.isOta;
            activeRequests.emplace_back(context);

            // weak refs for lambda captures to avoid cyclic references
            std::weak_ptr<HttpRequestContext> weakContext(context);
            std::weak_ptr<AsyncClient> weakClient(client);

            client->onError([this, weakContext](void*, AsyncClient* client, int8_t error) {
                auto context = weakContext.lock();
                if (!context) return;

                if (context->state.load() != RequestState::Running) {
                    Log.debug(DebugPrint::Function::HttpQueue, "late onError: %d for ID: %d (already %s)", error, context->id, context->state.load() == RequestState::Done ? "done" : "closing");
                    return;
                }

                uint32_t t = context->timeout.load();
                uint32_t now = millis();
                Log.error(DebugPrint::Function::HttpQueue, "AsyncClient error: %d for URL: %s, bytes: %d, timeout: %s %u ms",
                    error, context->request.url.c_str(), context->response->size(),
                    (t > now ? "in" : "expired"),
                    (t > now ? t - now : now - t));

                context->state = RequestState::Closing;
            });

            client->onDisconnect([this, weakContext](void*, AsyncClient* client) {
                auto context = weakContext.lock();
                if (!context) return;

                if (context->state.load() != RequestState::Running)
                    return;

                if (!context->connected.load()) {
                    // was never connected
                    context->state = RequestState::Closing;
                    return;
                }

                context->finalize.store(true);
            });

            client->onData([this, weakContext](void*, AsyncClient* client, void* data, size_t len) {
                auto context = weakContext.lock();
                if (!context)
                    return;

                if (context->state.load() != RequestState::Running)
                    return;

                if (context->isOtaRequest) {
                    if (!context->headerParsed) {
                        context->response->append((char*)data, len);
                        if (!context->parseHeaders()) return;
                        context->isResponseComplete(); // get body start

                        size_t headerEndInResponse = context->bodyStart;
                        size_t alreadyBuffered = context->response->size() - len;
                        size_t bodyOffsetInChunk = (headerEndInResponse > alreadyBuffered)
                                                ? (headerEndInResponse - alreadyBuffered) : 0;
                        size_t bodyLen = len - bodyOffsetInChunk;
                        const uint8_t* bodyPtr = (uint8_t*)data + bodyOffsetInChunk;

                        int totalSize = context->contentLength > 0 ? context->contentLength : 0xffffffff;

                        if (!Update.begin(totalSize)) {
                            Log.error(DebugPrint::Function::HttpQueue, "Update.begin failed");
                            context->state = RequestState::Closing;
                            return;
                        }

                        context->response->clear();
                        context->response->shrink_to_fit();

                        if (bodyLen > 0) {
                            BufferStream stream(bodyPtr, bodyLen);
                            Update.write(stream);
                            context->otaBytes += bodyLen;
                            client->ack(len);
                        }
                    } else {
                        Update.write((uint8_t*)data, len);
                        context->otaBytes += len;
                        context->timeout.store(millis() + OTATimeout);
                        client->ack(len);


                        if (context->contentLength > 0 && context->otaBytes >= (size_t)context->contentLength) {
                            context->finalize.store(true);
                        } else
                            context->request.callback(context->contentLength, context->id, std::to_string(context->otaBytes));
                    }
                    return;
                }

                context->response->append((char*)data, len);

                if (!context->parseHeaders())
                    return; // Headers not complete yet

                if(context->isResponseComplete()) {
                    client->ack(len);
                    context->finalize.store(true);
                } else if(context->isChunked) {
                    client->ackLater();
                    context->timeout.store(millis() + HttpResponseTimeout);
                }
            });

            client->onConnect([this, host, path, userpass, weakContext](void*, AsyncClient* client) {
                Log.debug(DebugPrint::Function::HttpQueue, "onConnect");

                auto context = weakContext.lock();
                if (!context) return;

                if (context->state.load() != RequestState::Running)
                    return;

                context->connected.store(true);

                std::string accept = "*/*";
                switch(context->request.accept) {
                    default:
                        [[fallthrough]];
                    case AcceptType::All:
                        break;

                    case AcceptType::Csv:
                        accept = "text/csv";
                        break;

                    case AcceptType::Json:
                        accept = "application/json";
                        break;
                }

                std::string request = std::string("GET ") + path.c_str() + " HTTP/1.1\r\n" +
                                "Host: " + host.c_str() + "\r\n" +
                                "User-Agent: Ahoy\r\n" +
                                "Accept: " + accept + "\r\n";

                const std::string& authHeader = !context->request.auth.empty() ? context->request.auth : userpass;
                if (!authHeader.empty()) {
                    std::string encoded = base64Encode(authHeader);
                    request += "Authorization: Basic " + encoded + "\r\n";
                }

                request += "\r\n";
                client->write(request.c_str());
            });

            Log.debug(DebugPrint::Function::HttpQueue, "[HTTP] GET: %s:%u%s", host.c_str(), port, path.c_str());

            IPAddress resolvedIP;
            if (!WiFi.hostByName(host.c_str(), resolvedIP)) {
                Log.error(DebugPrint::Function::HttpQueue, "DNS failed for: %s", host.c_str());
                context->state = RequestState::Closing;
                return;
            }
            if (!client->connect(resolvedIP, port)) {
                Log.error(DebugPrint::Function::HttpQueue, "Failed to start HTTP connection to: %s", host.c_str());
                context->state = RequestState::Closing;
                return;
            }

            context->timeout.store(millis() + ((context->isOtaRequest) ? OTATimeout :  HttpResponseTimeout));
        }

        static std::string base64Encode(const std::string& in) {
            if (in.empty()) return "";

            size_t outLen = (in.size() + 2) / 3 * 4 + 1;
            std::string out(outLen, '\0');
            size_t actual = 0;
            int res = mbedtls_base64_encode(reinterpret_cast<unsigned char*>(&out[0]), outLen, &actual,
                                reinterpret_cast<const unsigned char*>(in.data()), in.size());

            if (res != 0) {
                return std::string();
            }
            out.resize(actual);
            return out;
        }

    private:
        std::deque<HttpClientRequest> requestQueue;
        std::vector<std::shared_ptr<HttpRequestContext>> activeRequests;

        SemaphoreHandle_t requestMutex;
        StaticSemaphore_t requestMutexBuffer;

        std::atomic<bool> networkConnected;
        std::atomic<uint8_t> remainingSlots;
};

#endif /*__HTTP_CLIENT_QUEUE_HPP__*/
