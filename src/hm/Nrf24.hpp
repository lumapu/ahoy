//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __NRF24_HPP__
    #define __NRF24_HPP__

    #include <Arduino.h>
    #include <esp_rom_gpio.h>
    #include <algorithm>
    #include <cstring>

    #include "utils/SpiPatcher.h"

class Nrf24 : public SpiPatcherHandle {
    public: /* types */
        static constexpr uint8_t IrqRxDr  = 0x40;
        static constexpr uint8_t IrqTxDs  = 0x20;
        static constexpr uint8_t IrqMaxRt = 0x10;

    private: /* types */
        static constexpr uint8_t MaxPayload      = 32;
        static constexpr uint8_t AddrLen         = 5;
        static constexpr uint8_t RetryDelay      = 3; // ARD code, 1000us
        static constexpr uint8_t DefaultPower    = 1;
        static constexpr uint8_t DefaultRetries  = 15;
        static constexpr uint32_t PowerUpDelayMs = 5; // datasheet 1.5ms, + variants up to 4.5ms

        static constexpr uint8_t CmdReadReg   = 0x00;
        static constexpr uint8_t CmdWriteReg  = 0x20;
        static constexpr uint8_t CmdActivate  = 0x50;
        static constexpr uint8_t CmdRxPlWid   = 0x60;
        static constexpr uint8_t CmdRxPayload = 0x61;
        static constexpr uint8_t CmdTxPayload = 0xA0;
        static constexpr uint8_t CmdFlushTx   = 0xE1;
        static constexpr uint8_t CmdFlushRx   = 0xE2;

        static constexpr uint8_t RegConfig    = 0x00;
        static constexpr uint8_t RegEnAa      = 0x01;
        static constexpr uint8_t RegEnRxAddr  = 0x02;
        static constexpr uint8_t RegSetupAw   = 0x03;
        static constexpr uint8_t RegSetupRetr = 0x04;
        static constexpr uint8_t RegRfCh      = 0x05;
        static constexpr uint8_t RegRfSetup   = 0x06;
        static constexpr uint8_t RegStatus    = 0x07;
        static constexpr uint8_t RegObserveTx = 0x08;
        static constexpr uint8_t RegCd        = 0x09;
        static constexpr uint8_t RegRxAddrP0  = 0x0A;
        static constexpr uint8_t RegRxAddrP1  = 0x0B;
        static constexpr uint8_t RegTxAddr    = 0x10;
        static constexpr uint8_t RegDynpd     = 0x1C;
        static constexpr uint8_t RegFeature   = 0x1D;

        static constexpr uint8_t CfgCrc16   = 0x0C; // EN_CRC | CRCO
        static constexpr uint8_t CfgPwrUp   = 0x02;
        static constexpr uint8_t CfgPrimRx  = 0x01;
        static constexpr uint8_t RfDrLow    = 0x20; // 250kbps, nRF24L01+ only
        static constexpr uint8_t RfDrHigh   = 0x08;
        static constexpr uint8_t RfLnaHcurr = 0x01;
        static constexpr uint8_t FeatEnDpl  = 0x04;

    public:
        Nrf24()
            : mSpi {nullptr}
            , mSpiPatcher {nullptr}
            , mInitialized {false}
            , mConfig {0}
            , mChannel {0xFF}
            , mRetries {0x0F}
            , mPower {0xFF}
            , mTxActive {false}
            , mTxAddr {} {}

        ~Nrf24() override {
            if (nullptr != mSpiPatcher) {
                mSpiPatcher->detach(this);
                mSpiPatcher->unregisterDevice(SpiPatcher::Device::Nrf24);
                mSpiPatcher->removeDevice(mHostDevice, mSpi);
            }
            mSpi         = nullptr;
            mSpiPatcher  = nullptr;
            mInitialized = false;
        }

