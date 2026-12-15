//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#include "esp_err.h"
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <vector>
#include <deque>
#include <functional>

#ifndef SOC_SPI_PERIPH_NUM
    #define SOC_SPI_PERIPH_NUM 3
#endif

#ifndef SOC_SPI_MAXIMUM_BUFFER_SIZE
    #define SOC_SPI_MAXIMUM_BUFFER_SIZE 64
#endif

typedef enum { SPI1_HOST = 0, SPI2_HOST = 1, SPI3_HOST = 2, SPI_HOST_MAX = 3 } spi_host_device_t;

typedef enum { SPI_DMA_DISABLED = 0, SPI_DMA_CH1 = 1, SPI_DMA_CH2 = 2, SPI_DMA_CH_AUTO = 3 } spi_common_dma_t;

typedef struct {
        int mosi_io_num;
        int miso_io_num;
        int sclk_io_num;
        int quadwp_io_num;
        int quadhd_io_num;
        int data4_io_num;
        int data5_io_num;
        int data6_io_num;
        int data7_io_num;
        int max_transfer_sz;
        uint32_t flags;
        int intr_flags;
} spi_bus_config_t;

typedef struct {
        int command_bits;
        int address_bits;
        int dummy_bits;
        int mode;
        int duty_cycle_pos;
        int cs_ena_pretrans;
        int cs_ena_posttrans;
        int clock_speed_hz;
        int input_delay_ns;
        int spics_io_num;
        uint32_t flags;
        int queue_size;
        void* pre_cb;
        void* post_cb;
} spi_device_interface_config_t;

typedef struct spi_device_t* spi_device_handle_t;

typedef struct {
        size_t length;
        size_t rxlength;
        const void* tx_buffer;
        void* rx_buffer;
} spi_transaction_t;

struct SpiTransferRecord {
        std::vector<uint8_t> tx;
        std::vector<uint8_t> rx;
};

struct MockNrfChip {
        uint8_t regs[0x20]     = {0};
        uint8_t rxAddrP0[5]    = {0};
        uint8_t rxAddrP1[5]    = {0};
        uint8_t txAddr[5]      = {0};
        bool activated         = false;
        bool featureLocked     = false;
        uint8_t statusOverride = 0;
        bool useStatusOverride = false;
        std::deque<uint8_t> statusSequence;
        std::deque<std::vector<uint8_t>> rxFifo;
        std::vector<std::vector<uint8_t>> txFifo;
        int flushTxCount                         = 0;
        int flushRxCount                         = 0;
        int addDeviceCount                       = 0;
        int removeDeviceCount                    = 0;
        spi_host_device_t lastHost               = SPI1_HOST;
        spi_device_interface_config_t lastDevCfg = {};
        std::vector<SpiTransferRecord> transfers;
        std::function<void()> onBeforeSpiTransfer = nullptr;

        void reset() {
            memset(regs, 0, sizeof(regs));
            memset(rxAddrP0, 0, sizeof(rxAddrP0));
            memset(rxAddrP1, 0, sizeof(rxAddrP1));
            memset(txAddr, 0, sizeof(txAddr));
            regs[0x03]        = 0x03; // Default SETUP_AW
            regs[0x07]        = 0x0E; // Default STATUS (RX FIFO empty)
            activated         = false;
            featureLocked     = false;
            statusOverride    = 0;
            useStatusOverride = false;
            statusSequence.clear();
            rxFifo.clear();
            txFifo.clear();
            flushTxCount      = 0;
            flushRxCount      = 0;
            addDeviceCount    = 0;
            removeDeviceCount = 0;
            lastHost          = SPI1_HOST;
            memset(&lastDevCfg, 0, sizeof(lastDevCfg));
            transfers.clear();
            onBeforeSpiTransfer = nullptr;
        }

        uint8_t currentStatus() {
            if (!statusSequence.empty()) {
                uint8_t s = statusSequence.front();
                statusSequence.pop_front();
                return s;
            }
            if (useStatusOverride) {
                return statusOverride;
            }
            uint8_t s = regs[0x07] & 0x70;
            if (rxFifo.empty()) {
                s |= 0x0E; // Pipe 7 = RX FIFO empty
            }
            return s;
        }
};

inline MockNrfChip& getMockChip() {
    static MockNrfChip chip;
    return chip;
}

