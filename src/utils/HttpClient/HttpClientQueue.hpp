//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __HTTPCLIENTQUEUE_HPP__
    #define __HTTPCLIENTQUEUE_HPP__

    #include <algorithm>
    #include <vector>
    #include <deque>
    #include <string>

    #include <Arduino.h>
    #include <WiFi.h>
    #include <esp_heap_caps.h>

    #include <freertos/timers.h>

    #include "core/Component.hpp"
    #include "utils/SemaphoreLock.hpp"
    #include "utils/DebugPrint.hpp"

    #include "utils/HttpClient/HttpRequestContext.hpp"
    #include "utils/HttpClient/http/HttpUrlParser.hpp"
    #include "utils/HttpClient/http/HttpRequestBuilder.hpp"
    #include "utils/HttpClient/platform/ITimer.hpp"
    #include "utils/HttpClient/platform/IDnsResolver.hpp"
    #include "utils/HttpClient/platform/IOtaFlasher.hpp"
    #include "utils/HttpClient/platform/esp32/AsyncTcpConnection.hpp"
    #include "utils/HttpClient/platform/esp32/EspOtaFlasher.hpp"

// @todo: add counters for statistics (requests, failures, timeouts, etc.)

class HttpClientQueue : public Component, public std::enable_shared_from_this<HttpClientQueue> {
    public:                                                       // types
        static constexpr TickType_t MutexTimeout         = 2000;  // ms
        static constexpr TickType_t MutexTimeoutLoop     = 500;   // ms
        static constexpr uint16_t FailedClientRetainTime = 1500;  // ms: retain finished requests after close
        static constexpr uint32_t DiagnosticsInterval    = 60000; // ms

        using Callback     = HttpClientRequest::Callback;
        using AcceptType   = HttpClientRequest::AcceptType;
        using RequestState = HttpRequestContext::RequestState;

        enum class Result : int {
            Error      = -1, // connection error, timeout, network down
            Incomplete = -2, // connection closed before the response was complete
            OtaFailed  = -3, // OTA only
            Cancelled  = -4  // request was cancelled with cancel()
        };

    private:
        struct PrivateTag {}; // prevents direct construction; use create()
        struct DITag {};      // for DI constructor

    public:
        HttpClientQueue(PrivateTag)
            : Component {Type::HttpQueue}
            , nextRequestId {1}
            , networkConnected {false}
            , remainingSlots {CONFIG_LWIP_MAX_ACTIVE_TCP}
            , otaExclusive {false} //
        {
            requestMutex = xSemaphoreCreateBinaryStatic(&requestMutexBuffer);
            xSemaphoreGive(requestMutex);
        }

        // Testable constructor: inject platform dependencies.
        HttpClientQueue(DITag, ITimer& timer, IDnsResolver& dns, IOtaFlasher* ota = nullptr)
            : Component {Type::HttpQueue}
            , nextRequestId {1}
            , networkConnected {false}
            , remainingSlots {CONFIG_LWIP_MAX_ACTIVE_TCP}
            , otaExclusive {false}
            , mTimer(&timer)
            , mDns(&dns)
            , mOta(ota) //
        {
            requestMutex = xSemaphoreCreateBinaryStatic(&requestMutexBuffer);
            xSemaphoreGive(requestMutex);
        }

        static std::shared_ptr<HttpClientQueue> create() { return std::make_shared<HttpClientQueue>(PrivateTag {}); }

        // Factory for tests: supply mock ITimer, IDnsResolver, IOtaFlasher.
        static std::shared_ptr<HttpClientQueue> create(ITimer& timer, IDnsResolver& dns, IOtaFlasher* ota = nullptr) {
            return std::make_shared<HttpClientQueue>(DITag {}, timer, dns, ota);
        }

        ~HttpClientQueue() { vSemaphoreDelete(requestMutex); };

        void setup() {}

