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

class HttpClientResponse {
    public: /*types*/
        using Callback = HttpClientRequest::Callback;

        HttpClientResponse(int code, std::string payload, Callback callback)
            : code {code}
            , payload {std::move(payload)}
            , callback {std::move(callback)}
        {}
        virtual ~HttpClientResponse() = default;

    public:
        int code;
        std::string payload;
        Callback callback;
};

class HttpClientQueue : public Component {
    public: /*types*/
        static constexpr TickType_t MutexTimeout = 2000; // ms
        static constexpr uint16_t HttpResponseTimeout = 5000; // ms
        static constexpr uint16_t OTATimeout = 20000; // ms

        using Callback = HttpClientRequest::Callback;
        using AcceptType = HttpClientRequest::AcceptType;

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

            for(auto& ctx : activeRequests) {
                if(!ctx) continue;

                if(ctx->hasError.load()) {
                    ctx->client->close();
                    ctx->request.callback(-1, ""); // error occured

                    removeActiveRequest(ctx);
                } else if (ctx->finalize.exchange(false)) {
                    if (ctx->client) { //ctx->connectionClose &&
                        ctx->client->close();

                        if (ctx->isOtaRequest) {
                            if (ctx->otaBytes > 0 && Update.end(true)) {
                                Log.info(DebugPrint::Function::HttpQueue, "Update success, wrote: %u bytes", ctx->otaBytes);
                                ctx->request.callback(0, "9999999");
                            } else {
                                Log.error(DebugPrint::Function::HttpQueue, "Update failed: %s", Update.errorString());
                                ctx->request.callback(-3, Update.errorString());
                            }
                        } else {
                            ctx->parseHeaders();
                            if(ctx->responseComplete) {
                                std::string body = ctx->response->substr(ctx->bodyStart);
                                ctx->request.callback(ctx->httpCode, body);
                            } else {
                                ctx->request.callback(-2, ""); // response not complete
                            }
                        }

                        removeActiveRequest(ctx);
                    }
                } else {
                    uint32_t timeout = ctx->timeout.load();
                    if(timeout && (timeout < millis())) {
                        ctx->hasError.store(true);
                        Log.warn(DebugPrint::Function::HttpQueue, "HTTP timer fired, closing client for URL: %s", ctx->request.url.c_str());
                    }
                }
                yield();
            }

            while (!localQueue.empty()) {
                auto req = std::move(localQueue.front());
                localQueue.pop_front();

                if (!networkConnected.load()) continue;

                if(this->remainingSlots > 0)
                    startAsyncRequest(req);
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
        void removeActiveRequest(const std::shared_ptr<HttpRequestContext>& context) {
            if (!context) return;

            auto it = std::find_if(activeRequests.begin(), activeRequests.end(),
                [&context](const std::shared_ptr<HttpRequestContext>& ptr) {
                    return (ptr && (ptr.get() == context.get()));
                });

            if (it != activeRequests.end()) {
                // erase will destroy the shared_ptr -> context dtor runs
                activeRequests.erase(it);
                Log.debug(DebugPrint::Function::HttpQueue, "removed request");
            }

        }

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

            client->onError([this, weakContext, weakClient](void*, AsyncClient* client, int8_t error) {
                auto context = weakContext.lock();
                auto sharedClient = weakClient.lock();

                if (context) {
                    Log.error(DebugPrint::Function::HttpQueue, "AsyncClient error: %d for URL: %s, bytes received: %d timeout: %d", error, context->request.url.c_str(), context->response->size(), (context->timeout.load() - millis()));
                    context->hasError.store(true);
                }
            });

            client->onDisconnect([this, weakContext](void*, AsyncClient* client) {
                auto context = weakContext.lock();
                if (!context) return;

                if (!context->connected.load()) {
                    // was never connected
                    context->hasError.store(true);
                    return;
                }

                context->finalize.store(true);
            });

            client->onData([this, weakContext](void*, AsyncClient* client, void* data, size_t len) {
                auto context = weakContext.lock();
                if (!context)
                    return;

                if (context->isOtaRequest) {
                    if (!context->headerParsed) {
                        context->response->append((char*)data, len);
                        if (!context->parseHeaders()) return;
                        context->isResponseComplete(); // get body start

                        size_t bodyLen = len - context->bodyStart;
                        const uint8_t* bodyPtr = (uint8_t*)data + (len - bodyLen);

                        int totalSize = context->contentLength > 0 ? context->contentLength : 0xffffffff;

                        if (!Update.begin(totalSize)) {
                            Log.error(DebugPrint::Function::HttpQueue, "Update.begin failed");
                            context->hasError.store(true);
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
                            context->request.callback(context->contentLength, std::to_string(context->otaBytes));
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
                context->hasError.store(true);
                return;
            }
            if (!client->connect(host.c_str(), port)) {
                Log.error(DebugPrint::Function::HttpQueue, "Failed to start HTTP connection to: %s", host.c_str());
                context->hasError.store(true);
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
