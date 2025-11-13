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
#include <functional>
#include <string>
#include <memory>
#include <atomic>
#include <cstring>
#include <cstdlib>

#include <mbedtls/base64.h>

#include <freertos/FreeRTOS.h>
#include <freertos/timers.h>

#include "../core/Component.hpp"
#include "../utils/SemaphoreLock.hpp"
#include "../utils/DebugPrint.hpp"

#include <AsyncTCP.h>

class HttpClientRequest {
    public: /*types*/
        using Callback = std::function<void(int returnCode, const std::string& payload)>;

    public:
        HttpClientRequest(std::string url, std::string auth, Callback callback)
            : url {std::move(url)}
            , auth {std::move(auth)}
            , callback {std::move(callback)}
        {}
        virtual ~HttpClientRequest() = default;

    public:
        std::string url;
        std::string auth;
        Callback callback;
};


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
        void release() noexcept { active = false; }

    private:
        std::atomic<uint8_t>* slots;
        bool active;
};

class HttpRequestContext {
    public:
        HttpRequestContext(std::shared_ptr<AsyncClient> client,
                        std::shared_ptr<SlotGuard> slot,
                        HttpClientRequest request,
                        TimerHandle_t timeoutTimer)
            : client(std::move(client))
            , slot(std::move(slot))
            , request(std::move(request))
            , timeoutTimer(timeoutTimer)
            , response(std::make_shared<std::string>())
            , isValid(true)
            , timerStopped(false)
        {}

        ~HttpRequestContext() {
            isValid.store(false);
            // Ensure timer is deleted (stop first)
            if (timeoutTimer != nullptr) {
                xTimerStop(timeoutTimer, portMAX_DELAY);
                xTimerDelete(timeoutTimer, portMAX_DELAY);
                timeoutTimer = nullptr;
            }

            if (timeoutTimer != nullptr) {
                UBaseType_t savedInterruptStatus = taskENTER_CRITICAL_FROM_ISR();

                TimerHandle_t timerToDelete = timeoutTimer;
                timeoutTimer = nullptr; // Clear immediately

                taskEXIT_CRITICAL_FROM_ISR(savedInterruptStatus);

                // Now safely delete the timer
                if (timerToDelete != nullptr) {
                    xTimerStop(timerToDelete, 0); // Non-blocking stop
                    xTimerDelete(timerToDelete, portMAX_DELAY);
                }
            }
        }

        bool safeStopTimer() {
            bool wasStopped = timerStopped.exchange(true);
            if (wasStopped)
                return false;

            if (timeoutTimer != nullptr && isValid.load()) {
                UBaseType_t savedInterruptStatus = taskENTER_CRITICAL_FROM_ISR();
                TimerHandle_t timer = timeoutTimer;
                taskEXIT_CRITICAL_FROM_ISR(savedInterruptStatus);

                if (timer != nullptr) {
                    return xTimerStop(timer, 0) == pdPASS;
                }
            }
            return false;
        }

        bool isContextValid() const { return isValid.load(); }

    public:
        std::shared_ptr<AsyncClient> client;
        std::shared_ptr<SlotGuard> slot;
        HttpClientRequest request;
        TimerHandle_t timeoutTimer;
        std::shared_ptr<std::string> response;
        std::atomic<bool> isValid;
        std::atomic<bool> timerStopped;
};

class HttpClientQueue : public Component {
    public: /*types*/
        static constexpr uint8_t TaskPriority = 1; // 1 = low prio
        static constexpr int TaskCoreNumber = 1; // core 1
        static constexpr TickType_t MutexTimeout = 2000; // ms
        static constexpr uint16_t HttpResponseTimeout = 1000; // ms

        using Callback = HttpClientRequest::Callback;

    public:
        HttpClientQueue()
            : Component {Type::HttpQueue}
            , taskHandle {nullptr}
            , taskRunning(false)
            , networkConnected {false}
            , remainingSlots {CONFIG_LWIP_MAX_ACTIVE_TCP}
        {
            requestMutex = xSemaphoreCreateBinaryStatic(&requestMutexBuffer);
            callbackMutex = xSemaphoreCreateBinaryStatic(&callbackMutexBuffer);
            activeRequestsMutex = xSemaphoreCreateMutexStatic(&activeRequestsMutexBuffer);

            xSemaphoreGive(requestMutex);
            xSemaphoreGive(callbackMutex);
            xSemaphoreGive(activeRequestsMutex);
        }
        ~HttpClientQueue() {
            stopTask();
            cleanupActiveRequests();

            vSemaphoreDelete(requestMutex);
            vSemaphoreDelete(callbackMutex);
            vSemaphoreDelete(activeRequestsMutex);
        };

