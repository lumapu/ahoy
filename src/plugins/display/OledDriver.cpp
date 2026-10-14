//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_DISPLAY)

    #include "plugins/display/OledDriver.h"

    #include "utils/SpiPatcher.h"
    #include <driver/gpio.h>
    #include <esp_rom_gpio.h>
    #include <soc/gpio_sig_map.h>
    #include <soc/spi_periph.h>

// 5x7 ASCII 0x20..0x7E, one byte per column, bit 0 = top row
static const uint8_t Font5x7[] PROGMEM = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x5F, 0x00, 0x00, 0x00, 0x07, 0x00, 0x07, 0x00, // ' ' ! "
    0x14, 0x7F, 0x14, 0x7F, 0x14, 0x24, 0x2A, 0x7F, 0x2A, 0x12, 0x23, 0x13, 0x08, 0x64, 0x62, // # $ %
    0x36, 0x49, 0x55, 0x22, 0x50, 0x00, 0x05, 0x03, 0x00, 0x00, 0x00, 0x1C, 0x22, 0x41, 0x00, // & ' (
    0x00, 0x41, 0x22, 0x1C, 0x00, 0x14, 0x08, 0x3E, 0x08, 0x14, 0x08, 0x08, 0x3E, 0x08, 0x08, // ) * +
    0x00, 0x50, 0x30, 0x00, 0x00, 0x08, 0x08, 0x08, 0x08, 0x08, 0x00, 0x60, 0x60, 0x00, 0x00, // , - .
    0x20, 0x10, 0x08, 0x04, 0x02, 0x3E, 0x51, 0x49, 0x45, 0x3E, 0x00, 0x42, 0x7F, 0x40, 0x00, // / 0 1
    0x42, 0x61, 0x51, 0x49, 0x46, 0x21, 0x41, 0x45, 0x4B, 0x31, 0x18, 0x14, 0x12, 0x7F, 0x10, // 2 3 4
    0x27, 0x45, 0x45, 0x45, 0x39, 0x3C, 0x4A, 0x49, 0x49, 0x30, 0x01, 0x71, 0x09, 0x05, 0x03, // 5 6 7
    0x36, 0x49, 0x49, 0x49, 0x36, 0x06, 0x49, 0x49, 0x29, 0x1E, 0x00, 0x36, 0x36, 0x00, 0x00, // 8 9 :
    0x00, 0x56, 0x36, 0x00, 0x00, 0x08, 0x14, 0x22, 0x41, 0x00, 0x14, 0x14, 0x14, 0x14, 0x14, // ; < =
    0x00, 0x41, 0x22, 0x14, 0x08, 0x02, 0x01, 0x51, 0x09, 0x06, 0x32, 0x49, 0x79, 0x41, 0x3E, // > ? @
    0x7E, 0x11, 0x11, 0x11, 0x7E, 0x7F, 0x49, 0x49, 0x49, 0x36, 0x3E, 0x41, 0x41, 0x41, 0x22, // A B C
    0x7F, 0x41, 0x41, 0x22, 0x1C, 0x7F, 0x49, 0x49, 0x49, 0x41, 0x7F, 0x09, 0x09, 0x09, 0x01, // D E F
    0x3E, 0x41, 0x49, 0x49, 0x7A, 0x7F, 0x08, 0x08, 0x08, 0x7F, 0x00, 0x41, 0x7F, 0x41, 0x00, // G H I
    0x20, 0x40, 0x41, 0x3F, 0x01, 0x7F, 0x08, 0x14, 0x22, 0x41, 0x7F, 0x40, 0x40, 0x40, 0x40, // J K L
    0x7F, 0x02, 0x0C, 0x02, 0x7F, 0x7F, 0x04, 0x08, 0x10, 0x7F, 0x3E, 0x41, 0x41, 0x41, 0x3E, // M N O
    0x7F, 0x09, 0x09, 0x09, 0x06, 0x3E, 0x41, 0x51, 0x21, 0x5E, 0x7F, 0x09, 0x19, 0x29, 0x46, // P Q R
    0x46, 0x49, 0x49, 0x49, 0x31, 0x01, 0x01, 0x7F, 0x01, 0x01, 0x3F, 0x40, 0x40, 0x40, 0x3F, // S T U
    0x1F, 0x20, 0x40, 0x20, 0x1F, 0x3F, 0x40, 0x38, 0x40, 0x3F, 0x63, 0x14, 0x08, 0x14, 0x63, // V W X
    0x07, 0x08, 0x70, 0x08, 0x07, 0x61, 0x51, 0x49, 0x45, 0x43, 0x00, 0x7F, 0x41, 0x41, 0x00, // Y Z [
    0x02, 0x04, 0x08, 0x10, 0x20, 0x00, 0x41, 0x41, 0x7F, 0x00, 0x04, 0x02, 0x01, 0x02, 0x04, // \ ] ^
    0x40, 0x40, 0x40, 0x40, 0x40, 0x00, 0x01, 0x02, 0x04, 0x00, 0x20, 0x54, 0x54, 0x54, 0x78, // _ ` a
    0x7F, 0x48, 0x44, 0x44, 0x38, 0x38, 0x44, 0x44, 0x44, 0x20, 0x38, 0x44, 0x44, 0x48, 0x7F, // b c d
    0x38, 0x54, 0x54, 0x54, 0x18, 0x08, 0x7E, 0x09, 0x01, 0x02, 0x0C, 0x52, 0x52, 0x52, 0x3E, // e f g
    0x7F, 0x08, 0x04, 0x04, 0x78, 0x00, 0x44, 0x7D, 0x40, 0x00, 0x20, 0x40, 0x44, 0x3D, 0x00, // h i j
    0x7F, 0x10, 0x28, 0x44, 0x00, 0x00, 0x41, 0x7F, 0x40, 0x00, 0x7C, 0x04, 0x18, 0x04, 0x78, // k l m
    0x7C, 0x08, 0x04, 0x04, 0x78, 0x38, 0x44, 0x44, 0x44, 0x38, 0x7C, 0x14, 0x14, 0x14, 0x08, // n o p
    0x08, 0x14, 0x14, 0x18, 0x7C, 0x7C, 0x08, 0x04, 0x04, 0x08, 0x48, 0x54, 0x54, 0x54, 0x20, // q r s
    0x04, 0x3F, 0x44, 0x40, 0x20, 0x3C, 0x40, 0x40, 0x20, 0x7C, 0x1C, 0x20, 0x40, 0x20, 0x1C, // t u v
    0x3C, 0x40, 0x30, 0x40, 0x3C, 0x44, 0x28, 0x10, 0x28, 0x44, 0x0C, 0x50, 0x50, 0x50, 0x3C, // w x y
    0x44, 0x64, 0x54, 0x4C, 0x44, 0x00, 0x08, 0x36, 0x41, 0x00, 0x00, 0x00, 0x7F, 0x00, 0x00, // z { |
    0x00, 0x41, 0x36, 0x08, 0x00, 0x10, 0x08, 0x08, 0x10, 0x08                                // } ~
};