        void patch() override {
            esp_rom_gpio_connect_out_signal(mPinMosi, spi_periph_signal[mHostDevice].spid_out, false, false);
            esp_rom_gpio_connect_in_signal(mPinMiso, spi_periph_signal[mHostDevice].spiq_in, false);
            esp_rom_gpio_connect_out_signal(mPinClk, spi_periph_signal[mHostDevice].spiclk_out, false, false);
        }

        void unpatch() override {
            esp_rom_gpio_connect_out_signal(mPinMosi, SIG_GPIO_OUT_IDX, false, false);
            esp_rom_gpio_connect_in_signal(mPinMiso, GPIO_MATRIX_CONST_ZERO_INPUT, false);
            esp_rom_gpio_connect_out_signal(mPinClk, SIG_GPIO_OUT_IDX, false, false);
        }

        bool isInitialized() const { return mInitialized; }

        void init(int8_t mosi, int8_t miso, int8_t sclk, int8_t cs, int8_t en, int32_t speed) {
            mPinMosi = static_cast<gpio_num_t>(mosi);
            mPinMiso = static_cast<gpio_num_t>(miso);
            mPinClk  = static_cast<gpio_num_t>(sclk);
            mPinCs   = static_cast<gpio_num_t>(cs);
            mPinEn   = static_cast<gpio_num_t>(en);

    #if defined(CONFIG_IDF_TARGET_ESP32S3)
            mHostDevice = SPI2_HOST;
    #else
            mHostDevice = (14 == sclk) ? SPI2_HOST : SPI_HOST_OTHER;
    #endif

            mSpiPatcher = SpiPatcher::getInstance(mHostDevice);

            gpio_reset_pin(mPinMosi);
            gpio_set_direction(mPinMosi, GPIO_MODE_OUTPUT);
            gpio_set_level(mPinMosi, 1);

            gpio_reset_pin(mPinMiso);
            gpio_set_direction(mPinMiso, GPIO_MODE_INPUT);

            gpio_reset_pin(mPinClk);
            gpio_set_direction(mPinClk, GPIO_MODE_OUTPUT);
            gpio_set_level(mPinClk, 0);

            gpio_reset_pin(mPinCs);
            request_spi();
            spi_device_interface_config_t devcfg = {.command_bits     = 0,
                                                    .address_bits     = 0,
                                                    .dummy_bits       = 0,
                                                    .mode             = 0,
                                                    .duty_cycle_pos   = 0,
                                                    .cs_ena_pretrans  = 0,
                                                    .cs_ena_posttrans = 0,
                                                    .clock_speed_hz   = speed,
                                                    .input_delay_ns   = 0,
                                                    .spics_io_num     = mPinCs,
                                                    .flags            = 0,
                                                    .queue_size       = 1,
                                                    .pre_cb           = nullptr,
                                                    .post_cb          = nullptr};
            mSpiPatcher->addDevice(mHostDevice, &devcfg, &mSpi);
            mSpiPatcher->registerDevice(SpiPatcher::Device::Nrf24);
            release_spi();

            gpio_reset_pin(mPinEn);
            gpio_set_direction(mPinEn, GPIO_MODE_OUTPUT);
            gpio_set_level(mPinEn, 0);

            mInitialized = true;
        }

        bool begin(const uint8_t* rxAddr) {
            ce(false);
            mConfig   = CfgCrc16 | CfgPwrUp;
            mChannel  = 0xFF;
            mRetries  = 0x0F;
            mPower    = 0xFF;
            mTxActive = false;
            memset(mTxAddr, 0, AddrLen);

            writeReg(RegConfig, mConfig);
            writeReg(RegSetupAw, 0x03);
            writeReg(RegEnAa, 0x03);
            writeReg(RegEnRxAddr, 0x03);
            writeReg(RegRxAddrP1, rxAddr, AddrLen);

            writeReg(RegFeature, FeatEnDpl);
            if (FeatEnDpl != readReg(RegFeature)) {
                const uint8_t key = 0x73;
                cmd(CmdActivate, &key, nullptr, 1);
                writeReg(RegFeature, FeatEnDpl);
            }
            writeReg(RegDynpd, 0x03);

            setPower(DefaultPower);
            setRetries(DefaultRetries);

            flushTx();
            flushRx();
            clearIrq();
            delay(PowerUpDelayMs);

            return isConnected();
        }

