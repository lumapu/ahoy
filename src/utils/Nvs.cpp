//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_UTIL_STORE)

    #include "utils/Nvs.hpp"
    #include "utils/store_defines.h"

    #include <esp_task_wdt.h>
    #include <Wire.h>
    #include <LittleFS.h>

    #include "utils/i2c.h"
    #include "utils/LittleFs.hpp"
    #include "utils/DebugPrint.hpp"

Nvs& Nvs::instance() {
    static Nvs _instance;
    return _instance;
}

Nvs::Nvs()
    : _mode {Mode::None}
    , _size {0}
    , _i2c_address {0}
    , _buffer {nullptr}
    , _initialized {false} {}

Nvs::~Nvs() { cleanup(); }

void Nvs::cleanup() {
    if (this->_buffer) {
        free(this->_buffer);
        this->_buffer = nullptr;
    }
    this->_initialized = false;
}

bool Nvs::init(Mode mode, size_t size, uint8_t i2c_address) {
    Log.info(DebugPrint::Function::System, "Nvs: initialize");
    this->_initialized = false;

    cleanup();
    this->_mode = mode;
    this->_size = size;

    if (this->_size == 0) {
        Log.error(DebugPrint::Function::System, "Nvs: .. failed (size = 0 not allowed!).");
        return false;
    }

    if (this->_mode == Mode::I2c) {
        if ((i2c_address == 0) || (i2c_address == 0x7F)) {
            Log.error(DebugPrint::Function::System, "Nvs: .. failed (Invalid I2C address).");
            return false;
        }
        this->_i2c_address = i2c_address;

        if (I2C::instance().lock(portMAX_DELAY)) {
            Wire.beginTransmission(this->_i2c_address);
            bool found = (Wire.endTransmission() == 0);
            if (found != true) {
                I2C::instance().unlock();
                Log.error(DebugPrint::Function::System, "Nvs: .. failed (EEPROM not found).");
                return false;
            }
            I2C::instance().unlock();

            if (this->read_byte(STORE_STATE) != STORE_STATE__OK) {
                Log.info(DebugPrint::Function::System, "Nvs: .. formating EEPROM.");
                for (uint16_t addr = 0; addr < this->_size; addr++) {
                    this->write_byte(addr, 0x00);
                    esp_task_wdt_reset();
                }
                this->write_byte(STORE_VERSION, STORE_VERSION__001);
                this->write_byte(STORE_STATE, STORE_STATE__OK);
                Log.info(DebugPrint::Function::System, "Nvs: .. done.");
            }
        } else {
            Log.info(DebugPrint::Function::System, "Nvs: .. failed (can't lock).");
            return false;
        }
    } else if (this->_mode == Mode::File) {
        this->_i2c_address = 0;

        this->_buffer = (uint8_t*)malloc(this->_size);
        if (!this->_buffer) {
            Log.error(DebugPrint::Function::System, "Nvs: .. failed (malloc failed).");
            return false;
        }
        memset(this->_buffer, 0xFF, this->_size);

        auto lock = LittleFs::instance().lock(portMAX_DELAY);
        if (lock) {
            Log.info(DebugPrint::Function::System, "Nvs: .. read /store.bin.");
            File file = LittleFS.open("/store.bin", "r");
            if (file) {
                file.read(this->_buffer, this->_size);
                file.close();
                Log.info(DebugPrint::Function::System, "Nvs: .. done.");
            } else
                Log.error(DebugPrint::Function::System, "Nvs: .. failed (/store.bin not found).");
        }

        if (this->_buffer[STORE_STATE] != STORE_STATE__OK) {
            Log.info(DebugPrint::Function::System, "Nvs: .. formating /store.bin");
            for (uint16_t addr = 0; addr < this->_size; addr++) {
                this->_buffer[addr] = 0x00;
            }
            this->_buffer[STORE_VERSION] = STORE_VERSION__001;
            this->_buffer[STORE_STATE]   = STORE_STATE__OK;

            auto lock = LittleFs::instance().lock(portMAX_DELAY);
            if (lock) {
                File file = LittleFS.open("/store.bin", "w");
                if (!file) {
                    Log.info(DebugPrint::Function::System, "Nvs: .... failed (can't save).");
                    return false;
                }
                file.write(this->_buffer, this->_size);
                file.close();
            }
            Log.info(DebugPrint::Function::System, "Nvs: .... done.");
        }
    } else {
        Log.error(DebugPrint::Function::System, "Nvs: .. failed (Unknown mode).");
        return false;
    }

    Log.info(DebugPrint::Function::System, "Nvs: .. done.");
    this->_initialized = true;
    return true;
}

bool Nvs::isInitialized() const { return this->_initialized; }

uint8_t Nvs::read_byte(uint16_t addr) {
    uint8_t result = 0xFF;

    if (addr >= this->_size)
        return result;

    if (this->_mode == Mode::I2c) {
        if (I2C::instance().lock(portMAX_DELAY)) {
            Wire.beginTransmission(this->_i2c_address);
            Wire.write((uint8_t)(addr >> 8));
            Wire.write((uint8_t)(addr & 0xFF));
            Wire.endTransmission();
            Wire.requestFrom(this->_i2c_address, (uint8_t)1);
            result = Wire.available() ? Wire.read() : 0xFF;
            I2C::instance().unlock();
        }
    } else if (this->_mode == Mode::File) {
        auto lock = LittleFs::instance().lock(portMAX_DELAY);
        if (lock)
            result = this->_buffer[addr];
    } else
        Log.error(DebugPrint::Function::System, "Nvs: .. failed (Unknown mode).");

    return result;
}

bool Nvs::write_byte(uint16_t addr, uint8_t value) {
    bool result = false;

    if (addr >= this->_size)
        return result;

    if (this->_mode == Mode::I2c) {
        if (I2C::instance().lock(portMAX_DELAY)) {
            Wire.beginTransmission(this->_i2c_address);
            Wire.write((uint8_t)(addr >> 8));
            Wire.write((uint8_t)(addr & 0xFF));
            Wire.write(value);
            result = (Wire.endTransmission() == 0);
            delay(5);
            I2C::instance().unlock();
        }
    } else if (this->_mode == Mode::File) {
        auto lock = LittleFs::instance().lock(portMAX_DELAY);
        if (lock) {
            this->_buffer[addr] = value;
            File file           = LittleFS.open("/store.bin", "w");
            if (!file)
                return result;

            file.write(this->_buffer, this->_size);
            file.close();
            result = true;
        }
    } else
        Log.error(DebugPrint::Function::System, "Nvs: .. failed (Unknown mode).");

    return result;
}

#endif /*ENABLE_UTIL_STORE*/
