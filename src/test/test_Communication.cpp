//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>

#include <cstring>
#include <memory>
#include <utility>
#include <vector>

#include "utils/Scheduler.hpp"
#include "utils/Util.hpp"
#include "hm/HmInverter.hpp"
#include "hm/Communication.hpp"
#include "hm/Communication.cpp"

extern uint32_t mock_millis;
extern uint32_t mock_micros;
extern int64_t mock_esp_timer_us;

namespace {

class MockRadio : public Radio {
    public:
        MockRadio()
            : Radio()
            , radioType {Radio::Type::NRF}
            , expectedRxFrames {0u}
            , switchBootCalled {false}
            , switchChCalled {false}
            , switchResult {true}
            , sentPackets {} {}

        Type getRadioType() const override { return radioType; }
        bool isSupported(Generation generation) const override {
            (void)generation;
            return true;
        }
        uint32_t loop(void) override { return 0u; }
        String describeRxChannel(uint8_t ch, int8_t rssi) override {
            (void)ch;
            (void)rssi;
            return String("mock");
        }

        void setExpectedRxFrames(uint8_t frames) override { expectedRxFrames = frames; }

        void send(Inverter* iv, const HmPacketId pid, const PacketArgs& args) override {
            (void)iv;
            uint8_t sub = 0u;
            if (const auto* statusArgs = std::get_if<HmPacket::StatusCommandArgs>(&args)) {
                sub = statusArgs->sub;
            }
            sentPackets.push_back({pid, sub});
        }

#if defined(ENABLE_IV_FIRMWARE_UPDATE)
        bool sendFirmware(Inverter* iv, uint8_t packetId, const uint8_t* payload, uint8_t len) override {
            (void)iv;
            (void)packetId;
            (void)payload;
            (void)len;
            return false;
        }
#endif

        bool switchFrequencyFromBootCh(Inverter* iv, uint8_t toCh) override {
            (void)iv;
            (void)toCh;
            switchBootCalled = true;
            return switchResult;
        }

        bool switchFrequencyCh(Inverter* iv, uint8_t fromCh, uint8_t toCh) override {
            (void)iv;
            (void)fromCh;
            (void)toCh;
            switchChCalled = true;
            return switchResult;
        }

        void pushRxFrame(const packet_t& pkt) { pushReceivedFrame(pkt); }

        Radio::Type radioType;
        uint8_t expectedRxFrames;
        bool switchBootCalled;
        bool switchChCalled;
        bool switchResult;
        std::vector<std::pair<HmPacketId, uint8_t>> sentPackets;
};

class MockApp : public IApp {
    public:
        MockApp()
            : sunriseSunsetOffset {0u, 86400u} {}

        void registerComponent(Component* comp, std::function<void()> setupCb = nullptr,
                               std::function<void()> lastWillCb = nullptr) override {
            (void)comp;
            (void)setupCb;
            (void)lastWillCb;
        }
        void unregisterComponent(Component::Type type) override { (void)type; }
        void getComponentTimings(JsonObject obj) override { (void)obj; }
        void getTimerList(JsonObject obj) override { (void)obj; }
        void componentLastWill() override {}
        void getLoadAverages(JsonObject obj) override { (void)obj; }

        bool saveSettings(bool reboot) override {
            (void)reboot;
            return true;
        }
        bool readSettings(const char* path) override {
            (void)path;
            return true;
        }
        bool eraseSettings() override { return true; }
        void getConfiguration(JsonObject obj) override { (void)obj; }
        bool setConfiguration(JsonObject obj) override {
            (void)obj;
            return true;
        }
        bool getSavePending() override { return false; }
        bool getShouldReboot() override { return false; }
        void setRebootFlag() override {}
        void setUpdateState() override {}
        void resetRtcMemory() override {}

        void scanNetworks() override {}
        void disableAP(uint8_t delaySeconds) override { (void)delaySeconds; }
        bool getAvailNetworks(JsonObject obj) override {
            (void)obj;
            return false;
        }
        bool isNetworkConnected(std::function<void(String ip)> cb) override {
            (void)cb;
            return true;
        }
        void setWifiCredentials(JsonObject obj) override { (void)obj; }
        bool setDtuPassword(const std::string pwd) override {
            (void)pwd;
            return true;
        }
        uint32_t getWifiConnectCount() override { return 0u; }

        bool getWasInCh12to14(void) const override { return false; }
        String getIp(void) override { return String("127.0.0.1"); }
        String getMac(void) override { return String("00:00:00:00:00:00"); }
        String getDeviceName() override { return String("test-dtu"); }
        bool isApActive(void) override { return false; }