// special chars
static const uint16_t ExtraCp[]         = {0xE4, 0xF6, 0xFC, 0xC4, 0xD6, 0xDC, 0xDF, 0xB0};
static const uint8_t Extra5x7[] PROGMEM = {
    0x20, 0x55, 0x54, 0x55, 0x78, // ä
    0x38, 0x45, 0x44, 0x45, 0x38, // ö
    0x3C, 0x41, 0x40, 0x21, 0x7C, // ü
    0x78, 0x15, 0x14, 0x15, 0x78, // Ä
    0x7C, 0x45, 0x44, 0x45, 0x7C, // Ö
    0x7C, 0x41, 0x40, 0x41, 0x7C, // Ü
    0x7E, 0x49, 0x49, 0x36, 0x00, // ß
    0x00, 0x06, 0x09, 0x09, 0x06  // °
};

static_assert(sizeof(Font5x7) == 95 * 5, "font table size");
static_assert(sizeof(Extra5x7) == sizeof(ExtraCp) / sizeof(ExtraCp[0]) * 5, "extra font table size");

// next code point of an UTF-8 string, unsupported sequences give '?'
static uint16_t nextCp(const char*& str) {
    const uint8_t c = static_cast<uint8_t>(*str++);
    if (c < 0x80)
        return c;
    if (((c & 0xE0) == 0xC0) && ((*str & 0xC0) == 0x80))
        return static_cast<uint16_t>(((c & 0x1F) << 6) | (*str++ & 0x3F));
    while ((*str & 0xC0) == 0x80)
        str++;
    return '?';
}

