//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __HTTPTYPES_HPP__
    #define __HTTPTYPES_HPP__

    #include <functional>
    #include <string>
    #include <atomic>

class HttpClientRequest {
    public: /*types*/
        using Callback = std::function<void(uint32_t uniqueId, int returnCode, const std::string& payload)>;

        enum class AcceptType : uint8_t { All, Csv, Json };

    public:
        HttpClientRequest(std::string url, std::string auth, Callback callback, AcceptType accept, bool isOta = false)
            : url {std::move(url)}
            , auth {std::move(auth)}
            , callback {std::move(callback)}
            , accept {std::move(accept)}
            , isOta {isOta}
            , id {0} {}
        virtual ~HttpClientRequest() = default;

    public:
        std::string url;
        std::string auth;
        Callback callback;
        AcceptType accept;
        bool isOta;
        uint32_t id;
};

class SlotGuard {
    public:
        explicit SlotGuard(std::atomic<uint8_t>* slots)
            : slots(slots)
            , active(false) //
        {
            if (slots) {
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

#endif /*__HTTPTYPES_HPP__*/