        bool isConnected() { return 0x03 == readReg(RegSetupAw); }

        // 0 = 1Mbps, 1 = 2Mbps, 2 = 250kbps
        uint8_t getDataRate() {
            const uint8_t v = readReg(RegRfSetup);
            return (v & RfDrLow) ? 2 : ((v & RfDrHigh) ? 1 : 0);
        }

        void setPower(uint8_t level) {
            level &= 0x03;
            if (level == mPower)
                return;
            writeReg(RegRfSetup, RfDrLow | (level << 1) | RfLnaHcurr);
            mPower = level;
        }

        void setRetries(uint8_t count) { setRetries(RetryDelay, count); }

        void setRetries(uint8_t delay, uint8_t count) {
            const uint8_t v = ((delay & 0x0F) << 4) | (count & 0x0F);
            if (v == mRetries)
                return;
            writeReg(RegSetupRetr, v);
            mRetries = v;
        }

        void setChannel(uint8_t ch) {
            if (ch == mChannel)
                return;
            writeReg(RegRfCh, ch);
            mChannel = ch;
        }

        void transmit(uint8_t ch, const uint8_t* addr, const uint8_t* buf, uint8_t len, bool flushRxBefore = true) {
            ce(false);
            mTxActive = false;
            setMode(false);
            if (flushRxBefore)
                flushRx();
            setChannel(ch);
            if (0 != memcmp(addr, mTxAddr, AddrLen)) {
                memcpy(mTxAddr, addr, AddrLen);
                writeReg(RegTxAddr, addr, AddrLen);
                writeReg(RegRxAddrP0, addr, AddrLen);
            }
            cmd(CmdTxPayload, buf, nullptr, len);
            ce(true);
            mTxActive = true;
        }

        // CE is still high after the previous transmit(), the next payload starts right away
        bool isTxActive(uint8_t ch, const uint8_t* addr) const {
            return mTxActive && (ch == mChannel) && (0 == memcmp(addr, mTxAddr, AddrLen));
        }

        void transmitFast(const uint8_t* buf, uint8_t len) { cmd(CmdTxPayload, buf, nullptr, len); }

    #if defined(ENABLE_IV_FIRMWARE_UPDATE)
        bool waitForTxComplete(uint32_t timeoutUs = 60000, bool keepCeHigh = false) {
            const uint32_t start = micros();
            uint8_t status       = 0;
            while ((micros() - start) < timeoutUs) {
                status = readReg(RegStatus);
                if (status & (IrqTxDs | IrqMaxRt))
                    break;
                delayMicroseconds(50);
            }

            status |= readReg(RegStatus);
            const bool ok = (status & IrqTxDs) != 0;
            writeReg(RegStatus, IrqTxDs | IrqMaxRt);

            if (!ok) {
                stop();
                flushTx();
            } else if (!keepCeHigh) {
                stop();
            }

            return ok;
        }

        bool transmitBlocking(uint8_t ch, const uint8_t* addr, const uint8_t* buf, uint8_t len,
                              uint32_t timeoutUs = 60000, bool flushRxBefore = true, bool keepCeHigh = false) {
            stop();
            writeReg(RegStatus, IrqTxDs | IrqMaxRt);
            flushTx();
            transmit(ch, addr, buf, len, flushRxBefore);
            return waitForTxComplete(timeoutUs, keepCeHigh);
        }

        bool transmitFastBlocking(const uint8_t* buf, uint8_t len, uint32_t timeoutUs = 60000,
                                  bool keepCeHigh = false) {
            if (!mTxActive)
                return false;
            writeReg(RegStatus, IrqTxDs | IrqMaxRt);
            transmitFast(buf, len);
            return waitForTxComplete(timeoutUs, keepCeHigh);
        }

        void recoverAfterFirmware() {
            stop();
            clearIrq();
            flushTx();
            flushRx();
            setRetries(DefaultRetries);
        }
    #endif /*ENABLE_IV_FIRMWARE_UPDATE*/

