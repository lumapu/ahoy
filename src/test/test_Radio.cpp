//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>

#include <atomic>
#include <cstdint>
#include <cstring>
#include <thread>
#include <vector>

#include "hm/Radio.hpp"
#include "hm/Radio.cpp"

namespace {

void setMockChipId(uint32_t id) {
    ESP.chipId = id;
    ESP.efuseMac = static_cast<uint64_t>(id);
}

// Concrete test implementation exposing protected members and fulfilling pure virtuals
class TestRadio : public Radio {
    public:
        TestRadio() : Radio() {}

        Type getRadioType() const override {
            return Type::NRF;
        }

        bool isSupported(Generation generation) const override {
            (void)generation;
            return true;
        }

        uint32_t loop(void) override {
            return 0u;
        }

        String describeRxChannel(uint8_t ch, int8_t rssi) override {
            (void)ch;
            (void)rssi;
            return String();
        }

        void send(Inverter *iv, const HmPacketId pid, const PacketArgs& args) override {
            (void)iv;
            (void)pid;
            (void)args;
        }

        #if defined(ENABLE_IV_FIRMWARE_UPDATE)
        bool sendFirmware(Inverter *iv, uint8_t packetId, const uint8_t *payload, uint8_t len) override {
            (void)iv;
            (void)packetId;
            (void)payload;
            (void)len;
            return false;
        }
        #endif

        // Expose protected methods and members for white-box verification
        void exposePushReceivedFrame(const packet_t& packet) {
            pushReceivedFrame(packet);
        }

        uint32_t exposeGenerateDtuSn() {
            return generateDtuSn();
        }

        bool isLoopCallPrevented() const {
            return preventLoopCall;
        }

        Component::Type getComponentType() const {
            return type;
        }

        bool getSerialDebug() const {
            return serialDebug;
        }

        bool getPrivacyMode() const {
            return privacyMode;
        }

        bool getPrintWholeTrace() const {
            return printWholeTrace;
        }

        bool getIrqRcvd() const {
            return irqRcvd.load();
        }

        uint8_t getTxRetriesNext() const {
            return txRetriesNext;
        }

        Inverter* getMultiFrameInverter() const {
            return multiFrameInverter;
        }