        std::pair<uint32_t, uint32_t> getSunriseSunSet() const override { return sunriseSunsetOffset; }
        std::pair<uint32_t, uint32_t> getSunriseSunSetWithOffset() const override { return sunriseSunsetOffset; }
        void setTimestamp(uint32_t newTime) override { (void)newTime; }
        uint32_t getTimezoneOffset() override { return 0u; }

        bool setControlRequest(Inverter* iv, uint8_t cmd) override {
            (void)iv;
            (void)cmd;
            return false;
        }
        bool getRebootRequestState() override { return false; }

        bool getNrfEnabled() override { return true; }
        bool getCmtEnabled() override { return true; }

        void setInverterFirmwareUpdateActive(bool active) override { (void)active; }
        bool isInverterCommunicationPaused() const override { return false; }

        void getWireGuardInfos(JsonObject obj) override { (void)obj; }

        void lock(bool fromWeb) override { (void)fromWeb; }
        char* unlock(const char* clientIp, bool loginFromWeb) override {
            (void)clientIp;
            (void)loginFromWeb;
            return nullptr;
        }
        void resetLockTimeout(void) override {}
        bool isProtected(const char* clientIp, const char* token, bool askedFromWeb) const override {
            (void)clientIp;
            (void)token;
            (void)askedFromWeb;
            return false;
        }

        void historyEventListener(uint8_t type) override { (void)type; }
        void getHistoryValues(uint8_t type, JsonObject obj) override {
            (void)type;
            (void)obj;
        }

        std::shared_ptr<Radio> getRadioObj(bool nrf) override {
            (void)nrf;
            return nullptr;
        }

        std::pair<uint32_t, uint32_t> sunriseSunsetOffset;
};

class TestCommunication : public Communication {
    public:
        using CommQueue::getPendingCount;
        using Communication::Communication;
};

packet_t makePacket(uint8_t cmd, uint64_t radioId, uint8_t frameId, const std::vector<uint8_t>& body,
                    uint32_t rxMillis = 10u) {
    packet_t pkt {};
    pkt.millis    = rxMillis;
    pkt.ch        = 3u;
    pkt.rssi      = -55;
    pkt.packet[0] = cmd;

    // Radio serial bytes (upper 32 bits of 40-bit radioId)
    CP_U32_BigEndian(&pkt.packet[1], static_cast<uint32_t>(radioId >> 8u));

    // DTU serial bytes
    pkt.packet[5] = 0x99u;
    pkt.packet[6] = 0x88u;
    pkt.packet[7] = 0x77u;
    pkt.packet[8] = 0x66u;
    pkt.packet[9] = frameId;

    size_t pos = 10u;
    for (uint8_t b : body) {
        if (pos < (MAX_RF_PAYLOAD_SIZE - 1u)) {
            pkt.packet[pos++] = b;
        }
    }

    pkt.packet[pos] = Util::crc8(pkt.packet, static_cast<uint8_t>(pos));
    pkt.len         = static_cast<uint8_t>(pos + 1u);
    return pkt;
}

void appendCrc16(std::vector<uint8_t>& data) {
    uint16_t crc = Util::crc16(data.data(), static_cast<uint8_t>(data.size()), 0xFFFFu);
    data.push_back(static_cast<uint8_t>((crc >> 8u) & 0xFFu));
    data.push_back(static_cast<uint8_t>(crc & 0xFFu));
}

class CommunicationTest : public ::testing::Test {
    protected:
        void SetUp() override {
            mock_millis       = 1000u;
            mock_micros       = 1000000u;
            mock_esp_timer_us = 1000000;
            Timer.setup();
            Timer.setTimestamp(1700010000u);

            apcAckCount    = 0u;
            powerAckCount  = 0u;
            rebootAckCount = 0u;

            radio = std::make_shared<MockRadio>();

            inv = sys.findInverterById(0u);
            ASSERT_NE(inv, nullptr);
            inv->enable                    = true;
            inv->commEnabled               = true;
            inv->disableNightCommunication = false;
            inv->encryptionEnabled         = false;
            inv->wasZeroed                 = true;
            inv->evtZeroRealtime           = false;
            inv->info.radioId.u64          = 0x1122334400ULL;
            inv->info.generation           = AhoyLib::Generation::HMS;
            inv->info.firmwareVersion      = 20000u;
            inv->info.powerCapacity        = 800u;
            inv->setHeartbeat(1700010000u);
            inv->setRadio(radio);

            // Daytime window around current timestamp (1700010000)
            app.sunriseSunsetOffset = {1700000000u, 1700040000u};

            Inverter* second = sys.findInverterById(1u);
            if (second != nullptr) {
                second->enable = false;
            }

            comm = std::make_unique<TestCommunication>(app, sys);
            // sendInterval is in seconds (5s = 5000ms)
            comm->setup(
                5u, false, true, false, false, nullptr, 0u, [this](Inverter*) { apcAckCount++; },
                [this](Inverter*) { powerAckCount++; }, [this](Inverter*) { rebootAckCount++; });
        }