static const uint8_t* glyph5x7(uint16_t cp) {
    if ((cp >= 0x20) && (cp <= 0x7E))
        return &Font5x7[(cp - 0x20) * 5];
    for (uint8_t i = 0; i < sizeof(ExtraCp) / sizeof(ExtraCp[0]); i++) {
        if (ExtraCp[i] == cp)
            return &Extra5x7[i * 5];
    }
    return &Font5x7[('?' - 0x20) * 5];
}

static const OledGlyph* findGlyph(const OledFont& font, uint16_t cp) {
    uint16_t lo = 0, hi = font.count;
    while (lo < hi) {
        const uint16_t mid = (lo + hi) / 2;
        if (font.glyphs[mid].cp == cp)
            return &font.glyphs[mid];
        if (font.glyphs[mid].cp < cp)
            lo = mid + 1;
        else
            hi = mid;
    }
    return (cp != '?') ? findGlyph(font, '?') : nullptr;
}

// SPI device on the bus shared with radios / ePaper. Only clock and MOSI are routed
// to the display pins while the device owns the bus, CS is handled by the driver.
class OledSpi : public SpiPatcherHandle {
    public:
        bool init(int8_t cs, int8_t dc, int8_t rst, int8_t clk, int8_t mosi) {
            if (mDev)
                return true;
            if ((cs < 0) || (dc < 0) || (clk < 0) || (mosi < 0))
                return false;

            mMosi = static_cast<gpio_num_t>(mosi);
            mClk  = static_cast<gpio_num_t>(clk);
            mDc   = static_cast<gpio_num_t>(dc);

            // same host selection as epdHal, so both end up on the same bus
    #if defined(CONFIG_IDF_TARGET_ESP32S3)
            mHost = SPI3_HOST;
    #else
            mHost = (14 == clk) ? SPI2_HOST : SPI_HOST_OTHER;
    #endif
            mPatcher = SpiPatcher::getInstance(mHost);

            gpio_reset_pin(mMosi);
            gpio_set_direction(mMosi, GPIO_MODE_OUTPUT);
            gpio_set_level(mMosi, 1);
            gpio_reset_pin(mClk);
            gpio_set_direction(mClk, GPIO_MODE_OUTPUT);
            gpio_set_level(mClk, 0);
            gpio_reset_pin(mDc);
            gpio_set_direction(mDc, GPIO_MODE_OUTPUT);
            gpio_set_level(mDc, 1);

            gpio_reset_pin(static_cast<gpio_num_t>(cs));
            spi_device_interface_config_t devcfg = {};
            devcfg.mode                          = 0;
            devcfg.clock_speed_hz                = 8000000;
            devcfg.spics_io_num                  = cs;
            devcfg.queue_size                    = 1;
            mPatcher->addDevice(mHost, &devcfg, &mDev);
            mPatcher->registerDevice(SpiPatcher::Device::Oled);

            if (rst >= 0) {
                const gpio_num_t pin = static_cast<gpio_num_t>(rst);
                gpio_reset_pin(pin);
                gpio_set_direction(pin, GPIO_MODE_OUTPUT);
                gpio_set_level(pin, 1);
                delay(1);
                gpio_set_level(pin, 0);
                delay(10);
                gpio_set_level(pin, 1);
                delay(10);
            }
            return true;
        }

