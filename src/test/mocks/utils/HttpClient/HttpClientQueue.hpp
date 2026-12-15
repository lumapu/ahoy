//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <utility>

class HttpClientQueue {
    public:
        enum class AcceptType { All };
        enum class Result : int { Cancelled = -4 };
        using Callback = std::function<void(uint32_t, int, const std::string&)>;

        uint32_t add(const std::string&, const std::string&, AcceptType, Callback callback) {
            pending = std::move(callback);
            return ++requestId;
        }

        void cancel(uint32_t id) {
            if (id == requestId)
                pending = nullptr;
        }

        bool respond(int status, const std::string& payload) {
            auto callback = std::exchange(pending, nullptr);
            if (!callback)
                return false;
            callback(requestId, status, payload);
            return true;
        }

    private:
        uint32_t requestId = 0;
        Callback pending;
};
