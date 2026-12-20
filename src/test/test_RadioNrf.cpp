//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>

#include <atomic>
#include <cstdint>
#include <cstring>
#include <thread>
#include <vector>

#include "hm/hmDefines.h"

// Expose private members of NrfRadio for white-box unit testing without altering production headers
#define private public
#include "hm/NrfRadio.hpp"
#include "hm/NrfRadio.cpp"
#undef private

namespace {

class TestNrfRadio : public NrfRadio {
    public:
        using NrfRadio::NrfRadio;

        void runInnerLoop() { innerLoop(); }

        bool callCheckIvSerial(const uint8_t buf[], Inverter* iv) { return checkIvSerial(buf, iv); }
};

// Real Inverter, constructed in place (HeuristicInverter keeps a reference to its Inverter, so it must not be
// copied or returned by value). The serial selects the generation: HM/MI enable the TX channel heuristics.
class TestInverter : public Inverter {
    public:
        TestInverter(uint8_t index, uint64_t radioId, AhoyLib::Generation gen = AhoyLib::Generation::HM)
            : Inverter(makeSerial(gen)) {
            setIndex(index);
            info.radioId.u64 = radioId;
        }

    private:
        static AhoyLib::HmSerial makeSerial(AhoyLib::Generation gen) {
            AhoyLib::HmSerial serial {};
            serial.u64 = (gen == AhoyLib::Generation::MI) ? 0x104182001234ULL : 0x114182001234ULL;
            return serial;
        }
};

// Radio attached to an Inverter to observe what Inverter::send() hands to its radio.
// It reports CMT so that HeuristicInverter never treats it as an NrfRadio.
class SpyRadio : public Radio {
    public:
        struct Sent {
                Inverter* iv;
                HmPacketId pid;
        };

        Type getRadioType() const override { return Type::CMT; }
        bool isSupported(Generation) const override { return true; }
        uint32_t loop(void) override { return 0u; }
        String describeRxChannel(uint8_t, int8_t) override { return String(); }
        void send(Inverter* iv, const HmPacketId pid, const PacketArgs&) override { sent.push_back({iv, pid}); }
#if defined(ENABLE_IV_FIRMWARE_UPDATE)
        bool sendFirmware(Inverter*, uint8_t, const uint8_t*, uint8_t) override { return false; }
#endif