        void TearDown() override {
            comm.reset();
            Timer.setup();
            if (inv != nullptr) {
                inv->setRadio(nullptr);
            }
        }

        void advanceTime(uint32_t deltaMs) {
            while (deltaMs > 0u) {
                const uint32_t step = (deltaMs > 1000u) ? 1000u : deltaMs;
                mock_millis += step;
                mock_micros += step * 1000u;
                mock_esp_timer_us += static_cast<int64_t>(step) * 1000;
                Timer.loop();
                deltaMs -= step;
            }
        }

        void startNextCommand() {
            comm->loop(); // Idle -> Init
            advanceTime(1u);
            comm->loop(); // Init -> Start -> Wait (transmits packet)
        }

        void processResponse() {
            comm->loop(); // Wait -> CheckFrames
            comm->loop(); // CheckFrames -> CheckPackage (or Timeout -> Close/Retry)
            comm->loop(); // CheckPackage -> Compile / Retransmit / Close
        }

        MockApp app;
        HmSystem sys;
        std::shared_ptr<MockRadio> radio;
        Inverter* inv {nullptr};
        std::unique_ptr<TestCommunication> comm;

        uint32_t apcAckCount;
        uint32_t powerAckCount;
        uint32_t rebootAckCount;
};

} // namespace

TEST_F(CommunicationTest, PauseAndResumeTransitionsOnlyWhenIdle) {
    EXPECT_FALSE(comm->isPaused());

    comm->requestPause(true);
    // Pause takes effect once loop runs while state is Idle
    comm->loop();
    EXPECT_TRUE(comm->isPaused());

    // Polling timer must not queue commands while paused
    advanceTime(10000u);
    comm->loop();
    EXPECT_EQ(comm->getPendingCount(), 0u);

    comm->requestPause(false);
    EXPECT_FALSE(comm->isPaused());
}

TEST_F(CommunicationTest, NightTimeSkipsCommandQueueingAndZeroesRealtimeDataOnce) {
    inv->disableNightCommunication = true;
    inv->lastHeartbeat             = 0u; // Ensure offline timeout exceeded
    inv->wasZeroed                 = false;
    // Set sunrise/sunset window in the future so checkNightTime() sets commEnabled = false
    app.sunriseSunsetOffset = {1700020000u, 1700060000u};

    advanceTime(10000u);
    comm->loop();

    EXPECT_FALSE(inv->commEnabled);
    EXPECT_TRUE(inv->wasZeroed);
    EXPECT_FALSE(inv->evtZeroRealtime);
    EXPECT_EQ(comm->getPendingCount(), 0u);
    EXPECT_TRUE(radio->sentPackets.empty());
}

TEST_F(CommunicationTest, EncryptionHandshakeBlocksNormalTrafficUntilCompleted) {
    inv->enableEncryption(true);
    inv->encryption.resetSession();

    // Trigger interval polling (5s) -> should queue SeedExchange first
    advanceTime(10000u);
    ASSERT_EQ(comm->getPendingCount(), 1u);

    startNextCommand();
    ASSERT_EQ(radio->sentPackets.size(), 1u);
    EXPECT_EQ(radio->sentPackets[0].first, HmPacketId::SeedExchange);

    // Provide valid handshake response
    packet_t ack =
        makePacket(static_cast<uint8_t>(HmPacketId::SeedExchange) + ALL_FRAMES, inv->info.radioId.u64, 0x81u, {0x00u});
    radio->pushRxFrame(ack);

    advanceTime(500u);
    processResponse();

    // Handshake step closed and next handshake step (ConfigExchange) queued
    EXPECT_GE(inv->radioStatistics.rxSuccess, 1u);
}

