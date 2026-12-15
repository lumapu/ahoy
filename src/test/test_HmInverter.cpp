//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>

#include <array>
#include <atomic>
#include <cstring>
#include <memory>
#include <thread>
#include <vector>

#include "hm/HmInverter.hpp"

namespace {

struct SentPacketRecord {
        Inverter* inv;
        HmPacketId pid;
        HmPacket::PacketArgs args;
};

class MockRadio : public Radio {
    public:
        explicit MockRadio(Radio::Type type = Radio::Type::NRF, bool supportAll = true)
            : mType(type)
            , mSupportAll(supportAll)
            , mSwitchedChannel(255u)
            , mSwitchCount(0u) {}

        Radio::Type getRadioType() const override { return mType; }

        bool isSupported(AhoyLib::Generation gen) const override {
            if (mSupportAll)
                return true;
            return mSupportedGen == gen;
        }

        void switchChannel(uint8_t channel, bool /*tx*/) override {
            mSwitchedChannel = channel;
            ++mSwitchCount;
        }

        void send(Inverter* inv, HmPacketId pid, const HmPacket::PacketArgs& args) override {
            mSentPackets.push_back({inv, pid, args});
        }

        void setSupportedGeneration(AhoyLib::Generation gen) {
            mSupportAll   = false;
            mSupportedGen = gen;
        }

        uint32_t loop(void) override { return 0u; }
        String describeRxChannel(uint8_t /*ch*/, int8_t /*rssi*/) override { return String(); }

        Radio::Type mType;
        bool mSupportAll;
        AhoyLib::Generation mSupportedGen {AhoyLib::Generation::HM};
        uint8_t mSwitchedChannel;
        uint32_t mSwitchCount;
        std::vector<SentPacketRecord> mSentPackets;
};

// Serial numbers matching Hoymiles generation prefixes (HM, HMS, HMT, MI, MIT)
const AhoyLib::HmSerial kSerialHm1Ch {.u64 = 0x112100000001ULL};
const AhoyLib::HmSerial kSerialHm2Ch {.u64 = 0x114100000002ULL};
const AhoyLib::HmSerial kSerialHm4Ch {.u64 = 0x116100000003ULL};
const AhoyLib::HmSerial kSerialHms1Ch {.u64 = 0x112400000004ULL};
const AhoyLib::HmSerial kSerialHms2Ch {.u64 = 0x114400000005ULL};
const AhoyLib::HmSerial kSerialHms4Ch {.u64 = 0x116400000006ULL};
const AhoyLib::HmSerial kSerialHmt4Ch {.u64 = 0x136100000007ULL};
const AhoyLib::HmSerial kSerialHmt6Ch {.u64 = 0x138200000008ULL};
const AhoyLib::HmSerial kSerialMit4Ch {.u64 = 0x15200000000AULL};

void prepareReadyForLiveData(Inverter& inv, const std::shared_ptr<MockRadio>& radio) {
    inv.setRadio(radio);
    inv.info.radioHardwareVersion = 1u;
    inv.info.firmwareVersion      = 10000u;
    inv.info.hardwareVersion      = 1u;
    inv.stats.activePowerLimit    = {100u, false};
    // Skip heuristic training by saturating TX level or using non-HM radio
    radio->setSupportedGeneration(AhoyLib::Generation::HMS);
}

} // namespace

class HmInverterTest : public ::testing::Test {
    protected:
        void SetUp() override {
            Timer.setTimestamp(1000u);
            mock_millis       = 0u;
            mock_micros       = 0u;
            mock_esp_timer_us = 0u;

            // Reset shared static state between tests
            Inverter::readGrid           = false;
            Inverter::multiFrame.active  = false;
            Inverter::multiFrame.offset  = 0u;
            Inverter::multiFrame.len     = 0u;
            Inverter::multiFrame.payload = nullptr;
            Inverter::multiFrame.frameId = 1u;
        }
};

// -----------------------------------------------------------------------------
// Construction, Reset & Basic Getters/Setters
// -----------------------------------------------------------------------------

TEST_F(HmInverterTest, ConstructorInitializesDefaultsAndMitChannelHopping) {
    Inverter hmInv(kSerialHm4Ch);
    EXPECT_FALSE(hmInv.enable);
    EXPECT_TRUE(hmInv.commEnabled);
    EXPECT_FALSE(hmInv.disableNightCommunication);
    EXPECT_FALSE(hmInv.hasChannelHopping);
    EXPECT_EQ(hmInv.getIndex(), Inverter::NoIndex);
    EXPECT_TRUE(hmInv.hasIndex()); // returns true when index == NoIndex
    EXPECT_EQ(hmInv.getStatus(), Inverter::InverterStatus::Off);
    EXPECT_FALSE(hmInv.isNotOff());
    EXPECT_FALSE(hmInv.isFirmwareLoaderActive());

    Inverter mitInv(kSerialMit4Ch);
    EXPECT_EQ(mitInv.getGeneration(), AhoyLib::Generation::MIT);
    EXPECT_TRUE(mitInv.hasChannelHopping);
}