        std::vector<Sent> sent;
};

class NrfRadioTest : public ::testing::Test {
    protected:
        void SetUp() override {
            mock_millis  = 1000u;
            mock_micros  = 100000u;
            ESP.chipId   = 0x01234567u;
            ESP.efuseMac = 0x01234567ULL;
            getMockChip().reset();
            getMockGpio().reset();
            getMockTask().reset();

            gpio_set_level(static_cast<gpio_num_t>(16), 1u);

            // Inverter::multiFrame is static and uses ms-timers of the global Scheduler
            Timer.setup();
            Inverter::multiFrame.active = false;
        }
};

TEST_F(NrfRadioTest, ConstructorCalculatesByteSwappedRadioIdAndSetsType) {
    ESP.chipId   = 0x01234567u;
    ESP.efuseMac = 0x01234567ULL;

    TestNrfRadio radio;

    EXPECT_EQ(radio.getRadioType(), Radio::Type::NRF);
    EXPECT_EQ(radio.loop(), 0u);
    EXPECT_EQ(radio.taskHandle, nullptr);
    EXPECT_EQ(radio.irqPin, -1);
    EXPECT_FALSE(radio.nrfIsInRxMode);

    // dtuSn = 0x81234567 -> byte-swapped 32-bit = 0x67452381 -> (<< 8) | 0x01
    EXPECT_EQ(radio.getDTUSn(), 0x81234567u);
    EXPECT_EQ(radio.dtuRadioId, 0x0000006745238101ULL);
}

TEST_F(NrfRadioTest, GenerationSupportAndChannelFormatting) {
    TestNrfRadio radio;

    EXPECT_TRUE(radio.isSupported(AhoyLib::Generation::HM));
    EXPECT_TRUE(radio.isSupported(AhoyLib::Generation::MI));
    EXPECT_FALSE(radio.isSupported(AhoyLib::Generation::HMS));
    EXPECT_FALSE(radio.isSupported(AhoyLib::Generation::HMT));

    EXPECT_EQ(radio.describeRxChannel(3u, -63), String("CH 03"));
    EXPECT_EQ(radio.describeRxChannel(75u, -65), String("CH 75"));
}

TEST_F(NrfRadioTest, SetupInitializesSpiHardwareCreatesTaskAndDestructorCleansUp) {
    {
        TestNrfRadio radio;
        radio.setup(23u, 19u, 18u, 5u, 17u, 16u);

        EXPECT_EQ(radio.irqPin, 16);
        EXPECT_NE(radio.taskHandle, nullptr);
        EXPECT_EQ(getMockTask().createCalls, 1u);
        EXPECT_EQ(getMockChip().addDeviceCount, 1);

        // Calling setup a second time must not re-initialize SPI device
        radio.setup(23u, 19u, 18u, 5u, 17u, 16u);
        EXPECT_EQ(getMockChip().addDeviceCount, 1);
    }

    // Destructor must delete the created FreeRTOS task
    EXPECT_EQ(getMockTask().deleteCalls, 1u);
}

TEST_F(NrfRadioTest, DataRateAndVariantReflectChipRegisters) {
    TestNrfRadio radio;
    radio.setup(23u, 19u, 18u, 5u, 17u, 16u);

    // Simulate disconnected chip (SETUP_AW = 0x00 -> invalid address width)
    getMockChip().regs[0x03] = 0x00u;
    EXPECT_FALSE(radio.isChipConnected());
    EXPECT_EQ(radio.getDataRate(), 3u);
    EXPECT_FALSE(radio.isPVariant());

    // Simulate connected nRF24L01+ (SETUP_AW = 0x03, RF_SETUP = 0x26 -> 250kbps -> rate 2)
    getMockChip().regs[0x03] = 0x03u;
    getMockChip().regs[0x06] = 0x26u;
    EXPECT_TRUE(radio.isChipConnected());
    EXPECT_EQ(radio.getDataRate(), 2u);
    EXPECT_TRUE(radio.isPVariant());

    // Simulate 1Mbps (RF_SETUP = 0x06 -> rate 0) -> not P-variant
    getMockChip().regs[0x06] = 0x06u;
    EXPECT_EQ(radio.getDataRate(), 0u);
    EXPECT_FALSE(radio.isPVariant());
}

TEST_F(NrfRadioTest, HandleIntrHandlesNullAndActiveTaskHandle) {
    TestNrfRadio radio;

    // Without taskHandle, only base IRQ status is updated
    radio.taskHandle = nullptr;
    radio.handleIntr();
    EXPECT_EQ(radio.getIrqStatus(), Radio::IrqStatus::Ok);
    EXPECT_EQ(getMockTask().notifyFromIsrCalls, 0u);

    // With active taskHandle, ISR notification is triggered (woken == pdFALSE and pdTRUE)
    radio.taskHandle                          = reinterpret_cast<TaskHandle_t>(0x1234u);
    getMockTask().nextHigherPriorityTaskWoken = pdFALSE;
    radio.handleIntr();
    EXPECT_EQ(getMockTask().notifyFromIsrCalls, 1u);

    getMockTask().nextHigherPriorityTaskWoken = pdTRUE;
    radio.handleIntr();
    EXPECT_EQ(getMockTask().notifyFromIsrCalls, 2u);

    // Clear handle before destructor runs to avoid deleting dummy pointer
    radio.taskHandle = nullptr;
}

TEST_F(NrfRadioTest, CheckIvSerialMatchesBytesOneThroughFour) {
    TestNrfRadio radio;
    TestInverter iv(0u, 0x000000AABBCCDDEEULL);

    uint8_t matchingBuf[8] = {
        0x95u, iv.info.radioId.b[1], iv.info.radioId.b[2], iv.info.radioId.b[3], iv.info.radioId.b[4], 0u, 0u, 0u};
    EXPECT_TRUE(radio.callCheckIvSerial(matchingBuf, &iv));

    for (uint8_t idx = 1u; idx < 5u; ++idx) {
        uint8_t mismatchBuf[8];
        std::memcpy(mismatchBuf, matchingBuf, sizeof(matchingBuf));
        mismatchBuf[idx] ^= 0xFFu;
        EXPECT_FALSE(radio.callCheckIvSerial(mismatchBuf, &iv));
    }
}

TEST_F(NrfRadioTest, SendConfiguresRetriesTracksCountersAndLogsDebugModes) {
    TestNrfRadio radio;
    radio.setup(23u, 19u, 18u, 5u, 17u, 16u);
    TestInverter iv(1u, 0x0000001122334455ULL);
    iv.setPowerLevel(2u);
    radio.setRetriesNext(7u);

    HmPacket::StatusCommandArgs defaultArgs {};

    // Standard command increments mDtuTxCnt and configures SETUP_RETR (reg 0x04) to 7 retries
    radio.send(&iv, HmPacketId::StatusAndCommand, defaultArgs);
    EXPECT_EQ(iv.mDtuTxCnt, 1u);
    EXPECT_EQ(radio.lastIv, &iv);
    EXPECT_FALSE(radio.nrfIsInRxMode);
    EXPECT_EQ(getMockChip().regs[0x04] & 0x0Fu, 7u);

    // Follow-up fast transmit on same channel/address keeps TX active without stopping
    const size_t txCountBeforeFast = getMockChip().txFifo.size();
    radio.send(&iv, HmPacketId::StatusAndCommand, defaultArgs);
    EXPECT_EQ(iv.mDtuTxCnt, 2u);
    EXPECT_GT(getMockChip().txFifo.size(), txCountBeforeFast);

    // IvRssi must NOT increment mDtuTxCnt
    iv.heuristics.txRfChId = 1u; // Force new channel so stop() + transmit() path runs
    radio.send(&iv, HmPacketId::IvRssi, defaultArgs);
    EXPECT_EQ(iv.mDtuTxCnt, 2u);

    // WriteGridProfile forces 15 retries
    HmPacket::WriteMultiFrameArgs gridProfileArgs {};
    iv.heuristics.txRfChId = 2u;
    radio.send(&iv, HmPacketId::WriteGridProfile, gridProfileArgs);
    EXPECT_EQ(iv.mDtuTxCnt, 3u);
    EXPECT_EQ(getMockChip().regs[0x04] & 0x0Fu, 15u);

    // Retransmit subcommand (>= ALL_FRAMES) skips setRetries (keeps previous 15 retries)
    iv.heuristics.txRfChId = 3u;
    HmPacket::StatusCommandArgs retransmitArgs {};
    retransmitArgs.sub = ALL_FRAMES | 0x01u;
    radio.send(&iv, HmPacketId::StatusAndCommand, retransmitArgs);
    EXPECT_EQ(iv.mDtuTxCnt, 4u);
    EXPECT_EQ(getMockChip().regs[0x04] & 0x0Fu, 15u);

    // Exercise debug logging branches (compact trace, private trace, full trace)
    radio.setDebugOptions(true, true, false);
    radio.send(&iv, HmPacketId::StatusAndCommand, defaultArgs);

    radio.setDebugOptions(true, true, true);
    radio.send(&iv, HmPacketId::StatusAndCommand, defaultArgs);

    radio.setDebugOptions(true, false, true);
    radio.send(&iv, HmPacketId::StatusAndCommand, defaultArgs);
}

TEST_F(NrfRadioTest, InnerLoopReturnsEarlyWhenIdleOrLastIvIsNull) {
    TestNrfRadio radio;

    // Idle state: no IRQ and not in RX mode
    radio.runInnerLoop();
    EXPECT_FALSE(radio.nrfIsInRxMode);

    // IRQ received while lastIv == nullptr must exit safely without dereferencing null
    radio.handleIntr();
    radio.runInnerLoop();
    EXPECT_FALSE(radio.nrfIsInRxMode);
}

TEST_F(NrfRadioTest, InnerLoopRecoversMissedLevelTriggeredIrq) {
    TestNrfRadio radio;
    radio.setup(23u, 19u, 18u, 5u, 17u, 16u);
    TestInverter iv(0u, 0x0000001122334455ULL);
    radio.lastIv = &iv;

    // Simulate active-low IRQ pin held low without handleIntr() having been called
    gpio_set_level(static_cast<gpio_num_t>(16), 0u);
    getMockChip().regs[0x07] = Nrf24::IrqTxDs;

    radio.runInnerLoop();

    // TX_DS transitions radio into RX mode and increments inverter ACK counter
    EXPECT_TRUE(radio.nrfIsInRxMode);
    EXPECT_EQ(iv.mAckCount, 1u);
}

TEST_F(NrfRadioTest, InnerLoopTxIrqTransitionsToRxWithCorrectGenerationOffset) {
    TestNrfRadio radio;
    radio.setup(23u, 19u, 18u, 5u, 17u, 16u);
    TestInverter hmIv(0u, 0x0000001122334455ULL, AhoyLib::Generation::HM);
    radio.lastIv = &hmIv;

    // HM generation uses RX channel offset 3
    getMockChip().regs[0x07] = Nrf24::IrqTxDs;
    radio.handleIntr();
    radio.runInnerLoop();

    EXPECT_TRUE(radio.nrfIsInRxMode);
    EXPECT_EQ(radio.rxOffset, 3u);
    EXPECT_EQ(radio.rxChannelIndex, 3u);
    EXPECT_EQ(hmIv.mAckCount, 1u);

    // Unexpected TX IRQ while already in RX mode is ignored without changing state
    getMockChip().regs[0x07] = Nrf24::IrqMaxRt;
    radio.handleIntr();
    radio.runInnerLoop();
    EXPECT_TRUE(radio.nrfIsInRxMode);
    EXPECT_EQ(hmIv.mAckCount, 1u);

    // MI generation uses RX channel offset 2 and handles MAX_RT without incrementing mAckCount
    TestNrfRadio miRadio;
    miRadio.setup(23u, 19u, 18u, 5u, 17u, 16u);
    TestInverter miIv(1u, 0x0000005544332211ULL, AhoyLib::Generation::MI);
    miRadio.lastIv           = &miIv;
    getMockChip().regs[0x07] = Nrf24::IrqMaxRt;
    miRadio.handleIntr();
    miRadio.runInnerLoop();

    EXPECT_TRUE(miRadio.nrfIsInRxMode);
    EXPECT_EQ(miRadio.rxOffset, 2u);
    EXPECT_EQ(miRadio.rxChannelIndex, 2u);
    EXPECT_EQ(miIv.mAckCount, 0u);
}

TEST_F(NrfRadioTest, InnerLoopHandlesMultiFrameContinuationAndExpiration) {
    constexpr uint32_t MultiFrameTimeoutMs = 3000u;

    TestNrfRadio radio;
    radio.setup(23u, 19u, 18u, 5u, 17u, 16u);
    TestInverter iv(0u, 0x0000001122334455ULL);
    auto spy = std::make_shared<SpyRadio>();
    iv.setRadio(spy);

    // Real multi-frame state: active with a pending (not yet elapsed) scheduler timeout
    uint8_t payload[1] = {0u};
    iv.multiFrame.start(payload, sizeof(payload), HmPacketId::StatusAndCommand, MultiFrameTimeoutMs);

    HmPacket::StatusCommandArgs args {};
    radio.send(&iv, HmPacketId::StatusAndCommand, args);
    // Active, non-elapsed multiFrame triggers next iv->send() and stays out of RX mode
    getMockChip().regs[0x07] = Nrf24::IrqTxDs;
    radio.handleIntr();
    radio.runInnerLoop();
    EXPECT_FALSE(radio.nrfIsInRxMode);
    ASSERT_EQ(spy->sent.size(), 1u);
    EXPECT_EQ(spy->sent.front().iv, &iv);
    EXPECT_EQ(spy->sent.front().pid, HmPacketId::StatusAndCommand);

    // Once the multiFrame timeout elapses, radio clears active flag and enters RX mode
    mock_millis += MultiFrameTimeoutMs + 1u;
    Timer.loop();
    getMockChip().regs[0x07] = Nrf24::IrqTxDs;
    radio.handleIntr();
    radio.runInnerLoop();
    EXPECT_FALSE(iv.multiFrame.active);
    EXPECT_TRUE(radio.nrfIsInRxMode);
    EXPECT_EQ(spy->sent.size(), 1u); // no further frame after expiration
}

TEST_F(NrfRadioTest, InnerLoopSwitchesRxChannelsOnTimeoutForNormalAndVersionRequests) {
    TestNrfRadio radio;
    radio.setup(23u, 19u, 18u, 5u, 17u, 16u);
    TestInverter iv(0u, 0x0000001122334455ULL);
    HmPacket::StatusCommandArgs args {};
    // Normal request pendulates between rxChannelIndex and (rxChannelIndex + 4) % 5
    radio.send(&iv, HmPacketId::StatusAndCommand, args);
    getMockChip().regs[0x07] = Nrf24::IrqTxDs;
    radio.handleIntr();
    radio.runInnerLoop();
    ASSERT_EQ(radio.rxChannelIndex, 3u);
    // Before timeout elapses, channel remains unchanged
    radio.runInnerLoop();
    EXPECT_EQ(radio.tempRxChannelIndex, 3u);
    // Advance past innerLoopTimeout -> first pendular step: (3 + 4) % 5 = 2
    mock_millis += radio.innerLoopTimeout + 1u;
    radio.runInnerLoop();
    EXPECT_TRUE(radio.rxPendular);
    EXPECT_EQ(radio.tempRxChannelIndex, 2u);
    EXPECT_FALSE(radio.isRxInit);
    // Second pendular step: (3 + 0) % 5 = 3
    mock_millis += radio.innerLoopTimeout + 1u;
    radio.runInnerLoop();
    EXPECT_FALSE(radio.rxPendular);
    EXPECT_EQ(radio.tempRxChannelIndex, 3u);
    // GetIvRFVersion steps sequentially (+1 % 5) across all channels
    iv.heuristics.txRfChId = 1u;
    radio.send(&iv, HmPacketId::GetIvRFVersion, args);
    getMockChip().regs[0x07] = Nrf24::IrqTxDs;
    radio.handleIntr();
    radio.runInnerLoop();
    ASSERT_EQ(radio.tempRxChannelIndex, 4u);
    mock_millis += radio.innerLoopTimeout + 1u;
    radio.runInnerLoop();
    EXPECT_EQ(radio.tempRxChannelIndex, 0u);
}

TEST_F(NrfRadioTest, InnerLoopRxProcessesFramesFiltersForeignInvertersAndFiresLastFrameCallback) {
    TestNrfRadio radio;
    radio.setup(23u, 19u, 18u, 5u, 17u, 16u);
    TestInverter iv(0u, 0x000000AABBCCDDEEULL);
    HmPacket::StatusCommandArgs args {};
    uint8_t callbackFrame  = 0u;
    uint32_t callbackCount = 0u;
    radio.setLastFrameCallback([&](uint8_t frameNum) {
        callbackFrame = frameNum;
        ++callbackCount;
    });
    // Enter RX mode
    radio.send(&iv, HmPacketId::StatusAndCommand, args);
    getMockChip().regs[0x07] = Nrf24::IrqTxDs;
    radio.handleIntr();
    radio.runInnerLoop();
    ASSERT_TRUE(radio.nrfIsInRxMode);
    // FIFO batch 1: Zero-byte packet (ignored) + Foreign inverter packet (ignored) + Fragment 1
    std::vector<uint8_t> zeroPkt(16u, 0x00u);
    std::vector<uint8_t> foreignPkt(16u, 0x00u);
    foreignPkt[0] = 0x95u;
    foreignPkt[1] = 0x99u;
    std::vector<uint8_t> frag1(16u, 0x00u);
    frag1[0] = static_cast<uint8_t>(HmPacketId::StatusAndCommand) + ALL_FRAMES; // 0x95
    frag1[1] = iv.info.radioId.b[1];
    frag1[2] = iv.info.radioId.b[2];
    frag1[3] = iv.info.radioId.b[3];
    frag1[4] = iv.info.radioId.b[4];
    frag1[9] = 0x01u; // <= ALL_FRAMES -> intermediate fragment
    getMockChip().rxFifo.push_back(zeroPkt);
    getMockChip().rxFifo.push_back(foreignPkt);
    getMockChip().rxFifo.push_back(frag1);
    getMockChip().regs[0x09] = 0x01u; // RPD (carrier detect) = 1 -> RSSI -63
    getMockChip().regs[0x07] = Nrf24::IrqRxDr;
    mock_millis += 12u;
    radio.handleIntr();
    radio.runInnerLoop();
    // Still in RX mode; first fragment queued with RSSI -63; isRxInit toggled to false
    EXPECT_TRUE(radio.nrfIsInRxMode);
    EXPECT_FALSE(radio.isRxInit);
    EXPECT_EQ(callbackCount, 0u);
    EXPECT_EQ(iv.getFragmentCnt(), 1u);
    std::queue<packet_t> rxBatch1 = radio.takeReceivedFrames();
    ASSERT_EQ(rxBatch1.size(), 1u);
    EXPECT_EQ(rxBatch1.front().rssi, -63);
    EXPECT_EQ(rxBatch1.front().millis, 12u);
    // Second intermediate fragment updates rxChannelIndex = tempRxChannelIndex
    getMockChip().rxFifo.push_back(frag1);
    getMockChip().regs[0x07] = Nrf24::IrqRxDr;
    radio.handleIntr();
    radio.runInnerLoop();
    EXPECT_EQ(radio.rxChannelIndex, radio.tempRxChannelIndex);
    (void)radio.takeReceivedFrames();
    // Final fragment (frame 0x82 > ALL_FRAMES) -> stops RX and fires LastFrameCallback(2)
    std::vector<uint8_t> fragLast = frag1;
    fragLast[9]                   = ALL_FRAMES | 0x02u;
    getMockChip().rxFifo.push_back(fragLast);
    getMockChip().regs[0x09] = 0x00u; // RPD = 0 -> RSSI -65
    getMockChip().regs[0x07] = Nrf24::IrqRxDr;
    radio.handleIntr();
    radio.runInnerLoop();
    EXPECT_FALSE(radio.nrfIsInRxMode);
    EXPECT_EQ(callbackCount, 1u);
    EXPECT_EQ(callbackFrame, static_cast<uint8_t>(ALL_FRAMES));
    std::queue<packet_t> rxBatch2 = radio.takeReceivedFrames();
    ASSERT_EQ(rxBatch2.size(), 1u);
    EXPECT_EQ(rxBatch2.front().rssi, -65);
}

TEST_F(NrfRadioTest, InnerLoopRxStopsImmediatelyForSingleFragmentMissingRequest) {
    TestNrfRadio radio;
    radio.setup(23u, 19u, 18u, 5u, 17u, 16u);
    TestInverter iv(0u, 0x000000AABBCCDDEEULL);
    iv.registerSingleFragmentMissingRequest();
    HmPacket::StatusCommandArgs args {};
    radio.send(&iv, HmPacketId::StatusAndCommand, args);
    getMockChip().regs[0x07] = Nrf24::IrqTxDs;
    radio.handleIntr();
    radio.runInnerLoop();
    ASSERT_TRUE(radio.nrfIsInRxMode);
    // Even when byte[9] <= ALL_FRAMES, single-fragment missing request ends RX immediately
    std::vector<uint8_t> singleFrag(16u, 0x00u);
    singleFrag[0] = static_cast<uint8_t>(HmPacketId::StatusAndCommand) + ALL_FRAMES;
    singleFrag[1] = iv.info.radioId.b[1];
    singleFrag[2] = iv.info.radioId.b[2];
    singleFrag[3] = iv.info.radioId.b[3];
    singleFrag[4] = iv.info.radioId.b[4];
    singleFrag[9] = 0x01u;
    getMockChip().rxFifo.push_back(singleFrag);
    getMockChip().regs[0x07] = Nrf24::IrqRxDr;
    radio.handleIntr();
    radio.runInnerLoop();
    EXPECT_FALSE(radio.nrfIsInRxMode);
}

TEST_F(NrfRadioTest, ConcurrentIrqAndInnerLoopRemainsRaceFree) {
    TestNrfRadio radio;
    radio.setup(23u, 19u, 18u, 5u, 17u, 16u);
    TestInverter iv(0u, 0x0000001122334455ULL);
    radio.lastIv = &iv;

    std::atomic<bool> stop {false};
    std::thread isrThread([&]() {
        while (!stop.load(std::memory_order_acquire)) {
            radio.handleIntr();
            std::this_thread::yield();
        }
    });

    std::thread workerThread([&]() {
        for (uint32_t i = 0u; i < 200u; ++i) {
            radio.runInnerLoop();
            auto frames = radio.takeReceivedFrames();
            (void)frames;
        }
    });

    workerThread.join();
    stop.store(true, std::memory_order_release);
    isrThread.join();
    EXPECT_EQ(radio.getIrqStatus(), Radio::IrqStatus::Ok);
}

} // namespace