inline esp_err_t spi_bus_initialize(spi_host_device_t, const spi_bus_config_t*, spi_common_dma_t) { return ESP_OK; }

inline esp_err_t spi_bus_add_device(spi_host_device_t host_id, const spi_device_interface_config_t* dev_config,
                                    spi_device_handle_t* handle) {
    auto& chip = getMockChip();
    chip.addDeviceCount++;
    chip.lastHost = host_id;
    if (dev_config) {
        chip.lastDevCfg = *dev_config;
    }
    if (handle) {
        *handle = reinterpret_cast<spi_device_handle_t>(0x1234);
    }
    return ESP_OK;
}

inline esp_err_t spi_bus_remove_device(spi_device_handle_t) {
    getMockChip().removeDeviceCount++;
    return ESP_OK;
}

inline esp_err_t spi_device_polling_transmit(spi_device_handle_t, spi_transaction_t* t) {
    auto& chip = getMockChip();
    if (chip.onBeforeSpiTransfer) {
        chip.onBeforeSpiTransfer();
    }

    size_t bytes      = t->length >> 3;
    const uint8_t* tx = static_cast<const uint8_t*>(t->tx_buffer);
    uint8_t* rx       = static_cast<uint8_t*>(t->rx_buffer);

    std::vector<uint8_t> txCopy(tx, tx + bytes);
    uint8_t cmd = txCopy[0];
    rx[0]       = chip.currentStatus();

    if ((cmd & 0xE0) == 0x00) { // R_REGISTER
        uint8_t reg = cmd & 0x1F;
        if (reg == 0x0A && bytes >= 6)
            memcpy(&rx[1], chip.rxAddrP0, 5);
        else if (reg == 0x0B && bytes >= 6)
            memcpy(&rx[1], chip.rxAddrP1, 5);
        else if (reg == 0x10 && bytes >= 6)
            memcpy(&rx[1], chip.txAddr, 5);
        else if (bytes >= 2)
            rx[1] = chip.regs[reg];
    } else if ((cmd & 0xE0) == 0x20) { // W_REGISTER
        uint8_t reg = cmd & 0x1F;
        if (reg == 0x0A && bytes >= 6)
            memcpy(chip.rxAddrP0, &txCopy[1], 5);
        else if (reg == 0x0B && bytes >= 6)
            memcpy(chip.rxAddrP1, &txCopy[1], 5);
        else if (reg == 0x10 && bytes >= 6)
            memcpy(chip.txAddr, &txCopy[1], 5);
        else if (reg == 0x07 && bytes >= 2) {
            chip.regs[0x07] &= ~(txCopy[1] & 0x70); // Clear W1C IRQ bits
        } else if (reg == 0x1D && bytes >= 2) {
            if (!chip.featureLocked || chip.activated) {
                chip.regs[0x1D] = txCopy[1];
            }
        } else if (bytes >= 2) {
            chip.regs[reg] = txCopy[1];
        }
    } else if (cmd == 0x50) { // ACTIVATE
        if (bytes >= 2 && txCopy[1] == 0x73) {
            chip.activated = true;
        }
    } else if (cmd == 0x60) { // R_RX_PL_WID
        if (bytes >= 2) {
            rx[1] = chip.rxFifo.empty() ? 0 : static_cast<uint8_t>(chip.rxFifo.front().size());
        }
    } else if (cmd == 0x61) { // R_RX_PAYLOAD
        if (!chip.rxFifo.empty()) {
            auto& pkt      = chip.rxFifo.front();
            size_t copyLen = (bytes - 1 < pkt.size()) ? (bytes - 1) : pkt.size();
            memcpy(&rx[1], pkt.data(), copyLen);
            chip.rxFifo.pop_front();
        }
    } else if (cmd == 0xA0) { // W_TX_PAYLOAD
        chip.txFifo.emplace_back(txCopy.begin() + 1, txCopy.end());
    } else if (cmd == 0xE1) { // FLUSH_TX
        chip.flushTxCount++;
        chip.txFifo.clear();
    } else if (cmd == 0xE2) { // FLUSH_RX
        chip.flushRxCount++;
        chip.rxFifo.clear();
    }

    std::vector<uint8_t> rxCopy(rx, rx + bytes);
    chip.transfers.push_back({txCopy, rxCopy});
    return ESP_OK;
}
