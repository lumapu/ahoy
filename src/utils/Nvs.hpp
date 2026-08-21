//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __NVS_HPP__
#define __NVS_HPP__

#if defined(ENABLE_UTIL_STORE)

#include <Arduino.h>
#include <freertos/semphr.h>

class Nvs {// non volatile storage
    public: /*types*/
        enum class Mode : uint8_t {
            None,
            I2c,
            File
        };

    public:
        static Nvs& instance();

        bool init(Mode mode, size_t size, uint8_t i2c_address = 0);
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
        Nvs();
        ~Nvs();
        Nvs(const Nvs&) = delete;
        Nvs& operator=(const Nvs&) = delete;

        void cleanup();

        Mode _mode;
        size_t _size;
        uint8_t _i2c_address;
        uint8_t* _buffer;

        bool _initialized;
};

#endif /*ENABLE_UTIL_STORE*/

#endif /*__NVS_HPP__*/