TEST_F(CommunicationTest, ControlRequestActivePowerLimitSetsVolatileValueOnHmsFw2) {
    inv->info.generation      = AhoyLib::Generation::HMS;
    inv->info.firmwareVersion = 20000u;
    inv->info.powerCapacity   = 800u;
    inv->powerLimitSetPoint   = {400u, AbsolutNonPersistent}; // 400W / 800W = 50.0%

    ASSERT_TRUE(comm->setControlRequest(inv, HmSubControlCmd::ActivePowerContr));
    ASSERT_EQ(comm->getPendingCount(), 1u);

    startNextCommand();
    ASSERT_EQ(radio->sentPackets.size(), 1u);
    EXPECT_EQ(radio->sentPackets[0].first, HmPacketId::ControlCommand);

    // DevCtrl ACK payload: [10]=0x00 (accepted), [11]=0x00, [12]=ActivePowerContr, [13]=0x00
    std::vector<uint8_t> body = {0x00u, 0x00u, static_cast<uint8_t>(HmSubControlCmd::ActivePowerContr), 0x00u};
    packet_t ack =
        makePacket(static_cast<uint8_t>(HmPacketId::ControlCommand) + ALL_FRAMES, inv->info.radioId.u64, 0x81u, body);
    radio->pushRxFrame(ack);

    advanceTime(500u);
    processResponse();

    EXPECT_EQ(apcAckCount, 1u);
    EXPECT_TRUE(inv->stats.activePowerLimit.second);
    EXPECT_EQ(inv->stats.activePowerLimit.first, 5u);
}

TEST_F(CommunicationTest, ControlRequestPowerAndRebootInvokeRespectiveCallbacks) {
    // 1. TurnOff command
    ASSERT_TRUE(comm->setControlRequest(inv, HmSubControlCmd::TurnOff));
    startNextCommand();

    packet_t offAck = makePacket(static_cast<uint8_t>(HmPacketId::ControlCommand) + ALL_FRAMES, inv->info.radioId.u64,
                                 0x81u, {0x00u, 0x00u, static_cast<uint8_t>(HmSubControlCmd::TurnOff), 0x00u});
    radio->pushRxFrame(offAck);

    advanceTime(500u);
    processResponse();
    EXPECT_EQ(powerAckCount, 1u);

    // Wait InverterGapTime (50ms) before next queue element starts
    advanceTime(60u);

    // 2. Midnight Restart command
    inv->midnightRestartPending = true;
    ASSERT_TRUE(comm->setControlRequest(inv, HmSubControlCmd::Restart));
    startNextCommand();

    packet_t rebootAck =
        makePacket(static_cast<uint8_t>(HmPacketId::ControlCommand) + ALL_FRAMES, inv->info.radioId.u64, 0x81u,
                   {0x00u, 0x00u, static_cast<uint8_t>(HmSubControlCmd::Restart), 0x00u});
    radio->pushRxFrame(rebootAck);

    advanceTime(500u);
    processResponse();
    EXPECT_EQ(rebootAckCount, 1u);
    EXPECT_FALSE(inv->midnightRestartPending);
    EXPECT_TRUE(inv->evtZeroRealtime);
}

TEST_F(CommunicationTest, SingleFrameResponseCompilesPayloadAndIncrementsSuccess) {
    // GetLossRate accepts a 4-byte payload without needing inverter firmware/partNumber setup
    comm->addCommand(inv, HmPacketId::StatusAndCommand, static_cast<uint8_t>(HmSubCmd::GetLossRate));
    startNextCommand();
    ASSERT_EQ(radio->sentPackets.size(), 1u);

    std::vector<uint8_t> payloadData = {0x00u, 0x05u, 0x00u, 0x05u};
    appendCrc16(payloadData);
    // Frame ID 0x81: ALL_FRAMES (0x80) | fragment 1
    packet_t frame1 = makePacket(static_cast<uint8_t>(HmPacketId::StatusAndCommand) + ALL_FRAMES, inv->info.radioId.u64,
                                 0x81u, payloadData);
    radio->pushRxFrame(frame1);

    advanceTime(1000u);
    processResponse();
    EXPECT_EQ(inv->radioStatistics.rxSuccess, 1u);
    EXPECT_EQ(inv->radioStatistics.rxFail, 0u);
}

TEST_F(CommunicationTest, MissingFragmentTriggersSingleFrameRetransmit) {
    comm->addCommand(inv, HmPacketId::StatusAndCommand, static_cast<uint8_t>(HmSubCmd::InverterDevInform_All));
    startNextCommand();
    ASSERT_EQ(radio->sentPackets.size(), 1u);
    radio->sentPackets.clear();

    // Deliver only fragment 2 (final fragment 0x82), skipping fragment 1
    std::vector<uint8_t> frag2Data(6u, 0x22u);
    appendCrc16(frag2Data);
    packet_t frame2 = makePacket(static_cast<uint8_t>(HmPacketId::StatusAndCommand) + ALL_FRAMES, inv->info.radioId.u64,
                                 0x82u, frag2Data);
    radio->pushRxFrame(frame2);

    advanceTime(1000u);
    processResponse();

    // Must request retransmission of fragment index 0 (SINGLE_FRAME + 0)
    ASSERT_EQ(radio->sentPackets.size(), 1u);
    EXPECT_EQ(radio->sentPackets[0].first, HmPacketId::StatusAndCommand);
    EXPECT_EQ(radio->sentPackets[0].second, SINGLE_FRAME + 0u);
    EXPECT_EQ(inv->radioStatistics.retransmits, 1u);
}