TEST_F(HmInverterTest, SettersAndGettersUpdatePropertiesCorrectly) {
    Inverter inv(kSerialHm2Ch);

    inv.setIndex(3u);
    EXPECT_EQ(inv.getIndex(), 3u);
    EXPECT_FALSE(inv.hasIndex());

    inv.setPowerLevel(80u);
    EXPECT_EQ(inv.getPowerLevel(), 80u);

    inv.setChannelHoppingMode(true);
    EXPECT_TRUE(inv.hasChannelHopping);

    inv.enableEncryption(true);
    EXPECT_TRUE(inv.encryptionEnabled);
    inv.enableEncryption(false);
    EXPECT_FALSE(inv.encryptionEnabled);

    inv.setFirmwareLoaderActive(true);
    EXPECT_TRUE(inv.isFirmwareLoaderActive());

    inv.setStatusStandby();
    EXPECT_EQ(inv.getStatus(), Inverter::InverterStatus::Standby);
    EXPECT_TRUE(inv.isNotOff());

    EXPECT_EQ(inv.getRadioId().u64, inv.info.radioId.u64);
}

TEST_F(HmInverterTest, ResetClearsAlarmsYieldsAndState) {
    Inverter inv(kSerialHm4Ch);
    inv.setIndex(1u);
    inv.setStatusStandby();
    inv.setFirmwareLoaderActive(true);
    inv.channelHoppingPosition = 5u;
    inv.powerLimitSetPoint     = {50u, AbsolutPersistent};
    inv.setYieldDayLastValue(0u, 12.5f);
    inv.updateYieldDayOffset(0u);
    EXPECT_FLOAT_EQ(inv.getYieldDayOffset(0u), 12.5f);
    EXPECT_FLOAT_EQ(inv.getYieldDayLastValue(0u), 12.5f);

    AhoyAlarmParser::AlarmEntry alarm {};
    alarm.code  = 101u;
    alarm.start = 500u;
    alarm.end   = 600u;
    inv.addAlarmEntry(alarm);
    EXPECT_EQ(inv.alarmCnt, 1u);

    inv.reset();
    EXPECT_EQ(inv.alarmCnt, 0u);
    EXPECT_EQ(inv.alarmLastProcessedIndex, 0u);
    EXPECT_EQ(inv.channelHoppingPosition, 0u);
    EXPECT_EQ(inv.powerLimitSetPoint.first, 0u);
    EXPECT_EQ(inv.powerLimitSetPoint.second, AbsolutNonPersistent);
    EXPECT_FLOAT_EQ(inv.getYieldDayOffset(0u), 0.0f);
    EXPECT_FLOAT_EQ(inv.getYieldDayLastValue(0u), 0.0f);
    EXPECT_EQ(inv.getStatus(), Inverter::InverterStatus::Off);
    EXPECT_FALSE(inv.isFirmwareLoaderActive());
}

// -----------------------------------------------------------------------------
// Radio & Heuristics
// -----------------------------------------------------------------------------

TEST_F(HmInverterTest, RadioBindingAndTypeChecksHandleNullAndValidPointers) {
    Inverter inv(kSerialHms2Ch);
    EXPECT_EQ(inv.getRadio(), nullptr);
    EXPECT_EQ(inv.getRadioType(), Radio::Type::UNKNOWN);
    EXPECT_FALSE(inv.isRadioType(Radio::Type::NRF));

    // Should safely return without dereferencing null radio
    inv.printHeuristicsStatus();

    auto radio = std::make_shared<MockRadio>(Radio::Type::CMT, true);
    inv.setRadio(radio);
    ASSERT_NE(inv.getRadio(), nullptr);
    EXPECT_EQ(inv.getRadioType(), Radio::Type::CMT);
    EXPECT_TRUE(inv.isRadioType(Radio::Type::CMT));
    EXPECT_FALSE(inv.isRadioType(Radio::Type::NRF));

    // HMS radio adjusts powerLevel by -10 when logging heuristics
    inv.setPowerLevel(20u);
    inv.printHeuristicsStatus();
}

// -----------------------------------------------------------------------------
// Request State Machine (getNextRequests)
// -----------------------------------------------------------------------------

TEST_F(HmInverterTest, GetNextRequestsReturnsNoActionWithoutRadio) {
    Inverter inv(kSerialHm2Ch);
    auto req = inv.getNextRequests();
    EXPECT_EQ(req.first.first, HmPacketId::Undefined);
    EXPECT_EQ(req.second.first, HmPacketId::Undefined);
}

TEST_F(HmInverterTest, GetNextRequestsProcessesDevControlAndWriteGridPriority) {
    Inverter inv(kSerialHm2Ch);
    auto radio = std::make_shared<MockRadio>();
    inv.setRadio(radio);

    // Control request ignored when Off
    EXPECT_FALSE(inv.setDevControlRequest(HmSubControlCmd::TurnOn));

    // Move to Starting state

    inv.setHeartbeat(Timer.getTimestamp());
    ASSERT_EQ(inv.getStatus(), Inverter::InverterStatus::Starting);

    // Queue dev control command
    EXPECT_TRUE(inv.setDevControlRequest(HmSubControlCmd::TurnOff));
    EXPECT_EQ(inv.getStatus(), Inverter::InverterStatus::Standby);

    auto req = inv.getNextRequests();
    EXPECT_EQ(req.first.first, HmPacketId::ControlCommand);
    EXPECT_EQ(req.first.second, static_cast<uint8_t>(HmSubControlCmd::TurnOff));
    EXPECT_EQ(req.second.first, HmPacketId::Undefined);

    // WriteGrid request priority
    EXPECT_TRUE(inv.setGridProfileWriteRequest());
    req = inv.getNextRequests();
    EXPECT_EQ(req.first.first, HmPacketId::WriteGridProfile);
    EXPECT_EQ(req.second.first, HmPacketId::Undefined);
}