        void listen(uint8_t ch) {
            ce(false);
            mTxActive = false;
            setMode(true);
            setChannel(ch);
            ce(true);
        }

        void stop() {
            ce(false);
            mTxActive = false;
        }

        // returns the pending IRQ flags and clears them
        uint8_t clearIrq() {
            const uint8_t flags = IrqRxDr | IrqTxDs | IrqMaxRt;
            return cmd(CmdWriteReg | RegStatus, &flags, nullptr, 1) & flags;
        }

        uint8_t getRetransmits() { return readReg(RegObserveTx) & 0x0F; }

        // 0 if the RX FIFO is empty or holds an invalid payload
        uint8_t payloadLength() {
            uint8_t len          = 0;
            const uint8_t status = cmd(CmdRxPlWid, nullptr, &len, 1);
            if (0x07 == ((status >> 1) & 0x07))
                return 0;
            if ((0 == len) || (len > MaxPayload)) {
                flushRx();
                return 0;
            }
            return len;
        }

        void read(uint8_t* buf, uint8_t len) { cmd(CmdRxPayload, nullptr, buf, len); }

        bool carrierDetect() { return (readReg(RegCd) & 0x01) != 0; }

        void flushTx() { cmd(CmdFlushTx); }

        void flushRx() { cmd(CmdFlushRx); }

    private:
        void ce(bool level) { gpio_set_level(mPinEn, level); }

        void setMode(bool rx) {
            if (rx == ((mConfig & CfgPrimRx) != 0))
                return;
            mConfig ^= CfgPrimRx;
            writeReg(RegConfig, mConfig);
            writeReg(RegEnRxAddr, rx ? 0x02 : 0x03); // pipe 0 only listens for ACKs while transmitting
        }

        uint8_t readReg(uint8_t reg) {
            uint8_t v = 0;
            cmd(CmdReadReg | reg, nullptr, &v, 1);
            return v;
        }

        void writeReg(uint8_t reg, uint8_t v) { cmd(CmdWriteReg | reg, &v, nullptr, 1); }

        void writeReg(uint8_t reg, const uint8_t* buf, uint8_t len) { cmd(CmdWriteReg | reg, buf, nullptr, len); }

        uint8_t cmd(uint8_t c, const uint8_t* tx = nullptr, uint8_t* rx = nullptr, uint8_t len = 0) {
            uint8_t data[MaxPayload + 1];
            if (len > MaxPayload)
                len = MaxPayload;
            data[0] = c;
            if (nullptr != tx)
                memcpy(&data[1], tx, len);
            else
                memset(&data[1], 0xFF, len);

            spi_transaction_t t = {};
            t.length            = (static_cast<size_t>(len) + 1u) << 3;
            t.rxlength          = t.length;
            t.tx_buffer         = data;
            t.rx_buffer         = data;

            request_spi();
            ESP_ERROR_CHECK(spi_device_polling_transmit(mSpi, &t));
            release_spi();

            if (nullptr != rx)
                memcpy(rx, &data[1], len);
            return data[0]; // status
        }

        inline void request_spi() { mSpiPatcher->request(this); }

        inline void release_spi() { mSpiPatcher->release(); }

    private:
        gpio_num_t mPinMosi = GPIO_NUM_NC;
        gpio_num_t mPinMiso = GPIO_NUM_NC;
        gpio_num_t mPinClk  = GPIO_NUM_NC;
        gpio_num_t mPinCs   = GPIO_NUM_NC;
        gpio_num_t mPinEn   = GPIO_NUM_NC;

        spi_host_device_t mHostDevice;
        spi_device_handle_t mSpi;
        SpiPatcher* mSpiPatcher;
        bool mInitialized;

        uint8_t mConfig;
        uint8_t mChannel;
        uint8_t mRetries;
        uint8_t mPower;
        bool mTxActive;
        uint8_t mTxAddr[AddrLen];
};

#endif /*__NRF24_HPP__*/
