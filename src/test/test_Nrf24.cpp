//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>
#include <cstring>
#include <vector>

#ifndef ENABLE_IV_FIRMWARE_UPDATE
    #define ENABLE_IV_FIRMWARE_UPDATE
#endif

#include "Arduino.h"
#include "esp_rom_gpio.h"
#include "driver/spi_master.h"
#include "utils/SpiPatcher.h"
#include "hm/Nrf24.hpp"

class Nrf24Test : public ::testing::Test {
    protected:
        void SetUp() override {
            getMockGpio().reset();
            getMockChip().reset();
            mock_micros        = 0;
            mock_millis        = 0;
            mock_on_task_delay = nullptr;
        }
};

// -----------------------------------------------------------------------------
// Lifecycle, GPIO Pin Patching & Initialization
// -----------------------------------------------------------------------------

TEST_F(Nrf24Test, ConstructorAndDestructorCleanup) {
    {
        Nrf24 radio;
        EXPECT_FALSE(radio.isInitialized());
        radio.init(13, 12, 14, 15, 2, 1000000);
        EXPECT_TRUE(radio.isInitialized());
        EXPECT_EQ(1, getMockChip().addDeviceCount);
        EXPECT_EQ(static_cast<uint8_t>(SpiPatcher::Device::Nrf24), SpiPatcher::registeredDevices(SPI2_HOST));
    }
    // Destructor must cleanly unregister and remove SPI device via real SpiPatcher
    EXPECT_EQ(0u, SpiPatcher::registeredDevices(SPI2_HOST));
    EXPECT_EQ(1, getMockChip().removeDeviceCount);
}

TEST_F(Nrf24Test, DestructorWithoutInitDoesNotCrash) {
    { Nrf24 radio; }
    EXPECT_EQ(0, getMockChip().removeDeviceCount);
}

TEST_F(Nrf24Test, InitHostSelectionAndGpioSetup) {
    Nrf24 radio;

    // SCLK == 14 selects SPI2_HOST on non-S3 targets
    radio.init(13, 12, 14, 15, 2, 2000000);
    EXPECT_EQ(SPI2_HOST, getMockChip().lastHost);
    EXPECT_EQ(2000000, getMockChip().lastDevCfg.clock_speed_hz);
    EXPECT_EQ(15, getMockChip().lastDevCfg.spics_io_num);
    EXPECT_EQ(1, getMockGpio().levels[13]); // MOSI idle high
    EXPECT_EQ(0, getMockGpio().levels[14]); // CLK idle low
    EXPECT_EQ(0, getMockGpio().levels[2]);  // CE low

    // SCLK != 14 selects SPI_HOST_OTHER on non-S3 targets
    Nrf24 radioOther;
    radioOther.init(23, 19, 18, 5, 4, 1000000);
#if defined(CONFIG_IDF_TARGET_ESP32S3)
    EXPECT_EQ(SPI2_HOST, getMockChip().lastHost);
#else
    EXPECT_EQ(SPI_HOST_OTHER, getMockChip().lastHost);
#endif
}

TEST_F(Nrf24Test, PatchAndUnpatchGpioMatrix) {
    Nrf24 radio;
    radio.init(13, 12, 14, 15, 2, 1000000);
    getMockGpio().history.clear();

    radio.patch();
    ASSERT_EQ(3u, getMockGpio().history.size());
    EXPECT_EQ(GpioCall::CONNECT_OUT, getMockGpio().history[0].type);
    EXPECT_EQ(13, getMockGpio().history[0].pin);
    EXPECT_EQ(GpioCall::CONNECT_IN, getMockGpio().history[1].type);
    EXPECT_EQ(12, getMockGpio().history[1].pin);
    EXPECT_EQ(GpioCall::CONNECT_OUT, getMockGpio().history[2].type);
    EXPECT_EQ(14, getMockGpio().history[2].pin);

    getMockGpio().history.clear();
    radio.unpatch();
    ASSERT_EQ(3u, getMockGpio().history.size());
    EXPECT_EQ(SIG_GPIO_OUT_IDX, getMockGpio().history[0].arg1);
    EXPECT_EQ(GPIO_MATRIX_CONST_ZERO_INPUT, getMockGpio().history[1].arg1);
    EXPECT_EQ(SIG_GPIO_OUT_IDX, getMockGpio().history[2].arg1);
}

