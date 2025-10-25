//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __HTTP_CLIENT_HELPER_HPP__
#define __HTTP_CLIENT_HELPER_HPP__

#include <queue>
#include "../core/Component.hpp"
#include "../utils/DebugPrint.hpp"
#include "../utils/SemaphoreLock.hpp"

#include <HTTPClient.h>

//#define HTTP_CLIENT_USE_WATCHDOG

class HttpClientRequest {
    public: /*types*/
        using HttpClientCallback = std::function<void(int returnCode, std::string payload)>;

    public:
        HttpClientRequest(std::string url, std::string auth, HttpClientCallback callback)
            : url {std::move(url)}
            , auth {std::move(auth)}
            , callback {std::move(callback)}
        {

        }
        virtual ~HttpClientRequest() = default;

    public:
        std::string url;
        std::string auth;
        HttpClientCallback callback;
};

class HttpClientHelper : public Component {
    public: /*types*/
        static constexpr uint8_t TaskPriority = 1; // 1 = low prio
        static constexpr int TaskCoreNumber = 1; // core 1
        static constexpr TickType_t MutexTimeout = 2000; // ms
        using HttpClientCallback = HttpClientRequest::HttpClientCallback;

    public:
        HttpClientHelper()
            : Component {Type::HttpClient}
            , http {}
            , taskHandle {nullptr}
            , networkConnected {false}
        {
            this->preventLoopCall = true; // prevent loop execution from component control
            mutex = xSemaphoreCreateBinaryStatic(&mutexBuffer);
            xSemaphoreGive(mutex);
        }
        virtual ~HttpClientHelper() = default;

        void setup() {
            xTaskCreatePinnedToCore(
                (TaskFunction_t)loopStart,
                "httpclient",
                4096,
                this,
                TaskPriority,
                &this->taskHandle,
                TaskCoreNumber
            );
        }

        void add(const std::string& url, std::string auth, HttpClientCallback callback) {
            if(!this->networkConnected)
                return; // do not accept requests when network is down

            SemaphoreLock lock(mutex, MutexTimeout);
            if (lock) {
                bool exists = false;
                for (std::queue<HttpClientRequest> tmp = queue; !tmp.empty(); tmp.pop()) {
                    if (tmp.front().url == url) {
                        exists = true;
                        break;
                    }
                }

                if (!exists)
                    queue.emplace(url, std::move(auth), std::move(callback));
                else
                    Log.info("HttpClientHelper: URL bereits in Queue: %s", url.c_str());
            }
        }

        void onNetworkConnectionChanged(bool connected) {
            this->networkConnected = connected;

            if (!connected) {
                SemaphoreLock lock(mutex, MutexTimeout);
                if (lock) {
                    // clear queue on disconnect
                    std::queue<HttpClientRequest> empty;
                    std::swap(this->queue, empty);
                }
            }
        }

    private:
        static void loopStart(HttpClientHelper* c) {
            c->loop();
        }

        void loop() {
            for (;;) {
                #if defined(HTTP_CLIENT_USE_WATCHDOG)
                esp_task_wdt_add(NULL);
                #endif
                if(!this->queue.empty()) {
                    uint32_t start = millis();
                    std::queue<HttpClientRequest> local;
                    SemaphoreLock lock(mutex, MutexTimeout);
                    if (lock)
                        local.swap(this->queue);
                    lock.release();

                    while (!local.empty()) {
                        this->http.begin(String(local.front().url.c_str()));
                        setHeader(&this->http, String(local.front().auth.c_str()));

                        Log.info("url: %s", local.front().url.c_str());

                        int returnCode = this->http.GET();
                        const String tmpPayload = this->http.getString();
                        std::string payload = std::string(tmpPayload.c_str(), tmpPayload.length());
                        (local.front().callback)(returnCode, payload);
// TODO: callbacks in eine zweite queue und in einer eigenen loop aufrufen
                        // (local.front().callback)(returnCode, this->http.getString());
                        this->http.end();

                        local.pop();
                        yield();
                    }
                    updateTimeInfo(millis() - start);
                }
                yield();
                vTaskDelay(1);
                #if defined(HTTP_CLIENT_USE_WATCHDOG)
                esp_task_wdt_reset();
                #endif
            }
        }

        void setHeader(HTTPClient *h, String auth = "", u8_t realm = 0) {
            h->setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
            // TODO: Ahoy-0.8.152-2ze
            h->setUserAgent(String("Ahoy")); // + mApp->getVersion());
    //        h->setConnectTimeout(500);
            h->setTimeout(500);
            h->addHeader("Content-Type", "application/json");
            h->addHeader("Accept", "application/json");

            if (auth != NULL && realm) {
                // h->addHeader("WWW-Authenticate", "Digest qop=\"auth\", realm=\"" + "shellypro4pm-f008d1d8b8b8" + "\\", nonce=\"60dc59c6\", algorithm=SHA-256");
            } else if (!auth.isEmpty()) {
                h->addHeader("Authorization", "Basic " + auth);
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
        std::queue<HttpClientRequest> queue;

        SemaphoreHandle_t mutex;
        StaticSemaphore_t mutexBuffer;

        HTTPClient http;
        TaskHandle_t taskHandle;

        bool networkConnected;
};

#endif /*__HTTP_CLIENT_HELPER_HPP__*/