        uint32_t loop() {
            {
                SemaphoreLock lock(requestMutex, MutexTimeoutLoop);
                if (lock) {
                    if (!requestQueue.empty())
                        std::swap(localQueue, requestQueue);
                    if (!cancelRequests.empty())
                        std::swap(localCancel, cancelRequests);
                }
            }

            const uint32_t now      = mTimer ? mTimer->now() : millis();
            size_t retainedRequests = 0;

            // OTA runs exclusively: existing non-OTA requests are aborted from the
            // queue loop, never directly from an AsyncTCP/WebSocket callback.
            if (otaExclusive.load()) {
                for (const auto& ctx : activeRequests) {
                    if (ctx && !ctx->isOtaRequest && ctx->state.load() == RequestState::Running) {
                        ctx->finalize.store(false);
                        ctx->state.store(RequestState::Closing);
                    }
                }
            }

            if (!networkConnected.load()) {
                for (const auto& ctx : activeRequests) {
                    if (ctx && ctx->state.load() == RequestState::Running) {
                        ctx->finalize.store(false);
                        ctx->state.store(RequestState::Closing);
                    }
                }
            }

            if (!localCancel.empty()) {
                for (const auto& ctx : activeRequests) {
                    if (ctx && ctx->state.load() == RequestState::Running && isCancelled(ctx->id)) {
                        ctx->cancelled.store(true);
                        ctx->finalize.store(false); // a complete but not yet delivered response is dropped
                        ctx->state.store(RequestState::Closing);
                        Log.debug(DebugPrint::Function::HttpQueue, "request %u cancelled",
                                  static_cast<unsigned>(ctx->id));
                    }
                }
            }

            for (auto it = activeRequests.begin(); it != activeRequests.end();) {
                auto ctx = *it;

                if (!ctx) {
                    it = activeRequests.erase(it);
                    continue;
                }

                // close() may synchronously invoke onDisconnect, hence recursive locking.
                std::lock_guard<std::recursive_mutex> callbackLock(ctx->callbackMutex);

                if (ctx->state.load() == RequestState::Done) {
                    uint32_t cleanupAt = ctx->cleanupAt.load();
                    if (cleanupAt && (cleanupAt < now)) {
                        if (!ctx->tcpDisconnected.load()) {
                            ++retainedRequests;
                            ++it;
                            continue; // wait for AsyncTCP to report the disconnect
                        }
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

                    if (ctx->state.exchange(RequestState::Done) != RequestState::Done) {
                        std::string payload = "";
                        const Result result = ctx->cancelled.load() ? Result::Cancelled : Result::Error;
                        ctx->request.callback(ctx->id, static_cast<int>(result),
                                              payload); // error occurred or cancelled
                    }

                    if (ctx->conn)
                        ctx->conn->close();

                    if (ctx->response) {
                        ctx->response->clear();
                        ctx->response->shrink_to_fit();
                        ctx->response.reset();
                    }
                    ctx->request.url.clear();
                    ctx->request.url.shrink_to_fit();
                    ctx->request.auth.clear();
                    ctx->request.auth.shrink_to_fit();
                    ctx->cleanupAt.store(now + FailedClientRetainTime);
                    ++it;
                    continue;
                }

                if (ctx->finalize.exchange(false)) {
                    ctx->timeout.store(0);

                    const bool closeConnection = ctx->conn && ctx->connected.load();
                    const bool abortConnection = closeConnection && ctx->responseComplete && !ctx->isOtaRequest;

                    if (closeConnection && !abortConnection)
                        ctx->conn->close();

                    ctx->releaseSlot();

                    if (ctx->state.exchange(RequestState::Done) != RequestState::Done) {
                        if (ctx->isOtaRequest) {
                            IOtaFlasher* ota = ctx->ota;
                            if (ota && ctx->otaBytes > 0 && ota->end(true)) {
                                Log.info(DebugPrint::Function::HttpQueue, "Update success, wrote: %u bytes",
                                         ctx->otaBytes);
                                std::string payload = "9999999";
                                ctx->request.callback(ctx->id, 0, payload);
                            } else {
                                const char* errStr = ota ? ota->errorString() : "no OTA flasher";
                                Log.error(DebugPrint::Function::HttpQueue, "Update failed: %s", errStr);
                                ctx->request.callback(ctx->id, static_cast<int>(Result::OtaFailed), errStr);
                            }
                        } else {
                            ctx->parseHeaders();
                            if (ctx->responseComplete) {
                                std::string body = ctx->response->substr(ctx->bodyStart);
                                ctx->request.callback(ctx->id, ctx->httpCode, body);
                            } else {
                                ctx->request.callback(ctx->id, static_cast<int>(Result::Incomplete),
                                                      ""); // response not complete
                            }
                        }
                    }

                    if (ctx->response) {
                        ctx->response->clear();
                        ctx->response->shrink_to_fit();
                        ctx->response.reset();
                    }
                    ctx->request.url.clear();
                    ctx->request.url.shrink_to_fit();
                    ctx->request.auth.clear();
                    ctx->request.auth.shrink_to_fit();
                    ctx->request.callback = nullptr;

                    // Aborted after the state is Done: abort() calls onError/onDisconnect
                    // synchronously and both handlers ignore a request that is no longer Running.
                    if (abortConnection)
                        ctx->conn->abort();

                    ctx->cleanupAt.store(now + 100);
                    ++it;
                    continue;
                }

                uint32_t timeout = ctx->timeout.load();
                if (timeout && (timeout < now)) {
                    ctx->finalize.store(false); // prevent zombie-finalize
                    ctx->state = RequestState::Closing;
                    Log.warn(DebugPrint::Function::HttpQueue, "HTTP timer fired for URL: %s", ctx->request.url.c_str());

                    // Closing and destruction are handled by the Closing branch on
                    // the next loop iteration. This keeps the lifetime change in one
                    // place and avoids resetting the connection before close().

                    ++it;
                    continue;
                }

                ++it;
                yield();
            }

            while (!localQueue.empty()) {
                auto req = std::move(localQueue.front());
                localQueue.pop_front();

                if (isCancelled(req.id)) { // cancelled before it was started
                    Log.debug(DebugPrint::Function::HttpQueue, "request %u cancelled before start",
                              static_cast<unsigned>(req.id));
                    if (req.callback)
                        req.callback(req.id, static_cast<int>(Result::Cancelled), "");
                    continue;
                }

                if (!networkConnected.load())
                    continue;
                if (otaExclusive.load() && !req.isOta)
                    continue;

                if (this->remainingSlots > 0)
                    startAsyncRequest(std::move(req));
                else
                    Log.error(DebugPrint::Function::HttpQueue, "all slots are used! requestQ: %d, activeQ: %d",
                              this->requestQueue.size(), this->activeRequests.size());
                yield();
            }

            localCancel.clear(); // ids of requests that are already finished are dropped

            if (hasStartedRequest && static_cast<uint32_t>(now - lastDiagnostics) >= DiagnosticsInterval) {
                lastDiagnostics = now;
                Log.debug(DebugPrint::Function::HttpQueue, "contexts: total=%u retained=%u slots=%u",
                          static_cast<unsigned>(activeRequests.size()), static_cast<unsigned>(retainedRequests),
                          static_cast<unsigned>(remainingSlots.load()));
                Log.debug(
                    DebugPrint::Function::HttpQueue, "internal heap: free=%u largest=%u",
                    static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
                    static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)));
                Log.debug(DebugPrint::Function::HttpQueue, "DMA heap: free=%u largest=%u",
                          static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_DMA)),
                          static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_DMA)));
            }

            return 0;
        }

        uint32_t add(const std::string& url, const std::string& auth, const AcceptType& accept, Callback callback) {
            if (!this->networkConnected.load() || otaExclusive.load())
                return 0; // do not accept requests when network is down or OTA is active

            SemaphoreLock lock(requestMutex, MutexTimeout);
            if (lock) {
                uint32_t existingId = 0;
                auto queued         = std::find_if(std::begin(requestQueue), std::end(requestQueue),
                                                   [&](const HttpClientRequest& r) { return r.url == url; });
                if (queued != std::end(requestQueue)) {
                    existingId = queued->id;
                } else {
                    auto active = std::find_if(std::begin(activeRequests), std::end(activeRequests),
                                               [&](const std::shared_ptr<HttpRequestContext>& ctx) {
                                                   return ctx && (ctx->state.load() == RequestState::Running) &&
                                                          ctx->request.url == url;
                                               });
                    if (active != std::end(activeRequests))
                        existingId = (*active)->id;
                }

                if (0 != existingId) {
                    Log.warn(DebugPrint::Function::HttpQueue, "HTTP Client: detected duplicate: %s", url.c_str());
                    return existingId;
                }

                const uint32_t id = newRequestId();
                requestQueue.emplace_back(url, std::move(auth), std::move(callback), std::move(accept));
                requestQueue.back().id = id;
                return id;
            }

            return 0;
        }

        bool cancel(uint32_t id) {
            if (0 == id)
                return false;

            SemaphoreLock lock(requestMutex, MutexTimeout);
            if (!lock)
                return false;

            if (std::find(std::begin(cancelRequests), std::end(cancelRequests), id) == std::end(cancelRequests))
                cancelRequests.push_back(id);
            return true;
        }

        void prepareForOta() {
            otaExclusive.store(true);

            // Remove queued requests immediately. Active requests are moved to
            // Closing by loop(), where their AsyncTCP objects can be released safely.
            SemaphoreLock lock(requestMutex, MutexTimeout);
            if (lock) {
                std::deque<HttpClientRequest> otaRequests;
                while (!requestQueue.empty()) {
                    auto req = std::move(requestQueue.front());
                    requestQueue.pop_front();
                    if (req.isOta)
                        otaRequests.emplace_back(std::move(req));
                }
                std::swap(requestQueue, otaRequests);
            }
        }

        bool addOta(const std::string& url, Callback callback) {
            if (!this->networkConnected.load())
                return false;

            SemaphoreLock lock(requestMutex, MutexTimeout);
            if (lock) {
                requestQueue.emplace_back(url, "", std::move(callback), AcceptType::All, true);
                requestQueue.back().id = newRequestId();
                return true;
            }
            return false;
        }

        void onNetworkConnectionChanged(bool connected) {
            this->networkConnected.store(connected);
            if (!connected) {
                SemaphoreLock lock(requestMutex, MutexTimeout);
                if (lock) {
                    std::deque<HttpClientRequest> empty;
                    std::swap(this->requestQueue, empty);
                }
            }
        }

    private:
        void startAsyncRequest(HttpClientRequest req) {
            auto parsed = HttpUrlParser::parse(req.url);
            if (!parsed) {
                Log.error(DebugPrint::Function::HttpQueue, "Unsupported URL scheme: %s", req.url.c_str());
                return;
            }
            const std::string host     = parsed->host;
            const std::string path     = parsed->path;
            const std::string userpass = parsed->userpass;
            const uint16_t port        = parsed->port;

            // OTA flasher: use injected impl or fall back to the default ESP32 one.
            IOtaFlasher* ota = req.isOta ? (mOta ? mOta : &mDefaultOtaFlasher) : nullptr;

            auto tcpConn = std::make_unique<AsyncTcpConnection>(new AsyncClient());
            auto slot    = std::make_shared<SlotGuard>(&remainingSlots);
            auto context = std::make_shared<HttpRequestContext>(std::move(tcpConn), slot, std::move(req), ota);
            activeRequests.emplace_back(context);
            hasStartedRequest = true;

            // --- Bug 5 fix: only weakContext captured; no weakSelf / shared_from_this() ---
            std::weak_ptr<HttpRequestContext> weakContext(context);
            ITimer* timer = mTimer; // copy pointer — avoids capturing `this`

            context->conn->onError([weakContext](int8_t error) {
                auto ctx = weakContext.lock();
                if (!ctx)
                    return;
                std::lock_guard<std::recursive_mutex> lock(ctx->callbackMutex);
                if (ctx->state.load() != RequestState::Running)
                    return;
                Log.error(DebugPrint::Function::HttpQueue, "AsyncClient error %d (%s) for URL: %s", error,
                          AsyncClient::errorToString(error), ctx->request.url.c_str());
                ctx->handleError(error);
            });

            context->conn->onDisconnect([weakContext]() {
                auto ctx = weakContext.lock();
                if (!ctx)
                    return;
                std::lock_guard<std::recursive_mutex> lock(ctx->callbackMutex);
                ctx->tcpDisconnected.store(true);
                ctx->handleDisconnect();
            });

            context->conn->onData([weakContext, timer](const uint8_t* data, size_t len) {
                auto ctx = weakContext.lock();
                if (!ctx)
                    return;
                std::lock_guard<std::recursive_mutex> lock(ctx->callbackMutex);
                uint32_t now = timer ? timer->now() : millis();
                ctx->handleData(data, len, now);
            });

            context->conn->onConnect([weakContext, host, path, userpass]() {
                auto ctx = weakContext.lock();
                if (!ctx)
                    return;
                std::lock_guard<std::recursive_mutex> lock(ctx->callbackMutex);
                Log.debug(DebugPrint::Function::HttpQueue, "onConnect");
                ctx->handleConnect(host, path, userpass);
            });

            Log.debug(DebugPrint::Function::HttpQueue, "[HTTP] GET: %s:%u%s", host.c_str(), port, path.c_str());

            // DNS resolution: use injected resolver or blocking WiFi fallback
            uint32_t resolvedIp = 0;
            if (mDns) {
                if (!mDns->resolve(host, resolvedIp)) {
                    Log.error(DebugPrint::Function::HttpQueue, "DNS failed for: %s", host.c_str());
                    context->tcpDisconnected.store(true);
                    context->state = RequestState::Closing;
                    return;
                }
            } else {
                IPAddress ip;
                if (!WiFi.hostByName(host.c_str(), ip)) {
                    Log.error(DebugPrint::Function::HttpQueue, "DNS failed for: %s", host.c_str());
                    context->tcpDisconnected.store(true);
                    context->state = RequestState::Closing;
                    return;
                }
                resolvedIp = static_cast<uint32_t>(ip);
            }

            uint32_t now = timer ? timer->now() : millis();
            context->timeout.store(now + (context->isOtaRequest ? HttpRequestContext::OTATimeout
                                                                : HttpRequestContext::HttpResponseTimeout));

            if (!context->conn->connect(resolvedIp, port)) {
                Log.error(DebugPrint::Function::HttpQueue, "Failed to start HTTP connection to: %s", host.c_str());
                Log.error(DebugPrint::Function::HttpQueue, "request %u: connect returned false; error code unavailable",
                          static_cast<unsigned>(context->id));
                Log.error(DebugPrint::Function::HttpQueue, "DMA heap: free=%u largest=%u",
                          static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_DMA)),
                          static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_DMA)));
                context->tcpDisconnected.store(true);
                context->state = RequestState::Closing;
                return;
            }
        }

        uint32_t newRequestId() {
            uint32_t id = nextRequestId.fetch_add(1);
            if (0 == id) // 0 means "no request", skip it after an overflow
                id = nextRequestId.fetch_add(1);
            return id;
        }

        bool isCancelled(uint32_t id) const {
            return (0 != id) &&
                   (std::find(std::begin(localCancel), std::end(localCancel), id) != std::end(localCancel));
        }

    private:
        std::deque<HttpClientRequest> requestQueue;
        std::deque<HttpClientRequest> localQueue;
        std::vector<std::shared_ptr<HttpRequestContext>> activeRequests;

        std::vector<uint32_t> cancelRequests;
        std::vector<uint32_t> localCancel;
        std::atomic<uint32_t> nextRequestId;

        SemaphoreHandle_t requestMutex;
        StaticSemaphore_t requestMutexBuffer;

        std::atomic<bool> networkConnected;
        std::atomic<uint8_t> remainingSlots;
        std::atomic<bool> otaExclusive;
        bool hasStartedRequest   = false;
        uint32_t lastDiagnostics = 0;

        EspOtaFlasher mDefaultOtaFlasher; // used when mOta is nullptr

        // Injected platform dependencies (nullptr when using default ESP32 constructor).
        ITimer* mTimer     = nullptr;
        IDnsResolver* mDns = nullptr;
        IOtaFlasher* mOta  = nullptr;
};

#endif /*__HTTPCLIENTQUEUE_HPP__*/