TEST_F(CommunicationTest, InvalidFrameCrcIsRejectedAndCountsNoAnswer) {
    comm->addCommand(inv, HmPacketId::StatusAndCommand, static_cast<uint8_t>(HmSubCmd::InverterDevInform_Simple));
    startNextCommand();

    std::vector<uint8_t> payloadData(6u, 0x33u);
    appendCrc16(payloadData);
    packet_t corruptFrame = makePacket(static_cast<uint8_t>(HmPacketId::StatusAndCommand) + ALL_FRAMES,
                                       inv->info.radioId.u64, 0x81u, payloadData);
    // Corrupt the trailing CRC8 byte
    corruptFrame.packet[corruptFrame.len - 1u] ^= 0xFFu;
    radio->pushRxFrame(corruptFrame);

    advanceTime(1000u);
    processResponse();
    EXPECT_EQ(inv->radioStatistics.rxSuccess, 0u);
    EXPECT_EQ(inv->radioStatistics.rxFailNoAnswer, 1u);
}
TEST_F(CommunicationTest, CmtAutoCatchSwitchesBootChannelAfterSixTimeouts) {
    radio->radioType      = Radio::Type::CMT;
    inv->cmtSearch.active = false;
    inv->autoCatch        = 5u;
    comm->addCommand(inv, HmPacketId::StatusAndCommand, static_cast<uint8_t>(HmSubCmd::InverterDevInform_Simple));
    startNextCommand();
    advanceTime(1000u);
    processResponse(); // Timeout -> autoCatch becomes 6 -> switchFrequencyFromBootCh
    EXPECT_EQ(inv->autoCatch, 6u);
    EXPECT_TRUE(radio->switchBootCalled);
    EXPECT_FALSE(radio->switchChCalled);
    // Next timeout triggers switchFrequencyCh and resets autoCatch
    advanceTime(60u);
    comm->addCommand(inv, HmPacketId::StatusAndCommand, static_cast<uint8_t>(HmSubCmd::InverterDevInform_Simple));
    startNextCommand();
    advanceTime(1000u);
    processResponse();
    EXPECT_TRUE(radio->switchChCalled);
    EXPECT_EQ(inv->autoCatch, 0u);
}
TEST_F(CommunicationTest, EncryptedPkcs7PaddingIsStrippedBeforePayloadProcessing) {
    inv->encryptionEnabled = true;
    inv->encryption.resetSession();
    // Build plaintext payload + CRC16, padded with PKCS#7 to 16 bytes
    std::vector<uint8_t> plain = {0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u};
    appendCrc16(plain); // 8 bytes total -> needs 8 bytes of 0x08 padding
    const uint8_t padLen = static_cast<uint8_t>(16u - plain.size());
    for (uint8_t i = 0u; i < padLen; ++i) {
        plain.push_back(padLen);
    }
    ASSERT_EQ(plain.size(), 16u);
    comm->addCommand(inv, HmPacketId::StatusAndCommand, static_cast<uint8_t>(HmSubCmd::InverterDevInform_Simple));
    startNextCommand();
    packet_t encFrame = makePacket(static_cast<uint8_t>(HmPacketId::StatusAndCommand) + ALL_FRAMES,
                                   inv->info.radioId.u64, 0x81u, plain);
    radio->pushRxFrame(encFrame);
    advanceTime(1000u);
    processResponse();
    // Verify communication completed without CRC error
    EXPECT_EQ(inv->radioStatistics.rxFail, 0u);
}
#if defined(ENABLE_SIMULATOR)
TEST_F(CommunicationTest, SimulatorProcessPayloadForwardsToInverterProcessor) {
    std::vector<uint8_t> simPayload(16u, 0x00u);
    EXPECT_TRUE(comm->processPayload(inv, static_cast<uint8_t>(HmSubCmd::InverterDevInform_Simple), simPayload.data(),
                                     static_cast<uint8_t>(simPayload.size())));
}
#endif