        void setup() {
            this->taskRunning.store(true);

            xTaskCreatePinnedToCore(
                [](void* param){ static_cast<HttpClientQueue*>(param)->taskLoop(); },
                "httpclient",
                8192,
                this,
                TaskPriority,
                &this->taskHandle,
                TaskCoreNumber
            );
        }

        void loop() {
            SemaphoreLock lock(callbackMutex, MutexTimeout);
            if(lock) {
                while(!callbackQueue.empty()) {
                    const auto& resp = callbackQueue.front();
                    if(resp.callback)
                        resp.callback(resp.code, resp.payload);
                    callbackQueue.pop_front();
                }
            }
        }

        bool add(const std::string& url, const std::string& auth, Callback callback) {
            if(!this->networkConnected.load())
                return false; // do not accept requests when network is down

            SemaphoreLock lock(requestMutex, MutexTimeout);
            if (lock) {
                bool exists = std::any_of(
                    std::begin(requestQueue), std::end(requestQueue),
                    [&](const HttpClientRequest& r){ return r.url == url; }
                );

                if (!exists)
                    requestQueue.emplace_back(url, std::move(auth), std::move(callback));
                else
                    Log.info("HttpClientQueue: URL bereits in Queue: %s", url.c_str());
            }

            return true;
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

                cleanupActiveRequests();
            }
        }

    private:
        void stopTask() {
            this->taskRunning.store(false);
            if(taskHandle) {
                vTaskDelete(taskHandle);
                taskHandle = nullptr;
            }
        }

        void cleanupActiveRequests() {
            SemaphoreLock lock(activeRequestsMutex, MutexTimeout);
            if (lock) {
                // Close clients first to ensure onDisconnect path runs if needed
                for (auto &ctx : activeRequests) {
                    if (ctx && ctx->client) {
                        ctx->client->close(true);
                    }
                }
                activeRequests.clear();
            }
        }

        void cleanupExpiredActiveRequests() {
            SemaphoreLock lock(activeRequestsMutex, MutexTimeout);
            if (lock) {
                activeRequests.erase(
                    std::remove_if(activeRequests.begin(), activeRequests.end(),
                        [](const std::shared_ptr<HttpRequestContext>& ptr) {
                            return (!ptr);
                        }),
                    activeRequests.end());
            }
        }

        void removeActiveRequest(const std::shared_ptr<HttpRequestContext>& context) {
            if (!context) return;

            context->safeStopTimer();

            SemaphoreLock lock(activeRequestsMutex, MutexTimeout);
            if (lock) {
                auto it = std::find_if(activeRequests.begin(), activeRequests.end(),
                    [&context](const std::shared_ptr<HttpRequestContext>& ptr) {
                        return (ptr && (ptr.get() == context.get()));
                    });

                if (it != activeRequests.end()) {
                    // erase will destroy the shared_ptr -> context dtor runs -> timer deleted
                    activeRequests.erase(it);
                }
            }
        }

        void taskLoop() {
            while(taskRunning.load()) {
                std::deque<HttpClientRequest> localQueue;

                {
                    SemaphoreLock lock(requestMutex, MutexTimeout);
                    if(lock) {
                        if(!requestQueue.empty())
                            std::swap(localQueue, requestQueue);
                    }
                }

                while (!localQueue.empty()) {
                    auto req = std::move(localQueue.front());
                    localQueue.pop_front();

                    if (!networkConnected.load()) continue;

                    if(this->remainingSlots > 0)
                        startAsyncRequest(req);
                }

                // Clean up expired weak_ptrs from active requests
                cleanupExpiredActiveRequests();
                vTaskDelay(100 / portTICK_PERIOD_MS);
            }
        }

        void startAsyncRequest(const HttpClientRequest& req) {
            const std::string scheme = "http://";
            std::string host, path;
            uint16_t port = 80;
            std::string userpass;

            //uint32_t start = millis();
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
                Log.error("Unsupported URL scheme: %s", req.url.c_str());
                return;
            }

            auto client = std::make_shared<AsyncClient>();
            auto slot = std::make_shared<SlotGuard>(&remainingSlots);

            TimerHandle_t timeoutTimer = xTimerCreate(
                "http_timeout",
                pdMS_TO_TICKS(HttpResponseTimeout),
                pdFALSE,
                nullptr, // id set after context creation
                &HttpClientQueue::httpTimeoutCallback
            );

            if (timeoutTimer == nullptr) {
                Log.error("Failed to create HTTP timeout timer");
                return;
            }

            auto context = std::make_shared<HttpRequestContext>(
                client, slot, req, timeoutTimer
            );

            // set timer ID to raw context pointer
            vTimerSetTimerID(timeoutTimer, context.get());

            {
                SemaphoreLock lock(activeRequestsMutex, MutexTimeout);
                if (lock) {
                    activeRequests.emplace_back(context);
                }
            }

            // weak refs for lambda captures to avoid cyclic references
            std::weak_ptr<HttpRequestContext> weakContext(context);
            std::weak_ptr<AsyncClient> weakClient(client);

            client->onError([this, weakContext, weakClient](void*, AsyncClient* client, int8_t error) {
                auto context = weakContext.lock();
                auto sharedClient = weakClient.lock();

                if (context) {
                    Log.error("AsyncClient error: %d for URL: %s", error, context->request.url.c_str());

                    context->safeStopTimer(); // Safe timer stop - non-blocking

                    if (sharedClient)
                        sharedClient->close(true);

                    removeActiveRequest(context);
                } else {
                    if (client)
                        client->close(true);
                }
            });

            client->onDisconnect([this, weakContext](void*, AsyncClient* client) {
                auto context = weakContext.lock();
                if (!context) return;

                context->safeStopTimer(); // Safe timer stop - non-blocking

                int code = parseHttpCode(*(context->response));
                std::string body = extractBody(*(context->response));

                SemaphoreLock lock(callbackMutex, MutexTimeout);
                if (lock) {
                    callbackQueue.emplace_back(code, std::move(body), context->request.callback);
                }

                removeActiveRequest(context);
            });

            client->onData([weakContext](void*, AsyncClient* client, void* data, size_t len) {
                auto context = weakContext.lock();
                if (context) {
                    context->response->append((char*)data, len);
                }
            });

            client->onConnect([this, host, path, userpass, weakContext](void*, AsyncClient* client) {
                auto context = weakContext.lock();
                if (!context) return;

                if (context->timeoutTimer)
                    xTimerStart(context->timeoutTimer, portMAX_DELAY);

                std::string request = std::string("GET ") + path.c_str() + " HTTP/1.1\r\n" +
                                "Host: " + host.c_str() + "\r\n" +
                                "User-Agent: Ahoy\r\n" +
                                "Accept: application/json\r\n" +
                                "Connection: close\r\n";

                const std::string& authHeader = !context->request.auth.empty() ? context->request.auth : userpass;
                if (!authHeader.empty()) {
                    std::string encoded = base64Encode(authHeader);
                    request += "Authorization: Basic " + encoded + "\r\n";
                }

                request += "\r\n";
                client->write(request.c_str());
            });

            Log.info("[HTTP] GET: %s:%u%s", host.c_str(), port, path.c_str());

            if (!client->connect(host.c_str(), port)) {
                Log.error("Failed to start HTTP connection to: %s", host.c_str());
                context->safeStopTimer(); // Clean up timer immediately on connection failure
                removeActiveRequest(context);
                return;
            }
        }

        static void httpTimeoutCallback(TimerHandle_t timer) {
            void* id = pvTimerGetTimerID(timer);
            if(!id) return;

            HttpRequestContext* context = static_cast<HttpRequestContext*>(id);
            if (!context->isContextValid()) {
                return; // Context was already destroyed
            }

            // Try to stop timer first to prevent multiple triggers
            if (!context->safeStopTimer()) {
                return; // Timer was already stopped/cleaned up
            }

            if (context->client) {
                Log.warn("HTTP timer fired, closing client for URL: %s", context->request.url.c_str());
                context->client->close(true);
            }
        }

        static int parseHttpCode(const std::string& data) {
            // crude parse
            if (data.length() < 12) return 0; // "HTTP/1.x XXX" at least

            auto pos = data.find(" ");
            if (pos == std::string::npos || pos > 8) return 0;

            try {
                // search for 3 digit code
                return std::stoi(data.substr(pos + 1, 3));
            } catch (...) {
                return 0;
            }
        }

        static std::string extractBody(const std::string& data) {
            auto pos = data.find("\r\n\r\n");
            if (pos == std::string::npos) return "";
            return data.substr(pos + 4);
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
        std::deque<HttpClientResponse> callbackQueue;
        std::vector<std::shared_ptr<HttpRequestContext>> activeRequests;

        SemaphoreHandle_t requestMutex;
        StaticSemaphore_t requestMutexBuffer;

        SemaphoreHandle_t callbackMutex;
        StaticSemaphore_t callbackMutexBuffer;

        SemaphoreHandle_t activeRequestsMutex;
        StaticSemaphore_t activeRequestsMutexBuffer;

        TaskHandle_t taskHandle;
        std::atomic<bool> taskRunning;

        std::atomic<bool> networkConnected;
        std::atomic<uint8_t> remainingSlots;
};

#endif /*__HTTP_CLIENT_QUEUE_HPP__*/