// -----------------------------------------------------------------------------
// Begin, Feature Activation & Connection Detection
// -----------------------------------------------------------------------------

TEST_F(Nrf24Test, BeginStandardAndLockedFeatureActivation) {
    Nrf24 radio;
    radio.init(13, 12, 14, 15, 2, 1000000);
    const uint8_t rxAddr[5] = {0xE7, 0xD3, 0xF0, 0x35, 0x77};

    // Case 1: Feature register unlocked by default
    EXPECT_TRUE(radio.begin(rxAddr));
    EXPECT_EQ(0, std::memcmp(rxAddr, getMockChip().rxAddrP1, 5));
    EXPECT_EQ(0x0E, getMockChip().regs[0x00]); // CRC16 | PWR_UP
    EXPECT_EQ(0x03, getMockChip().regs[0x03]); // AW = 5 bytes
    EXPECT_EQ(0x03, getMockChip().regs[0x01]); // EN_AA P0+P1
    EXPECT_EQ(0x03, getMockChip().regs[0x02]); // EN_RXADDR P0+P1
    EXPECT_EQ(0x04, getMockChip().regs[0x1D]); // FEAT_EN_DPL
    EXPECT_EQ(0x03, getMockChip().regs[0x1C]); // DYNPD P0+P1
    EXPECT_EQ(0x23, getMockChip().regs[0x06]); // 250kbps | Power 1 | LNA_HCURR
    EXPECT_EQ(0x3F, getMockChip().regs[0x04]); // ARD=3, ARC=15
    EXPECT_FALSE(getMockChip().activated);
    EXPECT_EQ(5u, mock_millis);

    // Case 2: Older nRF24L01 clone requiring ACTIVATE (0x50 0x73)
    getMockChip().reset();
    getMockChip().featureLocked = true;
    EXPECT_TRUE(radio.begin(rxAddr));
    EXPECT_TRUE(getMockChip().activated);
    EXPECT_EQ(0x04, getMockChip().regs[0x1D]);
}

TEST_F(Nrf24Test, IsConnectedEdgeCases) {
    Nrf24 radio;
    radio.init(13, 12, 14, 15, 2, 1000000);

    getMockChip().regs[0x03] = 0x03;
    EXPECT_TRUE(radio.isConnected());

    getMockChip().regs[0x03] = 0x00; // Disconnected / MISO pulled low
    EXPECT_FALSE(radio.isConnected());

    getMockChip().regs[0x03] = 0xFF; // Disconnected / MISO floating high
    EXPECT_FALSE(radio.isConnected());
}

// -----------------------------------------------------------------------------
// Radio Settings & Caching
// -----------------------------------------------------------------------------

TEST_F(Nrf24Test, DataRatePowerRetriesChannelAndCaching) {
    Nrf24 radio;
    radio.init(13, 12, 14, 15, 2, 1000000);
    const uint8_t addr[5] = {1, 2, 3, 4, 5};
    radio.begin(addr);

    // getDataRate: 0 = 1Mbps, 1 = 2Mbps, 2 = 250kbps
    getMockChip().regs[0x06] = 0x00;
    EXPECT_EQ(0u, radio.getDataRate());
    getMockChip().regs[0x06] = 0x08; // RF_DR_HIGH
    EXPECT_EQ(1u, radio.getDataRate());
    getMockChip().regs[0x06] = 0x20; // RF_DR_LOW
    EXPECT_EQ(2u, radio.getDataRate());

    // setPower caching & masking (level &= 0x03)
    getMockChip().transfers.clear();
    radio.setPower(0xFF); // Masks to 3, differs from initial 1 -> writes
    EXPECT_EQ(1u, getMockChip().transfers.size());
    EXPECT_EQ(0x20 | (3 << 1) | 0x01, getMockChip().regs[0x06]);

    radio.setPower(3); // Same cached value -> no SPI write
    EXPECT_EQ(1u, getMockChip().transfers.size());

    // setRetries caching & masking
    getMockChip().transfers.clear();
    radio.setRetries(0xFF, 0xFF); // Masks to 0xFF, differs from 0x3F -> writes
    EXPECT_EQ(1u, getMockChip().transfers.size());
    EXPECT_EQ(0xFF, getMockChip().regs[0x04]);

    radio.setRetries(15, 15); // Same cached value -> no SPI write
    EXPECT_EQ(1u, getMockChip().transfers.size());

    // setChannel caching
    getMockChip().transfers.clear();
    radio.setChannel(42);
    EXPECT_EQ(1u, getMockChip().transfers.size());
    EXPECT_EQ(42u, getMockChip().regs[0x05]);

    radio.setChannel(42); // Cached -> no SPI write
    EXPECT_EQ(1u, getMockChip().transfers.size());
}

