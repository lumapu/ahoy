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
#include "../core/Component.hpp"
#include "../utils/DebugPrint.hpp"
#include "../utils/SemaphoreLock.hpp"

#include <HTTPClient.h>

//#define HTTP_CLIENT_USE_WATCHDOG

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

class HttpClientQueue : public Component {
    public: /*types*/
        static constexpr uint8_t TaskPriority = 1; // 1 = low prio
        static constexpr int TaskCoreNumber = 1; // core 1
        static constexpr TickType_t MutexTimeout = 2000; // ms
        static constexpr uint16_t HttpTimeout = 1000; // ms
        using Callback = HttpClientRequest::Callback;

    public:
        HttpClientQueue()
            : Component {Type::HttpQueue}
            , taskHandle {nullptr}
            , taskRunning(false)
            , networkConnected {false}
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
                    callbackQueue.pop();
                }
            }
        }

        bool add(const std::string& url, const std::string& auth, Callback callback) {
            if(!this->networkConnected)
                return false; // do not accept requests when network is down

            SemaphoreLock lock(requestMutex, MutexTimeout);
            if (lock) {
                bool exists = false;
                for (std::queue<HttpClientRequest> tmp = requestQueue; !tmp.empty(); tmp.pop()) {
                    if (tmp.front().url == url) {
                        exists = true;
                        break;
                    }
                }

                if (!exists)
                    requestQueue.emplace(url, std::move(auth), std::move(callback));
                else
                    Log.info("HttpClientQueue: URL bereits in Queue: %s", url.c_str());
            }

            return true;
        }

        void onNetworkConnectionChanged(bool connected) {
            this->networkConnected = connected;

            if (!connected) {
                SemaphoreLock lock(requestMutex, MutexTimeout);
                if (lock) {
                    // clear queue on disconnect
                    std::queue<HttpClientRequest> empty;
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
                #if defined(HTTP_CLIENT_USE_WATCHDOG)
                esp_task_wdt_add(NULL);
                #endif
                std::queue<HttpClientRequest> localQueue;

                {
                    SemaphoreLock lock(requestMutex, MutexTimeout);
                    if(lock) {
                        if(!requestQueue.empty())
                            std::swap(localQueue, requestQueue);
                    }
                }
                uint32_t start = millis();

                while (!localQueue.empty()) {
                    auto& req = localQueue.front();

                    #warning maybe change to 404 for production
                    int returnCode = 0;
                    std::string payload;
                    if(this->networkConnected) {
                        HTTPClient http;
                        http.setTimeout(HttpTimeout);
                        http.begin(String(req.url.c_str()));
                        setHeaders(&http, req.auth);

                        Log.info("url: %s", req.url.c_str());

                        returnCode = http.GET();
                        const String response = http.getString();
                        payload = response.c_str(), response.length();
                        http.end();
                    }

                    {
                    SemaphoreLock lock(callbackMutex, MutexTimeout);
                        if(lock) {
                            callbackQueue.push({returnCode, payload, req.callback});
                        }
                    }

                    localQueue.pop();
                }
                updateTimeInfo(millis() - start);

                vTaskDelay(1);
                #if defined(HTTP_CLIENT_USE_WATCHDOG)
                esp_task_wdt_reset();
                #endif
            }
        }

        void setHeaders(HTTPClient* client, const std::string& auth) {
            client->setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
            client->setUserAgent("Ahoy");
            client->setTimeout(500);
            client->addHeader("Content-Type", "application/json");
            client->addHeader("Accept", "application/json");

            if (!auth.empty()) {
                client->addHeader("Authorization", "Basic " + String(auth.c_str()));
            }

            /*
            Shelly PM Mini Gen3
            Shelly Plus 1PM
            Shelly Plus 2PM
            Shelly Pro 3EM - 120A
            Shelly Pro 4PM
            Shelly Pro Dual Cover / Shutter PM
            Shelly Pro 1PM
            Shelly Pro 2PM
            Shelly Pro EM - 50
            Shelly Qubino Wave 1PM Mini
            Shelly Qubino Wave PM Mini
            Shelly Qubino Wave Shutter
            Shelly Qubino Wave 1PM
            Shelly Qubino Wave 2PM
            Shelly Qubino Wave Pro 1PM
            Shelly Qubino Wave Pro 2PM
            Shelly 3EM
            Shelly EM + 120A Clamp

                All Required:
                realm: string, device_id of the Shelly device.
                username: string, must be set to admin.
                nonce: number, random or pseudo-random number to prevent replay attacks, taken from the error message.
                cnonce: number, client nonce, random number generated by the client.
                response: string, encoding of the string <ha1> + ":" + <nonce> + ":" + <nc> + ":" + <cnonce> + ":" + "auth" + ":" + <ha2> in SHA256.
                    ha1: string, <user>:<realm>:<password> encoded in SHA256
                    ha2: string, "dummy_method:dummy_uri" encoded in SHA256
                algorithm: string, SHA-256.
            */
        }

    private:
        std::queue<HttpClientRequest> requestQueue;
        std::queue<HttpClientResponse> callbackQueue;

        SemaphoreHandle_t requestMutex;
        StaticSemaphore_t requestMutexBuffer;

        SemaphoreHandle_t callbackMutex;
        StaticSemaphore_t callbackMutexBuffer;

        TaskHandle_t taskHandle;
        std::atomic<bool> taskRunning;

        bool networkConnected;
};

#endif /*__HTTP_CLIENT_QUEUE_HPP__*/