        LastFrameCallback getLastFrameCallback() const {
            return lastFrameCallback;
        }
};

packet_t makeTestPacket(uint8_t marker, uint8_t len = 4u) {
    packet_t pkt{};
    pkt.len = len;
    pkt.ch = marker;
    std::memset(pkt.packet, 0, sizeof(pkt.packet));
    pkt.packet[0] = marker;
    return pkt;
}

class RadioTest : public ::testing::Test {
    protected:
        void SetUp() override {
            mock_millis = 0u;
            mock_micros = 0u;
            setMockChipId(0x01234567u);
        }
};

TEST_F(RadioTest, ConstructorInitializesDefaultStateAndPreventsLoopCall) {
    setMockChipId(0x01234567u);
    TestRadio radio;

    EXPECT_EQ(radio.getComponentType(), Component::Type::Radio);
    EXPECT_TRUE(radio.isLoopCallPrevented());

    EXPECT_EQ(radio.getIrqStatus(), Radio::IrqStatus::Unknown);
    EXPECT_FALSE(radio.getSerialDebug());
    EXPECT_TRUE(radio.getPrivacyMode());
    EXPECT_FALSE(radio.getPrintWholeTrace());
    EXPECT_FALSE(radio.getIrqRcvd());
    EXPECT_EQ(radio.getLastFrameCallback(), nullptr);
    EXPECT_EQ(radio.getTxRetriesNext(), 15u);
    EXPECT_EQ(radio.getMultiFrameInverter(), nullptr);

    // Lower 7 nibbles are already <= 9, MSB nibble becomes 0x8
    EXPECT_EQ(radio.getDTUSn(), 0x81234567u);
}

TEST_F(RadioTest, GenerateDtuSnConvertsHexNibblesAboveNineAndMasksTopNibble) {
    TestRadio radio;

    // 0x0 -> 0x80000000
    setMockChipId(0x00000000u);
    EXPECT_EQ(radio.exposeGenerateDtuSn(), 0x80000000u);

    // All nibbles <= 9 remain unchanged; top nibble (0x9) is overwritten by 0x8
    setMockChipId(0x99876543u);
    EXPECT_EQ(radio.exposeGenerateDtuSn(), 0x89876543u);

    // Nibbles > 9 subtract 6: A->4, B->5, C->6, D->7, E->8, F->9
    setMockChipId(0xFABCDEF9u);
    EXPECT_EQ(radio.exposeGenerateDtuSn(), 0x84567899u);

    // All 0xF nibbles convert to 0x9 in lower 7 nibbles, top nibble becomes 0x8
    setMockChipId(0xFFFFFFFFu);
    EXPECT_EQ(radio.exposeGenerateDtuSn(), 0x89999999u);
}

TEST_F(RadioTest, SetLastFrameCallbackStoresAndInvokesLambda) {
    TestRadio radio;
    uint8_t receivedFrame = 0u;
    uint32_t callCount = 0u;

    radio.setLastFrameCallback([&](uint8_t frameNumber) {
        receivedFrame = frameNumber;
        ++callCount;
    });

    ASSERT_NE(radio.getLastFrameCallback(), nullptr);
    radio.getLastFrameCallback()(7u);

    EXPECT_EQ(callCount, 1u);
    EXPECT_EQ(receivedFrame, 7u);

    // Verify resetting callback to nullptr works cleanly
    radio.setLastFrameCallback(nullptr);
    EXPECT_EQ(radio.getLastFrameCallback(), nullptr);
}

TEST_F(RadioTest, SetDebugOptionsUpdatesAllFlags) {
    TestRadio radio;

    radio.setDebugOptions(true, false, true);
    EXPECT_TRUE(radio.getSerialDebug());
    EXPECT_FALSE(radio.getPrivacyMode());
    EXPECT_TRUE(radio.getPrintWholeTrace());

    radio.setDebugOptions(false, true, false);
    EXPECT_FALSE(radio.getSerialDebug());
    EXPECT_TRUE(radio.getPrivacyMode());
    EXPECT_FALSE(radio.getPrintWholeTrace());
}

TEST_F(RadioTest, HandleIntrSetsFlagAndUpdatesIrqStatusToOk) {
    TestRadio radio;

    ASSERT_EQ(radio.getIrqStatus(), Radio::IrqStatus::Unknown);
    ASSERT_FALSE(radio.getIrqRcvd());

    radio.handleIntr();

    EXPECT_TRUE(radio.getIrqRcvd());
    EXPECT_EQ(radio.getIrqStatus(), Radio::IrqStatus::Ok);
}

TEST_F(RadioTest, DefaultVirtualMethodsReturnExpectedSafeValues) {
    TestRadio radio;

    EXPECT_TRUE(radio.switchFrequencyFromBootCh(nullptr, 23u));
    EXPECT_TRUE(radio.switchFrequencyCh(nullptr, 3u, 23u));
    radio.switchChannel(40u, true);
    EXPECT_FALSE(radio.isChipConnected());
    EXPECT_EQ(radio.getDataRate(), 0u);
    radio.setRegion(1u);
    EXPECT_EQ(radio.getFreqRangeMhz(), (std::pair<uint16_t, uint16_t>{0u, 0u}));
    EXPECT_EQ(radio.getChannelRange(), (std::pair<uint8_t, uint8_t>{0u, 0u}));
    radio.setExpectedRxFrames(4u);

    #if defined(ENABLE_IV_FIRMWARE_UPDATE)
    EXPECT_TRUE(radio.firmwareTxReady());
    EXPECT_EQ(radio.firmwareBootChannel(), 0xFFu);
    EXPECT_FALSE(radio.firmwareLastTxAcked());
    EXPECT_FALSE(radio.startFirmwareBootstrapRx());
    radio.endFirmwareUpdate();
    #endif
}

TEST_F(RadioTest, PushAndTakeReceivedFramesPreservesFifoOrderAndClearsQueue) {
    TestRadio radio;

    // Taking from an empty buffer returns an empty queue
    std::queue<packet_t> emptyResult = radio.takeReceivedFrames();
    EXPECT_TRUE(emptyResult.empty());

    radio.exposePushReceivedFrame(makeTestPacket(0x11u, 5u));
    radio.exposePushReceivedFrame(makeTestPacket(0x22u, 10u));
    radio.exposePushReceivedFrame(makeTestPacket(0x33u, 15u));

    std::queue<packet_t> taken = radio.takeReceivedFrames();
    ASSERT_EQ(taken.size(), 3u);

    EXPECT_EQ(taken.front().packet[0], 0x11u);
    EXPECT_EQ(taken.front().len, 5u);
    taken.pop();

    EXPECT_EQ(taken.front().packet[0], 0x22u);
    EXPECT_EQ(taken.front().len, 10u);
    taken.pop();

    EXPECT_EQ(taken.front().packet[0], 0x33u);
    EXPECT_EQ(taken.front().len, 15u);
    taken.pop();

    // Subsequent take must be empty after swap
    EXPECT_TRUE(radio.takeReceivedFrames().empty());
}

TEST_F(RadioTest, ConcurrentPushAndTakeFramesIsThreadSafeWithoutDataLoss) {
    TestRadio radio;

    constexpr uint32_t kNumProducers = 4u;
    constexpr uint32_t kPacketsPerProducer = 250u;
    constexpr uint32_t kTotalExpected = kNumProducers * kPacketsPerProducer;

    std::atomic<uint32_t> producedCount{0u};
    std::atomic<uint32_t> consumedCount{0u};
    std::atomic<bool> producersDone{false};

    std::vector<std::thread> producers;
    producers.reserve(kNumProducers);

    for (uint32_t p = 0u; p < kNumProducers; ++p) {
        producers.emplace_back([&, p]() {
            for (uint32_t i = 0u; i < kPacketsPerProducer; ++i) {
                const uint8_t marker = static_cast<uint8_t>((p * 50u + i) & 0xFFu);
                radio.exposePushReceivedFrame(makeTestPacket(marker, static_cast<uint8_t>(p + 1u)));
                producedCount.fetch_add(1u, std::memory_order_relaxed);
            }
        });
    }

    // Consumer thread continuously drains frames while producers are pushing
    std::thread consumer([&]() {
        while (!producersDone.load(std::memory_order_acquire) ||
               consumedCount.load(std::memory_order_relaxed) < kTotalExpected) {
            std::queue<packet_t> batch = radio.takeReceivedFrames();
            while (!batch.empty()) {
                const packet_t& pkt = batch.front();
                EXPECT_GE(pkt.len, 1u);
                EXPECT_LE(pkt.len, kNumProducers);
                consumedCount.fetch_add(1u, std::memory_order_relaxed);
                batch.pop();
            }
            std::this_thread::yield();
        }
    });

    for (auto& t : producers) {
        t.join();
    }
    producersDone.store(true, std::memory_order_release);
    consumer.join();

    // Drain any residual frames just in case
    std::queue<packet_t> remaining = radio.takeReceivedFrames();
    consumedCount.fetch_add(static_cast<uint32_t>(remaining.size()), std::memory_order_relaxed);

    EXPECT_EQ(producedCount.load(), kTotalExpected);
    EXPECT_EQ(consumedCount.load(), kTotalExpected);
}

} // namespace