// -----------------------------------------------------------------------------
// TX, Fast TX, RX, Payload Length & Buffer Overflow Protection
// -----------------------------------------------------------------------------

TEST_F(Nrf24Test, TransmitAndTxActiveState) {
    Nrf24 radio;
    radio.init(13, 12, 14, 15, 2, 1000000);
    const uint8_t rxAddr[5]  = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE};
    const uint8_t txAddr1[5] = {0x11, 0x22, 0x33, 0x44, 0x55};
    const uint8_t txAddr2[5] = {0x99, 0x88, 0x77, 0x66, 0x55};
    const uint8_t payload[4] = {0xDE, 0xAD, 0xBE, 0xEF};

    radio.begin(rxAddr);
    EXPECT_FALSE(radio.isTxActive(23, txAddr1));

    // First transmit writes TX_ADDR and RX_ADDR_P0, flushes RX
    radio.transmit(23, txAddr1, payload, sizeof(payload), true);
    EXPECT_TRUE(radio.isTxActive(23, txAddr1));
    EXPECT_FALSE(radio.isTxActive(24, txAddr1)); // Wrong channel
    EXPECT_FALSE(radio.isTxActive(23, txAddr2)); // Wrong address
    EXPECT_EQ(1, getMockGpio().levels[2]);       // CE high
    EXPECT_EQ(0, std::memcmp(txAddr1, getMockChip().txAddr, 5));
    EXPECT_EQ(0, std::memcmp(txAddr1, getMockChip().rxAddrP0, 5));
    EXPECT_EQ(1u, getMockChip().txFifo.size());
    EXPECT_EQ(2, getMockChip().flushRxCount); // 1 in begin(), 1 in transmit()

    // Second transmit to same address with flushRxBefore = false skips address rewrite & RX flush
    getMockChip().transfers.clear();
    radio.transmit(23, txAddr1, payload, sizeof(payload), false);
    EXPECT_EQ(2, getMockChip().flushRxCount);
    // Only CmdTxPayload should be sent over SPI (mode, channel, and addr are all cached)
    ASSERT_EQ(1u, getMockChip().transfers.size());
    EXPECT_EQ(0xA0, getMockChip().transfers[0].tx[0]);

    // transmitFast writes directly to TX FIFO
    radio.transmitFast(payload, sizeof(payload));
    EXPECT_EQ(3u, getMockChip().txFifo.size());

    // stop() pulls CE low and clears mTxActive
    radio.stop();
    EXPECT_EQ(0, getMockGpio().levels[2]);
    EXPECT_FALSE(radio.isTxActive(23, txAddr1));
}