TEST_F(HmInverterTest, GetNextRequestsHandlesDevControlWhenTurnedOffBeforeDispatch) {
    Inverter inv(kSerialHm2Ch);
    auto radio = std::make_shared<MockRadio>();
    inv.setRadio(radio);

    inv.setHeartbeat(Timer.getTimestamp());
    EXPECT_TRUE(inv.setDevControlRequest(HmSubControlCmd::Restart));

    // Force status back to Off before getNextRequests executes
    inv.reset();
    auto req = inv.getNextRequests();
    EXPECT_EQ(req.first.first, HmPacketId::Undefined);
    EXPECT_EQ(req.second.first, HmPacketId::Undefined);
}

TEST_F(HmInverterTest, GetNextRequestsFollowsInitializationAndPollingSequence) {
    Inverter inv(kSerialHm2Ch);
    auto radio = std::make_shared<MockRadio>(Radio::Type::CMT, false);
    radio->setSupportedGeneration(AhoyLib::Generation::HMS);
    inv.setRadio(radio);

    // 1. CMT search active takes precedence over info polling
    inv.cmtSearch.start({10u, 11u});
    auto req = inv.getNextRequests();
    EXPECT_EQ(req.first.first, HmPacketId::ChannelChange);
    EXPECT_EQ(req.first.second, 10u);
    req = inv.getNextRequests();
    EXPECT_EQ(req.first.first, HmPacketId::ChannelChange);
    EXPECT_EQ(req.first.second, 11u);
    EXPECT_FALSE(inv.cmtSearch.active);
    // 2. Missing radioHardwareVersion -> GetRfVersion + LiveData
    req = inv.getNextRequests();
    EXPECT_EQ(req.first.first, HmPacketId::GetIvRFVersion);
    EXPECT_EQ(req.second.first, HmPacketId::StatusAndCommand);
    EXPECT_EQ(req.second.second, static_cast<uint8_t>(HmSubCmd::RealTimeRunData_Debug));
    inv.info.radioHardwareVersion = 1u;
    // 3. Missing firmwareVersion -> DevInformAll + LiveData
    req = inv.getNextRequests();
    EXPECT_EQ(req.first.first, HmPacketId::StatusAndCommand);
    EXPECT_EQ(req.first.second, static_cast<uint8_t>(HmSubCmd::InverterDevInform_All));
    EXPECT_EQ(req.second.first, HmPacketId::StatusAndCommand);
    inv.info.firmwareVersion = 10000u;
    // 4. Uninitialized activePowerLimit -> SystemConfigPara + LiveData
    req = inv.getNextRequests();
    EXPECT_EQ(req.first.first, HmPacketId::StatusAndCommand);
    EXPECT_EQ(req.first.second, static_cast<uint8_t>(HmSubCmd::SystemConfigPara));
    inv.stats.activePowerLimit = {100u, false};
    // 5. Pending devControlCmd via setDevCommand
    inv.setHeartbeat(Timer.getTimestamp());
    EXPECT_TRUE(inv.setDevCommand(static_cast<uint8_t>(HmSubControlCmd::CleanState_LockAndAlarm)));
    req = inv.getNextRequests();
    EXPECT_EQ(req.first.first, HmPacketId::ControlCommand);
    EXPECT_EQ(req.first.second, static_cast<uint8_t>(HmSubControlCmd::CleanState_LockAndAlarm));
    EXPECT_EQ(inv.mGetLossInterval, 1u);
    // 6. Unprocessed alarms -> AlarmData + LiveData
    inv.alarmLastReceivedIndex  = 2u;
    inv.alarmLastProcessedIndex = 1u;
    req                         = inv.getNextRequests();
    EXPECT_EQ(req.first.first, HmPacketId::StatusAndCommand);
    EXPECT_EQ(req.first.second, static_cast<uint8_t>(HmSubCmd::AlarmData));
    inv.setAlarmReadFlag();
    EXPECT_EQ(inv.alarmLastProcessedIndex, 2u);
    // 7. Missing hardwareVersion -> DevInformSimple + LiveData
    req = inv.getNextRequests();
    EXPECT_EQ(req.first.first, HmPacketId::StatusAndCommand);
    EXPECT_EQ(req.first.second, static_cast<uint8_t>(HmSubCmd::InverterDevInform_Simple));
    inv.info.hardwareVersion = 1u;
    // 8. Missing grid profile when readGrid enabled -> GetGrid + LiveData
    Inverter::readGrid = true;
    req                = inv.getNextRequests();
    EXPECT_EQ(req.first.first, HmPacketId::StatusAndCommand);
    EXPECT_EQ(req.first.second, static_cast<uint8_t>(HmSubCmd::GridOnProFilePara));
    Inverter::readGrid = false;
    // 9. Normal LiveData until GetLossRateInterval is exceeded
    inv.mGetLossInterval = Inverter::GetLossRateInterval - 1u;
    req                  = inv.getNextRequests();
    EXPECT_EQ(req.first.first, HmPacketId::StatusAndCommand);
    EXPECT_EQ(req.first.second, static_cast<uint8_t>(HmSubCmd::RealTimeRunData_Debug));
    EXPECT_EQ(req.second.first, HmPacketId::Undefined);
    // 10. Next call triggers GetLoss + GetIvRssi
    req = inv.getNextRequests();
    EXPECT_EQ(req.first.first, HmPacketId::StatusAndCommand);
    EXPECT_EQ(req.first.second, static_cast<uint8_t>(HmSubCmd::GetLossRate));
    EXPECT_EQ(req.second.first, HmPacketId::IvRssi);
    // 11. Firmware RfFwNoIvRssi omits GetIvRssi
    inv.info.radioFirmwareVersion = Inverter::RfFwNoIvRssi;
    inv.mGetLossInterval          = Inverter::GetLossRateInterval;
    req                           = inv.getNextRequests();
    EXPECT_EQ(req.first.first, HmPacketId::StatusAndCommand);
    EXPECT_EQ(req.first.second, static_cast<uint8_t>(HmSubCmd::GetLossRate));
    EXPECT_EQ(req.second.first, HmPacketId::Undefined);
}
TEST_F(HmInverterTest, GetNextRequestsTrainsHeuristicsForHmInverter) {
    Inverter inv(kSerialHm2Ch);
    auto radio = std::make_shared<MockRadio>(Radio::Type::NRF, true);
    inv.setRadio(radio);
    // When HM is supported and heuristics is not at max, returns LiveData immediately
    auto req = inv.getNextRequests();
    EXPECT_EQ(req.first.first, HmPacketId::StatusAndCommand);
    EXPECT_EQ(req.first.second, static_cast<uint8_t>(HmSubCmd::RealTimeRunData_Debug));
    EXPECT_EQ(req.second.first, HmPacketId::Undefined);
}
// -----------------------------------------------------------------------------
// Night Time Communication
// -----------------------------------------------------------------------------
TEST_F(HmInverterTest, CheckNightTimeHandlesAllSunAndHeartbeatWindows) {
    Inverter inv(kSerialHm2Ch);
    const uint32_t sunrise = 1000u;
    const uint32_t sunset  = 2000u;
    // 1. Night communication allowed -> always enabled
    inv.disableNightCommunication = false;
    Timer.setTimestamp(500u);
    inv.checkNightTime({sunrise, sunset});
    EXPECT_TRUE(inv.commEnabled);
    // 2. Missing valid clock or sun events -> stays enabled
    inv.disableNightCommunication = true;
    Timer.setTimestamp(0u);
    inv.checkNightTime({sunrise, sunset});
    EXPECT_TRUE(inv.commEnabled);
    Timer.setTimestamp(500u);
    inv.checkNightTime({0u, sunset});
    EXPECT_TRUE(inv.commEnabled);
    // 3. Daytime window -> enabled
    Timer.setTimestamp(1500u);
    inv.checkNightTime({sunrise, sunset});
    EXPECT_TRUE(inv.commEnabled);
    // 4. After sunset within StatusOffThresholdSeconds of lastHeartbeat -> enabled
    inv.lastHeartbeat = 2050u;
    Timer.setTimestamp(2050u + Inverter::StatusOffThresholdSeconds);
    inv.checkNightTime({sunrise, sunset});
    EXPECT_TRUE(inv.commEnabled);
    // 5. After sunset beyond StatusOffThresholdSeconds -> disabled
    Timer.setTimestamp(2050u + Inverter::StatusOffThresholdSeconds + 1u);
    inv.checkNightTime({sunrise, sunset});
    EXPECT_FALSE(inv.commEnabled);
}
// -----------------------------------------------------------------------------
// Packet Sending & MultiFrame
// -----------------------------------------------------------------------------
TEST_F(HmInverterTest, SendDispatchesAllPacketTypesAndMultiFrameChunks) {
    Inverter inv(kSerialHm2Ch);
    auto radio = std::make_shared<MockRadio>();
    inv.setRadio(radio);
    // StatusAndCommand with RealTimeRunData_Debug attaches alarmLastProcessedIndex
    inv.alarmLastProcessedIndex = 7u;
    inv.send(HmPacketId::StatusAndCommand, static_cast<uint8_t>(HmSubCmd::RealTimeRunData_Debug));
    ASSERT_EQ(radio->mSentPackets.size(), 1u);
    auto statusArgs = std::get<HmPacket::StatusCommandArgs>(radio->mSentPackets[0].args);
    EXPECT_EQ(statusArgs.alarmId, 7u);
    // ControlCommand packs powerLimitSetPoint
    inv.powerLimitSetPoint = {500u, AbsolutNonPersistent};
    inv.send(HmPacketId::ControlCommand, static_cast<uint8_t>(HmSubControlCmd::ActivePowerContr));
    ASSERT_EQ(radio->mSentPackets.size(), 2u);
    auto ctrlArgs = std::get<HmPacket::ControlCommandArgs>(radio->mSentPackets[1].args);
    EXPECT_EQ(ctrlArgs.control, (500u << 16) | AbsolutNonPersistent);
    // ChannelChange switches radio channel first
    inv.send(HmPacketId::ChannelChange, 15u);
    EXPECT_EQ(radio->mSwitchedChannel, 15u);
    EXPECT_EQ(radio->mSwitchCount, 1u);
    // WriteGridProfile multi-frame splitting (> HmPacket::ChunkSize)
    std::array<uint8_t, 30> profile {};
    for (uint8_t i = 0u; i < profile.size(); ++i)
        profile[i] = i;
    inv.addGridProfile(profile.data(), static_cast<uint8_t>(profile.size()));
    // Send frames until multiFrame completes
    uint8_t frameIterations = 0u;
    do {
        inv.send(HmPacketId::WriteGridProfile, 0u);
        ++frameIterations;
    } while (Inverter::multiFrame.active && frameIterations < 10u);
    EXPECT_FALSE(Inverter::multiFrame.active);
    EXPECT_GE(frameIterations, 2u);
    auto lastFrameArgs = std::get<HmPacket::WriteMultiFrameArgs>(radio->mSentPackets.back().args);
    EXPECT_NE(lastFrameArgs.frameId & ALL_FRAMES, 0u);
}
TEST_F(HmInverterTest, MultiFrameTimeoutResetsActiveFlag) {
    Timer.resetTicker();
    std::array<uint8_t, 10> buf {};
    unsigned secondTicks   = 0;
    const auto secondTimer = Timer.everySec([&]() { ++secondTicks; }, "unrelated");
    Inverter::multiFrame.start(buf.data(), 10u, HmPacketId::WriteGridProfile, 1000u);
    const auto timeoutSlot = Inverter::multiFrame.idTimerTimeout;
    ASSERT_EQ(timeoutSlot, secondTimer);
    EXPECT_TRUE(Inverter::multiFrame.active);

    mock_millis = 500u;
    Timer.loop();
    EXPECT_FALSE(Inverter::multiFrame.isElapsed());
    EXPECT_TRUE(Inverter::multiFrame.active);

    mock_millis = 1500u;
    Timer.loop();
    EXPECT_TRUE(Inverter::multiFrame.isElapsed());
    EXPECT_FALSE(Inverter::multiFrame.active);
    EXPECT_EQ(Timer.registerMsTimer(0), timeoutSlot);

    const auto priorTicks = secondTicks;
    mock_millis += 1000u;
    Timer.loop();
    EXPECT_EQ(secondTicks, priorTicks + 1);
    Timer.resetTicker();
}

