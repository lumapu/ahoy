//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

template <typename T, uint8_t MaxSize> //
class SampleWindow {
    public:
        struct Sample {
                T value {};
                uint32_t timestamp {0};
        };

    public:
        SampleWindow()
            : buffer {}
            , head {MaxSize - 1}
            , count {0} //
        {}

        void push(T value, uint32_t timestamp, uint32_t ttl) {
            purgeExpired(timestamp, ttl);
            this->head               = (this->head + 1) % MaxSize;
            this->buffer[this->head] = {value, timestamp};
            if (this->count < MaxSize) {
                this->count++;
            }
        }

        uint8_t validCount(uint32_t now, uint32_t ttl) {
            purgeExpired(now, ttl);
            return this->count;
        }

        void clear() { this->count = 0; }

        T consumeLatest() {
            T val = this->buffer[this->head].value;
            clear();
            return val;
        }

        T consumeMin(uint8_t window) {
            uint8_t n = effectiveWindow(window);
            if (n == 0)
                return T {};
            T res = atReverse(0).value;
            for (uint8_t k = 1; k < n; ++k) {
                res = std::min(res, atReverse(k).value);
            }
            clear();
            return res;
        }

        T consumeMax(uint8_t window) {
            uint8_t n = effectiveWindow(window);
            if (n == 0)
                return T {};
            T res = atReverse(0).value;
            for (uint8_t k = 1; k < n; ++k) {
                res = std::max(res, atReverse(k).value);
            }
            clear();
            return res;
        }

        T consumeAvg(uint8_t window) {
            uint8_t n = effectiveWindow(window);
            if (n == 0)
                return T {};
            int64_t sum = 0;
            for (uint8_t k = 0; k < n; ++k) {
                sum += atReverse(k).value;
            }
            clear();
            return static_cast<T>(sum / n);
        }

    private:
        void purgeExpired(uint32_t now, uint32_t ttl) {
            uint8_t valid = 0;
            for (uint8_t k = 0; k < this->count; ++k) {
                if ((now - atReverse(k).timestamp) < ttl) {
                    valid++;
                } else {
                    break;
                }
            }
            this->count = valid;
        }

        uint8_t effectiveWindow(uint8_t window) const { return std::min<uint8_t>({window, this->count, MaxSize}); }

        const Sample& atReverse(uint8_t offset) const {
            uint8_t idx = (this->head + MaxSize - offset) % MaxSize;
            return this->buffer[idx];
        }

        std::array<Sample, MaxSize> buffer;
        uint8_t head;
        uint8_t count;
};