TEST_F(Nrf24Test, ListenRxPayloadLengthAndOversizedClamping) {
    Nrf24 radio;
    radio.init(13, 12, 14, 15, 2, 1000000);
    const uint8_t rxAddr[5] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE};
    radio.begin(rxAddr);

    radio.listen(40);
    EXPECT_EQ(1, getMockGpio().levels[2]);     // CE high
    EXPECT_EQ(0x0F, getMockChip().regs[0x00]); // PRIM_RX set
    EXPECT_EQ(0x02, getMockChip().regs[0x02]); // Only Pipe 1 enabled in RX mode

    // Calling listen again on same channel keeps PRIM_RX cached
    getMockChip().transfers.clear();
    radio.listen(40);
    EXPECT_EQ(0u, getMockChip().transfers.size());

    // Empty RX FIFO (status pipe bits == 0x07)
    EXPECT_EQ(0u, radio.payloadLength());

    // Valid packet in RX FIFO
    getMockChip().rxFifo.push_back({0x10, 0x20, 0x30});
    EXPECT_EQ(3u, radio.payloadLength());

    uint8_t rxBuf[32] = {0};
    radio.read(rxBuf, 3);
    EXPECT_EQ(0x10, rxBuf[0]);
    EXPECT_EQ(0x20, rxBuf[1]);
    EXPECT_EQ(0x30, rxBuf[2]);

    // Invalid payload length == 0 while pipe != 7 -> triggers flushRx()
    int flushesBefore = getMockChip().flushRxCount;
    getMockChip().rxFifo.push_back({});
    EXPECT_EQ(0u, radio.payloadLength());
    EXPECT_EQ(flushesBefore + 1, getMockChip().flushRxCount);
    // Invalid payload length > 32 (corrupted SPI byte) -> triggers flushRx()
    getMockChip().rxFifo.push_back(std::vector<uint8_t>(33, 0xAA));
    EXPECT_EQ(0u, radio.payloadLength());
    EXPECT_EQ(flushesBefore + 2, getMockChip().flushRxCount);
    // Buffer overflow protection in cmd(): len > MaxPayload (32) must be clamped to 32
    uint8_t hugeBuf[64] = {0};
    getMockChip().transfers.clear();
    radio.transmitFast(hugeBuf, 64);
    ASSERT_EQ(1u, getMockChip().transfers.size());
    EXPECT_EQ(33u, getMockChip().transfers[0].tx.size()); // 1 cmd byte + 32 clamped payload bytes
}
TEST_F(Nrf24Test, IrqsRetransmitsCarrierDetectAndFlushes) {
    Nrf24 radio;
    radio.init(13, 12, 14, 15, 2, 1000000);
    // clearIrq returns masked flags and clears them
    getMockChip().regs[0x07] = 0x7E; // RX_DR | TX_DS | MAX_RT | pipe 7
    uint8_t irq              = radio.clearIrq();
    EXPECT_EQ(0x70, irq);
    EXPECT_EQ(0x00, getMockChip().regs[0x07] & 0x70);
    // getRetransmits masks lower 4 bits of OBSERVE_TX
    getMockChip().regs[0x08] = 0xF7;
    EXPECT_EQ(0x07, radio.getRetransmits());
    // carrierDetect checks bit 0 of RegCd (0x09)
    getMockChip().regs[0x09] = 0x00;
    EXPECT_FALSE(radio.carrierDetect());
    getMockChip().regs[0x09] = 0x01;
    EXPECT_TRUE(radio.carrierDetect());
    // Explicit flushTx / flushRx
    int txFlushes = getMockChip().flushTxCount;
    int rxFlushes = getMockChip().flushRxCount;
    radio.flushTx();
    radio.flushRx();
    EXPECT_EQ(txFlushes + 1, getMockChip().flushTxCount);
    EXPECT_EQ(rxFlushes + 1, getMockChip().flushRxCount);
}

