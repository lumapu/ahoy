//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(UTIL_STORE)

#ifndef STORE_H
#define STORE_H

#include <Arduino.h>
#include "freertos/semphr.h"

class STORE {
    public: /*types*/
        enum class store_mode_t : uint8_t {
            STORE_MODE_NONE = 0U,
            STORE_MODE_I2C = 1U,
            STORE_MODE_FILE = 2U
        };

    public:
        static STORE& instance();

        bool init(store_mode_t mode, size_t size, uint8_t i2c_address = 0);
        bool isInitialized() const;

        uint8_t read_byte(uint16_t addr);
        bool write_byte(uint16_t addr, uint8_t value);

        template <typename T>
        T read(uint16_t addr) {
            T value;
            for (size_t i = 0; i < sizeof(T); ++i) {
                reinterpret_cast<uint8_t*>(&value)[i] = this->read_byte(addr + i);
            }
            return value;
        }

        template <typename T>
        bool write(uint16_t addr, const T& value) {
            for (size_t i = 0; i < sizeof(T); ++i) {
                if (!this->write_byte(addr + i, reinterpret_cast<const uint8_t*>(&value)[i])) {
                    return false;
                }
            }
            return true;
        }

    private:
        STORE();
        ~STORE();
        STORE(const STORE&) = delete;
        STORE& operator=(const STORE&) = delete;

        void cleanup();

        store_mode_t _mode;
        size_t _size;
        uint8_t _i2c_address;
        uint8_t* _buffer;

        bool _initialized;
};

#endif /*STORE_H*/

#endif /*UTIL_STORE*/