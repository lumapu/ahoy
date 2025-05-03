//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(UTIL_STORE)

#include "store.h"
#include "store_defines.h"

#include <esp_task_wdt.h>
#include <Wire.h>
#include <LittleFS.h>

#include "utils/i2c.h"
#include "utils/lfs.h"
#include "utils/DebugPrint.hpp"

STORE& STORE::instance() {
    static STORE _instance;
    return _instance;
}

STORE::STORE()
    : _mode {store_mode_t::STORE_MODE_NONE}
    , _size {0}
    , _i2c_address {0}
    , _buffer {nullptr}
    , _initialized {false}
{}

STORE::~STORE() {
    cleanup();
}

void STORE::cleanup() {
    if (this->_buffer) {
        free(this->_buffer);
        this->_buffer = nullptr;
    }
    this->_initialized = false;
}

bool STORE::init(store_mode_t mode, size_t size, uint8_t i2c_address) {
    Log.info("STORE: initialize");
    this->_initialized = false;

    cleanup();
    this->_mode = mode;
    this->_size = size;

    if (this->_size == 0) {
        Log.error("STORE: .. failed (size = 0 not allowed!).");
        return false;
    }

    if (this->_mode == store_mode_t::STORE_MODE_I2C) {
        if ((i2c_address == 0) || (i2c_address == 0x7F)) {
            Log.error("STORE: .. failed (Invalid I2C address).");
            return false;
        }
        this->_i2c_address = i2c_address;

        if (I2C::instance().lock(portMAX_DELAY)) {
            Wire.beginTransmission(this->_i2c_address);
            bool found = (Wire.endTransmission() == 0);
            if (found != true) {
                I2C::instance().unlock();
                Log.error("STORE: .. failed (EEPROM not found).");
                return false;
            }
            I2C::instance().unlock();

            if (this->read_byte(STORE_STATE) != STORE_STATE__OK) {
                Log.info("STORE: .. formating EEPROM.");
                for (uint16_t addr = 0; addr < this->_size; addr++) {
                    this->write_byte(addr, 0x00);
                    esp_task_wdt_reset();
                }
                this->write_byte(STORE_VERSION, STORE_VERSION__001);
                this->write_byte(STORE_STATE, STORE_STATE__OK);
                Log.info("STORE: .... done.");
            }
        } else {
            Log.info("STORE: .... failed (can't lock).");
            return false;
        }
    }

    else if (this->_mode == store_mode_t::STORE_MODE_FILE) {
        this->_i2c_address = 0;

        this->_buffer = (uint8_t*)malloc(this->_size);
        if (!this->_buffer) {
            Log.error("STORE: .. failed (malloc failed).");
            return false;
        }
        memset(this->_buffer, 0xFF, this->_size);

        if (LFS::instance().lock(portMAX_DELAY)) {
            Log.info("STORE: .. read /store.bin.");
            File file = LittleFS.open("/store.bin", "r");
            if (file) {
                file.read(this->_buffer, this->_size);
                file.close();
                Log.info("STORE: .... done.");
            } else {
                Log.error("STORE: .... failed (/store.bin not found).");
            }
            LFS::instance().unlock();
        }

        if (this->_buffer[STORE_STATE] != STORE_STATE__OK) {
            Log.info("STORE: .. formating /store.bin");
            for (uint16_t addr = 0; addr < this->_size; addr++) {
                this->_buffer[addr] = 0x00;
            }
            this->_buffer[STORE_VERSION] = STORE_VERSION__001;
            this->_buffer[STORE_STATE] = STORE_STATE__OK;
            if (LFS::instance().lock(portMAX_DELAY)) {
                File file = LittleFS.open("/store.bin", "w");
                if (!file) {
                    LFS::instance().unlock();
                    Log.info("STORE: .... failed (can't save).");
                    return false;
                }
                file.write(this->_buffer, this->_size);
                file.close();
                LFS::instance().unlock();
            }
            Log.info("STORE: .... done.");
        }
    }

    else {
        Log.error("STORE: .. failed (Unknown mode).");
        return false;
    }

    Log.info("STORE: .. done.");
    this->_initialized = true;
    return true;
}

bool STORE::isInitialized() const {
    return this->_initialized;
}

uint8_t STORE::read_byte(uint16_t addr) {
    uint8_t result = 0xFF;

    if (addr >= this->_size)
        return result;

    if (this->_mode == store_mode_t::STORE_MODE_I2C) {
        if (I2C::instance().lock(portMAX_DELAY)) {
            Wire.beginTransmission(this->_i2c_address);
            Wire.write((uint8_t)(addr >> 8));
            Wire.write((uint8_t)(addr & 0xFF));
            Wire.endTransmission();
            Wire.requestFrom(this->_i2c_address, (uint8_t)1);
            result = Wire.available() ? Wire.read() : 0xFF;
            I2C::instance().unlock();
        }
    }

    else if (this->_mode == store_mode_t::STORE_MODE_FILE) {
        if (LFS::instance().lock(portMAX_DELAY)) {
            result = this->_buffer[addr];
            LFS::instance().unlock();
        }
    }

    else {
        Log.error("STORE: .. failed (Unknown mode).");
    }

    return result;
}

bool STORE::write_byte(uint16_t addr, uint8_t value) {
    bool result = false;

    if (addr >= this->_size)
        return result;

    if (this->_mode == store_mode_t::STORE_MODE_I2C) {
        if (I2C::instance().lock(portMAX_DELAY)) {
            Wire.beginTransmission(this->_i2c_address);
            Wire.write((uint8_t)(addr >> 8));
            Wire.write((uint8_t)(addr & 0xFF));
            Wire.write(value);
            result = (Wire.endTransmission() == 0);
            delay(5);
            I2C::instance().unlock();
        }
    }

    else if (this->_mode == store_mode_t::STORE_MODE_FILE) {
        if (LFS::instance().lock(portMAX_DELAY)) {
            this->_buffer[addr] = value;
            File file = LittleFS.open("/store.bin", "w");
            if (!file) {
                LFS::instance().unlock();
                return result;
            }
            file.write(this->_buffer, this->_size);
            file.close();
            LFS::instance().unlock();
            result = true;
        }
    }

    else {
        Log.error("STORE: .. failed (Unknown mode).");
    }

    return result;
}

#endif /*UTIL_STORE*/