// -----------------------------------------------------------------------------
// Firmware Update Blocking API & Race Condition Tests
// -----------------------------------------------------------------------------
TEST_F(Nrf24Test, BlockingTransmitSuccessTimeoutAndRaceConditions) {
    Nrf24 radio;
    radio.init(13, 12, 14, 15, 2, 1000000);
    const uint8_t addr[5]    = {0x01, 0x02, 0x03, 0x04, 0x05};
    const uint8_t payload[2] = {0xAA, 0x55};

    // 1. transmitFastBlocking fails immediately if TX is not active
    EXPECT_FALSE(radio.transmitFastBlocking(payload, 2));

    // 2. Normal success with keepCeHigh = true (polls once, then succeeds)
    // Nach dem 1. Poll in waitForTxComplete (wenn mock_micros == 50) setzen wir TX_DS im Status-Register:
    mock_micros                       = 0;
    getMockChip().onBeforeSpiTransfer = +[]() {
        if (mock_micros >= 50) {
            getMockChip().regs[0x07] = Nrf24::IrqTxDs;
        }
    };
    EXPECT_TRUE(radio.transmitBlocking(10, addr, payload, 2, 5000, true, true));
    EXPECT_EQ(1, getMockGpio().levels[2]); // CE kept high
    EXPECT_EQ(50u, mock_micros);           // 1x delayMicroseconds(50) executed
    getMockChip().onBeforeSpiTransfer = nullptr;

    // 3. Race Condition Test:
    // IRQ fires AFTER the while-loop exits (due to timeout) and right at the final status |= readReg(RegStatus) check!
    mock_micros                       = 0;
    getMockChip().regs[0x07]          = 0x0E;
    getMockChip().onBeforeSpiTransfer = +[]() {
        // Während des Polls in der while-Schleife: Zeit über 1000us springen lassen, Status noch 0x0E
        // Beim allerletzten readReg(RegStatus) nach der while-Schleife: Zeit ist >= 4550us -> jetzt TX_DS setzen!
        if (mock_micros >= 4550) {
            getMockChip().regs[0x07] = Nrf24::IrqTxDs;
        }
        mock_micros += 1500;
    };
    EXPECT_TRUE(radio.transmitFastBlocking(payload, 2, 1000, false));
    EXPECT_EQ(0, getMockGpio().levels[2]); // keepCeHigh = false stopped radio
    getMockChip().onBeforeSpiTransfer = nullptr;

    // 4. MAX_RT failure stops radio and flushes TX FIFO
    // transmitBlocking flushes TX once before transmitting and once on MAX_RT failure (+2 total)
    int txFlushesBefore          = getMockChip().flushTxCount;
    getMockChip().statusSequence = {
        0x0E,
        0x0E,
        0x0E,
        0x0E,
        0x0E,
        0x0E,            // 6 setup SPI transfers (addr & channel are cached now)
        Nrf24::IrqMaxRt, // 1st poll in while-loop
        Nrf24::IrqMaxRt  // post-loop readReg(RegStatus)
    };
    EXPECT_FALSE(radio.transmitBlocking(10, addr, payload, 2, 5000, true, true));
    EXPECT_EQ(0, getMockGpio().levels[2]); // Stopped despite keepCeHigh = true
    EXPECT_EQ(txFlushesBefore + 2, getMockChip().flushTxCount);

    // 5. True timeout (neither TX_DS nor MAX_RT ever arrives)
    mock_micros                     = 0;
    getMockChip().useStatusOverride = true;
    getMockChip().statusOverride    = 0x0E;
    EXPECT_FALSE(radio.transmitBlocking(10, addr, payload, 2, 2500));
    EXPECT_EQ(2500u, mock_micros); // 50 iterations * 50us = 2500us
    getMockChip().useStatusOverride = false;

    // 6. recoverAfterFirmware resets state cleanly
    radio.setRetries(1, 2);
    radio.recoverAfterFirmware();
    EXPECT_EQ(0, getMockGpio().levels[2]);
    EXPECT_EQ(0x3F, getMockChip().regs[0x04]); // DefaultRetries = 15, RetryDelay = 3
}

TEST_F(Nrf24Test, SpiBusSharingPinRoutingWithRealSpiPatcher) {
    // Verify real SpiPatcher switches GPIO matrix pins when switching between Nrf24 and another device
    struct DummySpiDevice : public SpiPatcherHandle {
            int patched   = 0;
            int unpatched = 0;
            void patch() override { patched++; }
            void unpatch() override { unpatched++; }
    };
    Nrf24 radio;
    radio.init(13, 12, 14, 15, 2, 1000000);
    DummySpiDevice otherDevice;
    auto* patcher = SpiPatcher::getInstance(SPI2_HOST);
    patcher->request(&otherDevice);
    patcher->release();
    EXPECT_EQ(1, otherDevice.patched);
    getMockGpio().history.clear();
    radio.flushTx(); // Triggers patcher->request(this) -> unpatches otherDevice, patches Nrf24
    EXPECT_EQ(1, otherDevice.unpatched);
    ASSERT_GE(getMockGpio().history.size(), 3u);
    EXPECT_EQ(GpioCall::CONNECT_OUT, getMockGpio().history[0].type);
    EXPECT_EQ(13, getMockGpio().history[0].pin);
    // Destructor of Nrf24 calls patcher->detach(this), which must call unpatch() on Nrf24
    getMockGpio().history.clear();
}