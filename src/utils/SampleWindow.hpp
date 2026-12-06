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
        SampleWindow()
            : buffer {}
            , head {MaxSize - 1}
            , count {0}
            , newCount {0} //
        {}

        void push(T value) {
            this->head               = (this->head + 1) % MaxSize;
            this->buffer[this->head] = value;
            if (this->count < MaxSize) {
                this->count++;
            }
            if (this->newCount < MaxSize) {
                this->newCount++;
            }
        }

        uint8_t newSamplesCount() const { return this->newCount; }

        uint8_t validSamplesCount() const { return this->count; }

        void clear() {
            this->count    = 0;
            this->newCount = 0;
        }

        T consumeLatest() {
            if (this->count == 0)
                return T {};
            this->newCount = 0;
            return this->buffer[this->head];
        }

        T consumeMin() {
            if (this->count == 0)
                return T {};
            T res = atReverse(0);
            for (uint8_t k = 1; k < this->count; ++k) {
                res = std::min(res, atReverse(k));
            }
            this->newCount = 0;
            return res;
        }

        T consumeMax() {
            if (this->count == 0)
                return T {};
            T res = atReverse(0);
            for (uint8_t k = 1; k < this->count; ++k) {
                res = std::max(res, atReverse(k));
            }
            this->newCount = 0;
            return res;
        }

        T consumeAvg() {
            if (this->count == 0)
                return T {};
            int64_t sum = 0;
            for (uint8_t k = 0; k < this->count; ++k) {
                sum += atReverse(k);
            }
            this->newCount = 0;
            return static_cast<T>(sum / this->count);
        }

    private:
        T atReverse(uint8_t offset) const {
            uint8_t idx = (this->head + MaxSize - offset) % MaxSize;
            return this->buffer[idx];
        }

        std::array<T, MaxSize> buffer;
        uint8_t head;
        uint8_t count;
        uint8_t newCount;
};
