//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __HTTP_CLIENT_QUEUE_HPP__
#define __HTTP_CLIENT_QUEUE_HPP__

#include <queue>
#include <functional>
#include <string>
#include <memory>
#include <atomic>
#include "mbedtls/base64.h"

#include "../core/Component.hpp"
#include "../utils/DebugPrint.hpp"
#include "../utils/SemaphoreLock.hpp"
#include "../utils/Scheduler.hpp"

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
            , active(true)
        {
            --(*slots);
        }
        ~SlotGuard() {
            if (active)
                ++(*slots);
        }
        void release() noexcept { active = false; }

    private:
        std::atomic<uint8_t>* slots;
        bool active;
};

class HttpClientQueue : public Component {
    public: /*types*/
        static constexpr uint8_t TaskPriority = 1; // 1 = low prio
        static constexpr int TaskCoreNumber = 1; // core 1
        static constexpr TickType_t MutexTimeout = 2000; // ms
        static constexpr uint16_t HttpTimeout = 500; // ms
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
            xSemaphoreGive(requestMutex);
            xSemaphoreGive(callbackMutex);
        }
        ~HttpClientQueue() {
            stopTask();
            vSemaphoreDelete(requestMutex);
            vSemaphoreDelete(callbackMutex);
        };

        void setup() {
            this->taskRunning.store(true);

            xTaskCreatePinnedToCore(
                [](void* param){ static_cast<HttpClientQueue*>(param)->taskLoop(); },
                "httpclient",
                4096,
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
            auto response = std::make_shared<std::string>();
            auto slot = std::make_shared<SlotGuard>(&remainingSlots);

            client->onError([this, response, slot](void*, AsyncClient* client, int8_t error) {
                Log.error("AsyncClient error: %d", error);
                client->close(true);
            });

            client->onDisconnect([this,response,client,req, slot](void*, AsyncClient* c) {
                int code = parseHttpCode(*response);
                std::string body = extractBody(*response);

                SemaphoreLock lock(callbackMutex, MutexTimeout);
                if(lock)
                    callbackQueue.emplace_back(code, std::move(body), req.callback);

                c->close(true);
            });

            client->onData([this, response](void*, AsyncClient* client, void* data, size_t len) {
                response->append((char*)data, len);
            });

            client->onConnect([this, host, path, userpass, response, req, slot](void*, AsyncClient* client) {
                std::string request = std::string("GET ") + path.c_str() + " HTTP/1.1\r\n" +
                                "Host: " + host.c_str() + "\r\n" +
                                "User-Agent: Ahoy\r\n" +
                                "Accept: application/json\r\n" +
                                "Connection: close\r\n";

                // --- Add Basic Auth Header if credentials available ---
                const std::string& authHeader = !req.auth.empty() ? req.auth : userpass;
                if (!authHeader.empty()) {
                    std::string encoded = base64Encode(authHeader);
                    request += "Authorization: Basic " + encoded + "\r\n";
                }

                request += "\r\n";
                client->write(request.c_str());
            });

            Timer.once([client]() {
                // timeout handler
                Log.warn("HTTP request timeout");
                client->close(true);
            }, HttpTimeout, Scheduler::Type::HttpClientQueue);

            Log.info("HTTP async GET: %s:%u%s", host.c_str(), port, path.c_str());
            client->connect(host.c_str(), port);
        }

        static int parseHttpCode(const std::string& data) {
            // crude parse
            auto pos = data.find(" ");
            if (pos == std::string::npos) return 0;
            try {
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
            size_t outLen = (in.size() + 2) / 3 * 4 + 1;
            std::string out(outLen, '\0');
            size_t actual = 0;
            mbedtls_base64_encode(reinterpret_cast<unsigned char*>(&out[0]), outLen, &actual,
                                reinterpret_cast<const unsigned char*>(in.data()), in.size());
            out.resize(actual);
            return out;
        }

    private:
        std::deque<HttpClientRequest> requestQueue;
        std::deque<HttpClientResponse> callbackQueue;

        SemaphoreHandle_t requestMutex;
        StaticSemaphore_t requestMutexBuffer;

        SemaphoreHandle_t callbackMutex;
        StaticSemaphore_t callbackMutexBuffer;

        TaskHandle_t taskHandle;
        std::atomic<bool> taskRunning;

        std::atomic<bool> networkConnected;
        std::atomic<uint8_t> remainingSlots;
};

#endif /*__HTTP_CLIENT_QUEUE_HPP__*/