        void patch() override {
            esp_rom_gpio_connect_out_signal(mMosi, spi_periph_signal[mHost].spid_out, false, false);
            esp_rom_gpio_connect_out_signal(mClk, spi_periph_signal[mHost].spiclk_out, false, false);
        }

        void unpatch() override {
            esp_rom_gpio_connect_out_signal(mMosi, SIG_GPIO_OUT_IDX, false, false);
            esp_rom_gpio_connect_out_signal(mClk, SIG_GPIO_OUT_IDX, false, false);
        }

        void write(const uint8_t* buf, size_t len, bool isData) {
            constexpr size_t Chunk = SOC_SPI_MAXIMUM_BUFFER_SIZE; // bus has no DMA

            gpio_set_level(mDc, isData);
            mPatcher->request(this);
            spi_device_acquire_bus(mDev, portMAX_DELAY);
            while (len) {
                const size_t n      = (len < Chunk) ? len : Chunk;
                spi_transaction_t t = {};
                t.flags             = (len > n) ? SPI_TRANS_CS_KEEP_ACTIVE : 0;
                t.length            = n * 8;
                t.tx_buffer         = buf;
                ESP_ERROR_CHECK(spi_device_polling_transmit(mDev, &t));
                buf += n;
                len -= n;
            }
            spi_device_release_bus(mDev);
            mPatcher->release();
        }

    private:
        gpio_num_t mMosi         = GPIO_NUM_NC;
        gpio_num_t mClk          = GPIO_NUM_NC;
        gpio_num_t mDc           = GPIO_NUM_NC;
        spi_host_device_t mHost  = SPI_HOST_OTHER;
        spi_device_handle_t mDev = nullptr;
        SpiPatcher* mPatcher     = nullptr;
};

bool OledDriver::beginI2c(uint8_t addr, bool sh1106) {
    mAddr   = addr;
    mSh1106 = sh1106;
    return start();
}

bool OledDriver::beginSpi(int8_t cs, int8_t dc, int8_t rst, int8_t clk, int8_t mosi) {
    if (nullptr == mSpi)
        mSpi = new OledSpi();

    mSh1106 = false;
    if (!mSpi->init(cs, dc, rst, clk, mosi))
        return false;
    return start();
}

bool OledDriver::start() {
    if (nullptr == mBuf)
        mBuf = static_cast<uint8_t*>(calloc(Width * Height / 8, 1));
    if (nullptr == mBuf)
        return false;

    // SPI OLED must not require an initialized I2C bus.
    if (!mSpi) {
        I2C& i2c = I2C::instance();
        if (!i2c.isInitialized())
            return false;

        if (!i2c.lock(portMAX_DELAY))
            return false;
        Wire.beginTransmission(mAddr);
        const uint8_t retval = Wire.endTransmission();
        i2c.unlock();
        if (retval != 0)
            return false; // no ACK
    }

    // SSD1306 and SSD1309 share the same sequence
    cmd({0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0x8D, 0x14,
         0xA1, 0xC8, 0xDA, 0x12, 0xD9, 0x22, 0xDB, 0x40, 0xA4, 0xA6});
    if (!mSh1106)
        cmd({0x20, 0x00}); // horizontal addressing

    clear();
    flush();
    setPower(true);
    return true;
}

void OledDriver::flush() {
    if (nullptr == mBuf)
        return;

    if (mSh1106) {
        // page addressing, RAM is 132 columns wide, visible area starts at column 2
        for (uint8_t page = 0; page < Height / 8; page++) {
            cmd({static_cast<uint8_t>(0xB0 | page), 0x02, 0x10});
            data(&mBuf[page * Width], Width);
        }
    } else {
        cmd({0x21, 0, Width - 1, 0x22, 0, Height / 8 - 1});
        data(mBuf, Width * Height / 8);
    }
}

void OledDriver::clear() {
    if (mBuf)
        memset(mBuf, 0, Width * Height / 8);
}

void OledDriver::setContrast(uint8_t contrast) { cmd({0x81, contrast}); }

void OledDriver::setPower(bool on) { cmd({static_cast<uint8_t>(on ? 0xAF : 0xAE)}); }