TEST_F(HmInverterTest, FinalGridProfileFrameReleasesMillisecondTimer) {
    Timer.resetTicker();
    Inverter inv(kSerialHm2Ch);
    auto radio = std::make_shared<MockRadio>();
    inv.setRadio(radio);
    std::array<uint8_t, 30> profile {};
    inv.addGridProfile(profile.data(), static_cast<uint8_t>(profile.size()));

    inv.send(HmPacketId::WriteGridProfile, 0u);
    ASSERT_TRUE(Inverter::multiFrame.active);
    const auto timeoutSlot = Inverter::multiFrame.idTimerTimeout;
    ASSERT_NE(timeoutSlot, Scheduler::InvalidTimerId);
    for (unsigned frame = 0; frame < 10 && Inverter::multiFrame.active; ++frame)
        inv.send(HmPacketId::WriteGridProfile, 0u);

    EXPECT_FALSE(Inverter::multiFrame.active);
    EXPECT_EQ(Timer.registerMsTimer(0), timeoutSlot);
    Timer.resetTicker();
}
// -----------------------------------------------------------------------------
// Device Control Commands & Persistent Power Limit Firmware Upgrade
// -----------------------------------------------------------------------------
TEST_F(HmInverterTest, SetDevControlRequestHandlesCommandsAndPersistentPdlFlags) {
    Inverter inv(kSerialHms2Ch);
    inv.setHeartbeat(Timer.getTimestamp());
    // TurnOff transitions to Standby
    EXPECT_TRUE(inv.setDevControlRequest(HmSubControlCmd::TurnOff));
    EXPECT_EQ(inv.getStatus(), Inverter::InverterStatus::Standby);
    // TurnOn from Standby transitions to Off and invalidates activePowerLimit
    inv.stats.activePowerLimit = {80u, false};
    EXPECT_TRUE(inv.setDevControlRequest(HmSubControlCmd::TurnOn));
    EXPECT_EQ(inv.getStatus(), Inverter::InverterStatus::Off);
    EXPECT_EQ(inv.stats.activePowerLimit.first, 0xFFFFu);
    // Restart resets state unless midnightRestartPending is true
    inv.setHeartbeat(Timer.getTimestamp());
    inv.midnightRestartPending = true;
    inv.alarmCnt               = 3u;
    EXPECT_TRUE(inv.setDevControlRequest(HmSubControlCmd::Restart));
    EXPECT_EQ(inv.alarmCnt, 3u);
    inv.midnightRestartPending = false;
    EXPECT_TRUE(inv.setDevControlRequest(HmSubControlCmd::Restart));
    EXPECT_EQ(inv.alarmCnt, 0u);
    // Power limit PDL upgrade for firmware >= 10112
    inv.setHeartbeat(Timer.getTimestamp());
    inv.info.firmwareVersion = 10112u;
    inv.powerLimitSetPoint   = {300u, AbsolutPersistent};
    EXPECT_TRUE(inv.setDevControlRequest(HmSubControlCmd::ActivePowerContr));
    EXPECT_EQ(inv.powerLimitSetPoint.second, AbsolutPersistentPDL);
    inv.powerLimitSetPoint = {50u, RelativPersistent};
    EXPECT_TRUE(inv.setDevControlRequest(HmSubControlCmd::ActivePowerContr));
    EXPECT_EQ(inv.powerLimitSetPoint.second, RelativPersistentPDL);
}
// -----------------------------------------------------------------------------
// Availability & Production State Transitions
// -----------------------------------------------------------------------------
TEST_F(HmInverterTest, AvailabilityAndProductionTransitionsFollowThresholds) {
    Inverter inv(kSerialHm2Ch);
    // Initial state without heartbeat
    EXPECT_FALSE(inv.checkAvailable());
    EXPECT_EQ(inv.getStatus(), Inverter::InverterStatus::Off);
    // Heartbeat received -> Starting
    Timer.setTimestamp(1000u);
    inv.setHeartbeat(Timer.getTimestamp());
    EXPECT_EQ(inv.getStatus(), Inverter::InverterStatus::Starting);
    // AC power > 0 -> Producing
    inv.setAcPower(150.0f);
    EXPECT_EQ(inv.getStatus(), Inverter::InverterStatus::Producing);
    // AC power drops to 0 while still available -> WasProducing
    inv.setAcPower(0.0f);
    EXPECT_EQ(inv.getStatus(), Inverter::InverterStatus::WasProducing);
    // Time advances past InactiveThresholdSeconds (180s) but <= StatusOffThresholdSeconds (300s) -> WasOn
    Timer.setTimestamp(1000u + Inverter::InactiveThresholdSeconds);
    EXPECT_FALSE(inv.checkAvailable());
    EXPECT_EQ(inv.getStatus(), Inverter::InverterStatus::WasOn);
    // Time advances past StatusOffThresholdSeconds (300s) -> Off + clears stats/alarms
    inv.stats.activePowerLimit = {100u, false};
    inv.alarmLastReceivedIndex = 5u;
    Timer.setTimestamp(1000u + Inverter::StatusOffThresholdSeconds + 1u);
    EXPECT_FALSE(inv.checkAvailable());
    EXPECT_EQ(inv.getStatus(), Inverter::InverterStatus::Off);
    EXPECT_EQ(inv.stats.activePowerLimit.first, 0xFFFFu);
    EXPECT_EQ(inv.alarmLastReceivedIndex, 0u);
    // Standby blocks checkProducing
    inv.setStatusStandby();
    EXPECT_FALSE(inv.checkProducing());
}
// -----------------------------------------------------------------------------
// Parsers & Firmware-Dependent Payload Lengths
// -----------------------------------------------------------------------------
TEST_F(HmInverterTest, GetParserSelectsCorrectAssignmentsAcrossGenerationsAndFirmware) {
    // 1CH HM
    Inverter hm1(kSerialHm1Ch);
    EXPECT_EQ(hm1.getParser(HmPacketId::StatusAndCommand, HmSubCmd::RealTimeRunData_Debug).pyldLen,
              AhoyLib::Inverter1InputAssignmentPayloadLength);
    EXPECT_EQ(hm1.getParser(HmPacketId::StatusAndCommand, HmSubCmd::InverterDevInform_Simple).pyldLen,
              AhoyLib::SimpleInfoAssignmentPayloadLength);
    EXPECT_EQ(hm1.getParser(HmPacketId::StatusAndCommand, HmSubCmd::InverterDevInform_All).pyldLen,
              AhoyLib::InfoAssignmentPayloadLength);
    EXPECT_EQ(hm1.getParser(HmPacketId::StatusAndCommand, HmSubCmd::AlarmData).pyldLen,
              AhoyLib::AlarmDataAssignmentPayloadLength);
    EXPECT_EQ(hm1.getParser(HmPacketId::GetIvRFVersion, HmSubCmd::InitDataState).pyldLen,
              AhoyLib::RfVersionAssignmentPayloadLength);
    EXPECT_EQ(hm1.getParser(HmPacketId::IvRssi, HmSubCmd::InitDataState).pyldLen, AhoyLib::RssiAssignmentPayloadLength);
    EXPECT_EQ(hm1.getParser(HmPacketId::Undefined, HmSubCmd::InitDataState).pyldLen, 0u);
    // 2CH HMS firmware >= 2.00.00 extended config payload
    Inverter hms2(kSerialHms2Ch);
    EXPECT_EQ(hms2.getParser(HmPacketId::StatusAndCommand, HmSubCmd::SystemConfigPara).pyldLen,
              AhoyLib::SystemConfigParaAssignmentPayloadLength);
    hms2.info.firmwareVersion = 20000u;
    hms2.refreshFirmwareDependentParsers();
    EXPECT_EQ(hms2.getParser(HmPacketId::StatusAndCommand, HmSubCmd::SystemConfigPara).pyldLen,
              AhoyLib::SystemConfigParaAssignmentPayloadLengthNew);
    EXPECT_EQ(hms2.getParser(HmPacketId::StatusAndCommand, HmSubCmd::RealTimeRunData_Debug).pyldLen,
              AhoyLib::HmsSeries2InputAssignmentPayloadLength);
    // 4CH HMS & HMT & MIT (>= 1.04.00 extended realtime + config payload)
    Inverter hms4(kSerialHms4Ch);
    EXPECT_EQ(hms4.getParser(HmPacketId::StatusAndCommand, HmSubCmd::RealTimeRunData_Debug).pyldLen,
              AhoyLib::HmsSeries4InputAssignmentPayloadLength);
    Inverter hmt4(kSerialHmt4Ch);
    EXPECT_EQ(hmt4.getParser(HmPacketId::StatusAndCommand, HmSubCmd::RealTimeRunData_Debug).pyldLen,
              AhoyLib::HmtSeries4InputAssignmentPayloadLength);
    Inverter mit4(kSerialMit4Ch);
    EXPECT_EQ(mit4.getParser(HmPacketId::StatusAndCommand, HmSubCmd::RealTimeRunData_Debug).pyldLen,
              AhoyLib::MitSeries4InputAssignmentPayloadLength);
    mit4.info.firmwareVersion = 10400u;
    mit4.refreshFirmwareDependentParsers();
    EXPECT_EQ(mit4.getParser(HmPacketId::StatusAndCommand, HmSubCmd::RealTimeRunData_Debug).pyldLen,
              AhoyLib::MitSeries4InputAssignmentPayloadLengthNew);
    EXPECT_EQ(mit4.getParser(HmPacketId::StatusAndCommand, HmSubCmd::SystemConfigPara).pyldLen,
              AhoyLib::SystemConfigParaAssignmentPayloadLengthNew);
    // 6CH HMT
    Inverter hmt6(kSerialHmt6Ch);
    EXPECT_EQ(hmt6.getParser(HmPacketId::StatusAndCommand, HmSubCmd::RealTimeRunData_Debug).pyldLen,
              AhoyLib::HmtSeries6InputAssignmentPayloadLength);
}
// -----------------------------------------------------------------------------
// Loss Rate Calculation & 16-bit Counter Wrap-Around
// -----------------------------------------------------------------------------
TEST_F(HmInverterTest, ParseGetLossRateCalculatesDeltasAndHandlesUint16Overflow) {
    Inverter inv(kSerialHm2Ch);
    // Invalid payload length returns false
    const uint8_t shortPyld[2] {0x00u, 0x01u};
    EXPECT_FALSE(inv.parseGetLossRate(shortPyld, 2u));
    // First sample establishes baseline counters (rx=100, tx=200)
    const uint8_t firstPyld[4] {0x00u, 0x64u, 0x00u, 0xC8u};
    EXPECT_TRUE(inv.parseGetLossRate(firstPyld, AhoyLib::LossRatePayloadLength));
    EXPECT_EQ(inv.mIvRxCnt, 100u);
    EXPECT_EQ(inv.mIvTxCnt, 200u);
    // Second sample without overflow: DTU sent 10, Inv received 8 -> ivLoss = 2
    // Inv sent 12 (200 -> 212), DTU received 11 -> dtuLoss = 1
    inv.mDtuTxCnt = 10u;
    inv.mDtuRxCnt = 11u;
    inv.mAckCount = 2u;
    const uint8_t secondPyld[4] {0x00u, 0x6Cu, 0x00u, 0xD4u}; // rx=108, tx=212
    EXPECT_TRUE(inv.parseGetLossRate(secondPyld, AhoyLib::LossRatePayloadLength));
    EXPECT_EQ(inv.radioStatistics.ivSent, 10u);
    EXPECT_EQ(inv.radioStatistics.ivLoss, 2u);
    EXPECT_EQ(inv.radioStatistics.dtuSent, 12u);
    EXPECT_EQ(inv.radioStatistics.dtuLoss, 1u);
    EXPECT_EQ(inv.mAckCount, 0u);
    // Third sample with uint16_t wrap-around:
    // Set baseline near 65535 (rx=65530, tx=65532) -> new (rx=4, tx=6)
    // rx delta = 4 + (65535 - 65530) + 1 = 10; tx delta = 6 + (65535 - 65532) + 1 = 10
    inv.mIvRxCnt  = 65530u;
    inv.mIvTxCnt  = 65532u;
    inv.mDtuTxCnt = 10u;
    inv.mDtuRxCnt = 10u;
    const uint8_t overflowPyld[4] {0x00u, 0x04u, 0x00u, 0x06u};
    EXPECT_TRUE(inv.parseGetLossRate(overflowPyld, AhoyLib::LossRatePayloadLength));
    EXPECT_EQ(inv.radioStatistics.ivLoss, 0u);
    EXPECT_EQ(inv.radioStatistics.dtuLoss, 0u);
}
// -----------------------------------------------------------------------------
// Grid Profile & Alarm Rolling Buffer
// -----------------------------------------------------------------------------
TEST_F(HmInverterTest, GridProfileClampsLengthFormatsHexAndTracksWriteResult) {
    Inverter inv(kSerialHm2Ch);
    // Rejected when inverter is Off
    EXPECT_FALSE(inv.setGridProfileWriteRequest());
    // Oversized buffer clamps to MaxGridArrayLength
    std::array<uint8_t, 200> bigBuf {};
    bigBuf[0] = 0xABu;
    bigBuf[1] = 0xCDu;
    inv.addGridProfile(bigBuf.data(), 200u);
    uint8_t readLen    = 0u;
    const uint8_t* ptr = inv.getGridProfileWriteBuffer(&readLen);
    EXPECT_EQ(readLen, Inverter::MaxGridArrayLength);
    EXPECT_EQ(ptr[0], 0xABu);
    // Check hex formatting with safe length (< MaxGridArrayLength to avoid buffer end off-by-one)
    const uint8_t smallBuf[2] {0x0Au, 0xFFu};
    inv.addGridProfile(smallBuf, 2u);
    EXPECT_EQ(inv.getGridProfile(), String("0A FF "));
    inv.setHeartbeat(Timer.getTimestamp());
    EXPECT_TRUE(inv.setGridProfileWriteRequest());
    inv.setGridProfileWriteResult(Inverter::GridProfileWriteResult::Ok);
    EXPECT_EQ(inv.getGridProfileWriteResult(), Inverter::GridProfileWriteResult::Ok);
}
TEST_F(HmInverterTest, AddAlarmEntryDeduplicatesUpdatesAndWrapsRollingBuffer) {
    Inverter inv(kSerialHm2Ch);
    // Invalid end < start gets normalized to 0 (active alarm)
    AhoyAlarmParser::AlarmEntry e1 {};
    e1.code   = 10u;
    e1.start  = 1000u;
    e1.end    = 500u;
    e1.seqIdx = 1u;
    inv.addAlarmEntry(e1);
    EXPECT_EQ(inv.alarmCnt, 1u);
    EXPECT_EQ(inv.lastAlarm[0].end, 0u);
    // Duplicate alarm with same seqIdx updates start/end instead of incrementing alarmCnt
    AhoyAlarmParser::AlarmEntry e1Update {};
    e1Update.code   = 10u;
    e1Update.start  = 1005u;
    e1Update.end    = 1200u;
    e1Update.seqIdx = 1u;
    inv.addAlarmEntry(e1Update);
    EXPECT_EQ(inv.alarmCnt, 1u);
    EXPECT_EQ(inv.lastAlarm[0].start, 1005u);
    EXPECT_EQ(inv.lastAlarm[0].end, 1200u);
    // Fill rolling buffer beyond MaxAlarmNum (30) to verify wrap-around
    for (uint8_t i = 1u; i <= Inverter::MaxAlarmNum + 2u; ++i) {
        AhoyAlarmParser::AlarmEntry entry {};
        entry.code   = static_cast<uint16_t>(100u + i);
        entry.start  = 2000u + i;
        entry.end    = 2010u + i;
        entry.seqIdx = i;
        inv.addAlarmEntry(entry);
    }
    EXPECT_EQ(inv.alarmCnt, Inverter::MaxAlarmNum + 3u);
}
// -----------------------------------------------------------------------------
// Concurrency & Race Condition Stress Tests
// -----------------------------------------------------------------------------
TEST_F(HmInverterTest, ConcurrentRadioResetAndRequestPollingDoesNotCrash) {
    Inverter inv(kSerialHm2Ch);
    inv.setHeartbeat(Timer.getTimestamp());
    std::atomic stop {false};
    // Thread 1: repeatedly attaches and destroys Radio instances while weak_ptr is locked
    std::thread radioLifecycleThread([&] {
        while (!stop.load(std::memory_order_relaxed)) {
            auto r = std::make_shared<MockRadio>();
            inv.setRadio(r);
            std::this_thread::yield();
            r.reset();
        }
    });
    // Thread 2: continuously polls getNextRequests and send()
    std::thread pollingThread([&] {
        for (int i = 0; i < 2000; ++i) {
            auto req = inv.getNextRequests();
            if (req.first.first != HmPacketId::Undefined) {
                inv.send(req.first.first, req.first.second);
            }
        }
        stop.store(true, std::memory_order_relaxed);
    });
    pollingThread.join();
    radioLifecycleThread.join();
    // Verify inverter state remains valid after concurrent radio lifecycles
    EXPECT_TRUE(inv.isNotOff());
}
TEST_F(HmInverterTest, ConcurrentHeartbeatAcPowerAndAvailabilityStayConsistent) {
    Inverter inv(kSerialHm2Ch);
    std::atomic stop {false};
    std::thread writerThread([&] {
        for (uint32_t i = 1u; i <= 2000u; ++i) {
            Timer.setTimestamp(1000u + i);
            inv.setHeartbeat(Timer.getTimestamp());
            inv.setAcPower((i % 2u == 0u) ? 250.0f : 0.0f);
        }
        stop.store(true, std::memory_order_relaxed);
    });
    std::thread readerThread([&] {
        while (!stop.load(std::memory_order_relaxed)) {
            (void)inv.checkAvailable();
            (void)inv.checkProducing();
            auto st = inv.getStatus();
            EXPECT_NE(st, Inverter::InverterStatus::Standby);
        }
    });
    writerThread.join();
    readerThread.join();
}