void OledDriver::pixel(int16_t x, int16_t y) {
    // unsigned compare also catches negative values
    if (!mBuf || (static_cast<uint16_t>(x) >= Width) || (static_cast<uint16_t>(y) >= Height))
        return;
    if (mFlip) {
        x = Width - 1 - x;
        y = Height - 1 - y;
    }
    mBuf[x + (y >> 3) * Width] |= static_cast<uint8_t>(1 << (y & 7));
}

void OledDriver::fillRect(int16_t x, int16_t y, int16_t w, int16_t h) {
    for (int16_t j = 0; j < h; j++) {
        for (int16_t i = 0; i < w; i++)
            pixel(x + i, y + j);
    }
}

void OledDriver::bitmap(int16_t x, int16_t y, const uint8_t* bmp, int16_t w, int16_t h) {
    const int16_t rowBytes = (w + 7) / 8;
    for (int16_t j = 0; j < h; j++) {
        for (int16_t i = 0; i < w; i++) {
            if (pgm_read_byte(&bmp[j * rowBytes + i / 8]) & (0x80 >> (i & 7)))
                pixel(x + i, y + j);
        }
    }
}

void OledDriver::text(int16_t x, int16_t y, const char* str, const OledFont* font) {
    while (*str) {
        const uint16_t cp = nextCp(str);

        if (nullptr == font) {
            const uint8_t* glyph = glyph5x7(cp);
            for (uint8_t col = 0; col < 5; col++) {
                const uint8_t bits = pgm_read_byte(&glyph[col]);
                for (uint8_t row = 0; row < 7; row++) {
                    if (bits & (1 << row))
                        pixel(x + col, y + row);
                }
            }
            x += 6;
        } else {
            const OledGlyph* g = findGlyph(*font, cp);
            if (nullptr == g)
                continue;

            uint32_t bit = static_cast<uint32_t>(g->offset) * 8;
            for (uint8_t j = 0; j < g->h; j++) {
                for (uint8_t i = 0; i < g->w; i++, bit++) {
                    if (pgm_read_byte(&font->bitmap[bit >> 3]) & (0x80 >> (bit & 7)))
                        pixel(x + g->xOff + i, y + g->yOff + j);
                }
            }
            x += g->advance;
        }
    }
}

// advance of all characters, includes the gap behind the last one
int16_t OledDriver::textWidth(const char* str, const OledFont* font) {
    int16_t w = 0;
    while (*str) {
        const uint16_t cp = nextCp(str);
        if (nullptr == font)
            w += 6;
        else {
            const OledGlyph* g = findGlyph(*font, cp);
            if (g)
                w += g->advance;
        }
    }
    return w;
}

void OledDriver::cmd(std::initializer_list<uint8_t> list) {
    if (mSpi) {
        mSpi->write(list.begin(), list.size(), false);
        return;
    }

    I2C& i2c = I2C::instance();
    if (!i2c.isInitialized())
        return;

    if (i2c.lock(portMAX_DELAY)) {
        Wire.beginTransmission(mAddr);
        Wire.write(static_cast<uint8_t>(0x00)); // control byte: commands
        for (uint8_t c : list)
            Wire.write(c);
        Wire.endTransmission();
        i2c.unlock();
    }
}

void OledDriver::data(const uint8_t* buf, size_t len) {
    if (mSpi) {
        mSpi->write(buf, len, true);
        return;
    }

    I2C& i2c = I2C::instance();
    if (!i2c.isInitialized())
        return;

    if (i2c.lock(portMAX_DELAY)) {
        constexpr size_t Chunk = 32; // Wire buffer is 128 bytes
        for (size_t i = 0; i < len; i += Chunk) {
            Wire.beginTransmission(mAddr);
            Wire.write(static_cast<uint8_t>(0x40)); // control byte: data
            Wire.write(&buf[i], ((len - i) < Chunk) ? (len - i) : Chunk);
            Wire.endTransmission();
        }
        i2c.unlock();
    }
}

#endif /*ENABLE_PLUGIN_DISPLAY*/
