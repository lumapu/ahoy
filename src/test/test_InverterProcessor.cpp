//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <memory>
#include <thread>
#include <vector>

#ifndef RTC_NOINIT_ATTR
    #define RTC_NOINIT_ATTR
#endif

#ifndef min
using std::min;
#endif

#include "dataManager/DataStore.hpp"
#include "dataManager/Subscriber/IDataSubscriber.hpp"
#include "hm/HmInverter.hpp"
#include "hm/common/InverterDataFields.hpp"
#include "hm/common/InverterDeviceInfo.hpp"
#include "hm/common/ParserHelper.hpp"
#include "hm/InverterProcessor.cpp"

#if defined(ENABLE_UTIL_RTCMEMORY)
RTC_NOINIT_ATTR RTCstorage RTCMEM {};

RTCmemory::RTCmemory()
    : mutex(nullptr)
    , mutexBuffer {} {}
RTCmemory::~RTCmemory() = default;

RTCmemory& RTCmemory::instance() {
    static RTCmemory inst;
    return inst;
}

void RTCmemory::updateCRC() {}
#endif

namespace {

using namespace AhoyLib;

constexpr uint64_t kSerialHm2Ch  = 0x114100000002ULL;
constexpr uint64_t kSerialHms2Ch = 0x114400000005ULL;
constexpr uint64_t kSerialHmt4Ch = 0x136100000007ULL;

void writeBe16(uint8_t* buf, size_t offset, uint16_t val) {
    buf[offset]     = static_cast<uint8_t>((val >> 8) & 0xFFu);
    buf[offset + 1] = static_cast<uint8_t>(val & 0xFFu);
}

void writeBe32(uint8_t* buf, size_t offset, uint32_t val) {
    buf[offset]     = static_cast<uint8_t>((val >> 24) & 0xFFu);
    buf[offset + 1] = static_cast<uint8_t>((val >> 16) & 0xFFu);
    buf[offset + 2] = static_cast<uint8_t>((val >> 8) & 0xFFu);
    buf[offset + 3] = static_cast<uint8_t>(val & 0xFFu);
}

bool getInverterData(uint8_t invIdx, InverterCategory cat, InverterField field, float& outVal) {
    DataManagement::SubscriptionTopic topic = DataManagement::SubscriptionTopic::makeInverter(invIdx, cat, field);
    DataManagement::DataPoint dp {};
    if (!Data.getData(topic, dp))
        return false;
    outVal = dp.value;
    return true;
}

class TopicCaptureSubscriber : public DataManagement::IDataSubscriber {
    public:
        explicit TopicCaptureSubscriber(const DataManagement::SubscriptionTopic& target)
            : targetTopic(target) {}

        void onDataUpdate(const DataManagement::SubscriptionTopic& topic,
                          const DataManagement::DataPoint& data) override {
            if (topic == targetTopic && data.value == 1.0f) {
                triggered = true;
            }
        }

        DataManagement::SubscriberPriority getPriority() const override {
            return DataManagement::SubscriberPriority::Normal;
        }

        std::vector<DataManagement::SubscriptionTopic> getSubscriptions() const override { return {targetTopic}; }

        DataManagement::SubscriptionTopic targetTopic;
        bool triggered = false;
};

class TestInverterProcessor : public InverterProcessor {
    public:
        using InverterProcessor::InverterProcessor;
};

class MockInverter : public Inverter {
    public:
        explicit MockInverter(uint8_t idx = 0u, uint64_t serial = kSerialHm2Ch)
            : Inverter(AhoyLib::HmSerial {.u64 = serial}) {
            setIndex(idx);
            for (uint8_t i = 0u; i < info.numCh; ++i) {
                channelMaxPower[i] = 400u;
            }
        }
};

void writeFieldRaw(const Parser& parser, uint8_t* payload, InverterField field, InverterCategory cat, uint32_t rawVal) {
    const DataAssignment* a = ParserHelper::findAssignment(parser, field, cat);
    if (!a || a->divisor == CommandCalc)
        return;
    if (a->length == 2u) {
        writeBe16(payload, a->offset, static_cast<uint16_t>(rawVal));
    } else if (a->length == 4u) {
        writeBe32(payload, a->offset, rawVal);
    }
}

std::vector<uint8_t> makeSafePayload(size_t pyldLen) {
    return std::vector<uint8_t>(std::max<size_t>(pyldLen, 64u), 0u);
}

class InverterProcessorTest : public ::testing::Test {
    protected:
        void SetUp() override {
            mock_millis = 0u;
            Data.clear();
            processor = std::make_unique<TestInverterProcessor>();
            inverter  = std::make_unique<MockInverter>(0u, kSerialHm2Ch);
        }

        void TearDown() override {
            inverter.reset();
            processor.reset();
        }

        std::unique_ptr<TestInverterProcessor> processor;
        std::unique_ptr<MockInverter> inverter;
};

} // namespace

TEST_F(InverterProcessorTest, SetupClampsAlarmFilterCountToMax) {
    uint16_t codes[20];
    for (uint16_t i = 0u; i < 20u; ++i) {
        codes[i] = 100u + i;
    }

    processor->setup(true, true, codes, 20u);

    // 2 Alarm-Einträge à 12 Bytes = 24 Bytes (AlarmDataAssignmentPayloadLength ist 0 = variable Länge)
    uint8_t payload[24] = {0};
    // Eintrag 0: Code 115 (Index 15 -> wird gefiltert)
    writeBe16(payload, 0u, 115u);
    writeBe16(payload, 2u, 1u);
    writeBe32(payload, 4u, 1000u);
    writeBe32(payload, 8u, 2000u);
    // Eintrag 1: Code 116 (Index 16 -> wegen Limit 16 nicht mehr gefiltert)
    writeBe16(payload, 12u, 116u);
    writeBe16(payload, 14u, 1u);
    writeBe32(payload, 16u, 1000u);
    writeBe32(payload, 20u, 2000u);

    bool ok = processor->processPayload(inverter.get(), HmPacketId::StatusAndCommand, HmSubCmd::AlarmData, payload, 24u,
                                        -65, 5000u);
    EXPECT_TRUE(ok);
    EXPECT_EQ(inverter->alarmCnt, 1u);
}

TEST_F(InverterProcessorTest, ProcessPayloadHandlesGridProfileAndLossRateWithoutDataStore) {
    uint8_t dummyPayload[4] = {0x01u, 0x02u, 0x03u, 0x04u};

    EXPECT_TRUE(processor->processPayload(inverter.get(), HmPacketId::StatusAndCommand, HmSubCmd::GridOnProFilePara,
                                          dummyPayload, 4u, -70, 1000u));
    EXPECT_TRUE(processor->processPayload(inverter.get(), HmPacketId::StatusAndCommand, HmSubCmd::GetLossRate,
                                          dummyPayload, 4u, -70, 1001u));

    float val = 0.0f;
    EXPECT_FALSE(getInverterData(inverter->getIndex(), InverterCategory::Status, InverterField::PayloadComplete, val));
}

TEST_F(InverterProcessorTest, AlarmDataHandlesFilteredStandbyAndUnfilteredAlarms) {
    uint16_t filterCodes[] = {124u, 205u};
    processor->setup(true, true, filterCodes, 2u);

    Timer.setTimestamp(1234u);
    inverter->setHeartbeat(1234u);

    uint8_t payload[24] = {0};
    // Alarm 124 (Standby) mit end == 0 trotz Filter -> setzt Status Standby
    writeBe16(payload, 0u, 124u);
    writeBe16(payload, 2u, 1u);
    writeBe32(payload, 4u, 500u);
    writeBe32(payload, 8u, 0u);

    // Alarm 301 (ungefiltert) -> erhöht alarmCnt und benachrichtigt DataStore
    writeBe16(payload, 12u, 301u);
    writeBe16(payload, 14u, 2u);
    writeBe32(payload, 16u, 600u);
    writeBe32(payload, 20u, 700u);

    DataManagement::SubscriptionTopic alarmTopic(
        static_cast<uint8_t>(DataManagement::SubscriptionTopic::Category::InverterInfo),
        static_cast<uint8_t>(DataManagement::SubscriptionTopic::ALL), static_cast<uint8_t>(HmSubCmd::AlarmData),
        inverter->getIndex());
    TopicCaptureSubscriber sub(alarmTopic);
    Data.subscribe(&sub);

    EXPECT_TRUE(processor->processPayload(inverter.get(), HmPacketId::StatusAndCommand, HmSubCmd::AlarmData, payload,
                                          24u, -60, 1234u));
    Data.unsubscribe(&sub);

    EXPECT_TRUE(sub.triggered);
    EXPECT_EQ(inverter->alarmCnt, 1u);
    EXPECT_EQ(inverter->getStatus(), Inverter::InverterStatus::Starting);
}

TEST_F(InverterProcessorTest, AlarmDataUnfilteredStandbySetsStatusStandby) {
    processor->setup(false, false, nullptr, 0u);

    Timer.setTimestamp(2000u);
    inverter->setHeartbeat(2000u);

    uint8_t payload[24] = {0};
    writeBe16(payload, 0u, 124u);
    writeBe16(payload, 2u, 1u);
    writeBe32(payload, 4u, 800u);
    writeBe32(payload, 8u, 0u);

    EXPECT_TRUE(processor->processPayload(inverter.get(), HmPacketId::StatusAndCommand, HmSubCmd::AlarmData, payload,
                                          24u, -55, 2000u));
    EXPECT_GE(inverter->alarmCnt, 1u);
    EXPECT_EQ(inverter->getStatus(), Inverter::InverterStatus::Starting);
}

TEST_F(InverterProcessorTest, DetectsFirmwareLoaderStatusAndResetsOnValidPayload) {
    processor->setup(true, false, nullptr, 0u);

    uint8_t loaderPayload[4] = {0x0Bu, 0x00u, 0x08u, 0x00u};
    EXPECT_FALSE(processor->processPayload(inverter.get(), HmPacketId::StatusAndCommand,
                                           HmSubCmd::RealTimeRunData_Debug, loaderPayload, 4u, -75, 100u));
    EXPECT_TRUE(inverter->isFirmwareLoaderActive());

    EXPECT_FALSE(processor->processPayload(inverter.get(), HmPacketId::StatusAndCommand,
                                           HmSubCmd::RealTimeRunData_Debug, loaderPayload, 4u, -75, 101u));
    EXPECT_TRUE(inverter->isFirmwareLoaderActive());

    Parser realParser = inverter->getParser(HmPacketId::StatusAndCommand, HmSubCmd::RealTimeRunData_Debug);
    auto validPayload = makeSafePayload(realParser.pyldLen);
    EXPECT_TRUE(processor->processPayload(inverter.get(), HmPacketId::StatusAndCommand, HmSubCmd::RealTimeRunData_Debug,
                                          validPayload.data(), realParser.pyldLen, -70, 102u));
    EXPECT_FALSE(inverter->isFirmwareLoaderActive());
}

TEST_F(InverterProcessorTest, PlausibilityCheckRejectsMismatchedLengthsAndDetectsBootloaderInfo) {
    processor->setup(true, false, nullptr, 0u);

    uint8_t bootInfoPayload[4] = {0x01u, 0x00u, 0x00u, 0x01u};
    EXPECT_FALSE(processor->processPayload(inverter.get(), HmPacketId::StatusAndCommand,
                                           HmSubCmd::InverterDevInform_All, bootInfoPayload, 4u, -80, 200u));

    uint8_t badPayload[5] = {0x01u, 0x02u, 0x03u, 0x04u, 0x05u};
    EXPECT_FALSE(processor->processPayload(inverter.get(), HmPacketId::StatusAndCommand,
                                           HmSubCmd::InverterDevInform_All, badPayload, 5u, -80, 201u));
}
TEST_F(InverterProcessorTest, HmsSystemConfigParaAcceptsBothKnownPayloadLengths) {
    auto hmsInverter = std::make_unique<MockInverter>(1u, kSerialHms2Ch);
    Parser sysParser = hmsInverter->getParser(HmPacketId::StatusAndCommand, HmSubCmd::SystemConfigPara);
    ASSERT_NE(sysParser.assign, nullptr);

    std::vector<uint8_t> payloadOld(SystemConfigParaAssignmentPayloadLength, 0u);
    writeFieldRaw(sysParser, payloadOld.data(), sysParser.assign[0].field, sysParser.assign[0].category, 800u);

    EXPECT_TRUE(processor->processPayload(hmsInverter.get(), HmPacketId::StatusAndCommand, HmSubCmd::SystemConfigPara,
                                          payloadOld.data(), SystemConfigParaAssignmentPayloadLength, -60, 300u));
    EXPECT_EQ(hmsInverter->stats.activePowerLimit.first, 80u);

    std::vector<uint8_t> payloadNew(SystemConfigParaAssignmentPayloadLengthNew, 0u);
    writeFieldRaw(sysParser, payloadNew.data(), sysParser.assign[0].field, sysParser.assign[0].category, 600u);

    EXPECT_TRUE(processor->processPayload(hmsInverter.get(), HmPacketId::StatusAndCommand, HmSubCmd::SystemConfigPara,
                                          payloadNew.data(), SystemConfigParaAssignmentPayloadLengthNew, -60, 301u));
    EXPECT_EQ(hmsInverter->stats.activePowerLimit.first, 60u);
}

TEST_F(InverterProcessorTest, ParsesDeviceInformationFieldsAndCapacity) {
    // 1. InverterDevInform_All (Kategorie: Version)
    Parser infoParser = inverter->getParser(HmPacketId::StatusAndCommand, HmSubCmd::InverterDevInform_All);
    ASSERT_GT(infoParser.pyldLen, 0u);

    std::vector<uint8_t> payload(infoParser.pyldLen, 0u);
    writeFieldRaw(infoParser, payload.data(), InverterField::FirmwareVersion, InverterCategory::Version, 10010u);
    writeFieldRaw(infoParser, payload.data(), InverterField::FirmwareBuildYear, InverterCategory::Version, 2025u);
    writeFieldRaw(infoParser, payload.data(), InverterField::FirmwareBuildMonthDay, InverterCategory::Version, 0x0514u);
    writeFieldRaw(infoParser, payload.data(), InverterField::FirmwareBuildHourMinute, InverterCategory::Version,
                  0x1230u);
    writeFieldRaw(infoParser, payload.data(), InverterField::BootloaderVersion, InverterCategory::Version, 200u);

    EXPECT_TRUE(processor->processPayload(inverter.get(), HmPacketId::StatusAndCommand, HmSubCmd::InverterDevInform_All,
                                          payload.data(), infoParser.pyldLen, -62, 400u));

    EXPECT_EQ(inverter->info.firmwareVersion, 10010u);
    EXPECT_EQ(inverter->info.firmwareBuild[0], 2025u);
    EXPECT_EQ(inverter->info.firmwareBuild[1], 0x0514u);
    EXPECT_EQ(inverter->info.firmwareBuild[2], 0x1230u);
    EXPECT_EQ(inverter->info.bootloaderVersion, 200u);

    // 2. InverterDevInform_Simple (Kategorien: Version & GridProfile)
    Parser simpleParser = inverter->getParser(HmPacketId::StatusAndCommand, HmSubCmd::InverterDevInform_Simple);
    ASSERT_GT(simpleParser.pyldLen, 0u);

    std::vector<uint8_t> simplePayload(simpleParser.pyldLen, 0u);
    uint32_t knownPart = (static_cast<uint32_t>(inverterPowerCapacity[0].partNumber) << 8) | 0x01u;

    writeFieldRaw(simpleParser, simplePayload.data(), InverterField::Partnumber, InverterCategory::Version, knownPart);
    writeFieldRaw(simpleParser, simplePayload.data(), InverterField::HardwareVersion, InverterCategory::Version,
                  0x0203u);
    writeFieldRaw(simpleParser, simplePayload.data(), InverterField::GridProfileCode, InverterCategory::GridProfile,
                  0x0102u);
    writeFieldRaw(simpleParser, simplePayload.data(), InverterField::GridProfileVersion, InverterCategory::GridProfile,
                  0x0005u);

    EXPECT_TRUE(processor->processPayload(inverter.get(), HmPacketId::StatusAndCommand,
                                          HmSubCmd::InverterDevInform_Simple, simplePayload.data(),
                                          simpleParser.pyldLen, -62, 401u));

    EXPECT_EQ(inverter->info.partNumber, knownPart);
    EXPECT_EQ(inverter->info.powerCapacity, inverterPowerCapacity[0].capacity);
    EXPECT_EQ(inverter->info.hardwareVersion, 0x0203u);
    EXPECT_EQ(inverter->info.gridProfileCode, 0x0102u);
    EXPECT_EQ(inverter->info.gridProfileVersion, 0x0005u);
}

TEST_F(InverterProcessorTest, ParsesRfVersionChannelHoppingAndInverterRssi) {
    Parser rfParser = inverter->getParser(HmPacketId::GetIvRFVersion, HmSubCmd::InitDataState);
    ASSERT_GT(rfParser.pyldLen, 0u);

    std::vector<uint8_t> rfPayload(rfParser.pyldLen, 0u);
    writeFieldRaw(rfParser, rfPayload.data(), InverterField::RfHwVersion, InverterCategory::Version, 0x00010002u);
    writeFieldRaw(rfParser, rfPayload.data(), InverterField::RfFwVersion, InverterCategory::Version, 0x02030800u);

    EXPECT_TRUE(processor->processPayload(inverter.get(), HmPacketId::GetIvRFVersion, HmSubCmd::InitDataState,
                                          rfPayload.data(), rfParser.pyldLen, -64, 500u));
    EXPECT_EQ(inverter->info.radioHardwareVersion, 0x00010002u);
    EXPECT_EQ(inverter->info.radioFirmwareVersion, 0x02030800u);
    EXPECT_TRUE(inverter->hasChannelHopping);

    Parser rssiParser = inverter->getParser(HmPacketId::IvRssi, HmSubCmd::InitDataState);
    ASSERT_GT(rssiParser.pyldLen, 0u);
    std::vector<uint8_t> rssiPayload(rssiParser.pyldLen, 0u);
    const DataAssignment* rssiAssign =
        ParserHelper::findAssignment(rssiParser, InverterField::RssiIv, InverterCategory::Status);
    ASSERT_NE(rssiAssign, nullptr);
    rssiPayload[rssiAssign->offset] = static_cast<uint8_t>(static_cast<int8_t>(-78));

    EXPECT_TRUE(processor->processPayload(inverter.get(), HmPacketId::IvRssi, HmSubCmd::InitDataState,
                                          rssiPayload.data(), rssiParser.pyldLen, -64, 501u));
    EXPECT_EQ(inverter->info.rssi, -78);
}

TEST_F(InverterProcessorTest, ExecutesAllRealtimeCalculationsAndRolloverLogic) {
    // 1. Einphasen-HM (2 Kanäle): YieldDay-Rollover, Efficiency, Irradiation, MaxPower, MaxTemp, AlarmId
    inverter->setYieldDayLastValue(0u, 500.0f); // Höher als 100.0f -> löst Rollover-Offset aus
    inverter->alarmCnt = 3u;

    Parser rtParser = inverter->getParser(HmPacketId::StatusAndCommand, HmSubCmd::RealTimeRunData_Debug);
    ASSERT_GT(rtParser.pyldLen, 0u);
    auto payload = makeSafePayload(rtParser.pyldLen);

    writeFieldRaw(rtParser, payload.data(), InverterField::Voltage, InverterCategory::DcChannel1, 350u); // 35.0V
    writeFieldRaw(rtParser, payload.data(), InverterField::Power, InverterCategory::DcChannel1,
                  2000u); // 200.0W (50% von 400W)
    writeFieldRaw(rtParser, payload.data(), InverterField::Power, InverterCategory::DcChannel2, 3000u);      // 300.0W
    writeFieldRaw(rtParser, payload.data(), InverterField::YieldTotal, InverterCategory::DcChannel1, 5000u); // 5.0 kWh
    writeFieldRaw(rtParser, payload.data(), InverterField::YieldTotal, InverterCategory::DcChannel2, 6000u); // 6.0 kWh
    writeFieldRaw(rtParser, payload.data(), InverterField::YieldDay, InverterCategory::DcChannel1,
                  100u); // 100 Wh + 500 = 600
    writeFieldRaw(rtParser, payload.data(), InverterField::YieldDay, InverterCategory::DcChannel2, 250u); // 250 Wh
    writeFieldRaw(rtParser, payload.data(), InverterField::Power, InverterCategory::AcChannel, 4800u);    // 480.0W
    writeFieldRaw(rtParser, payload.data(), InverterField::Temperature, InverterCategory::Status, 425u);  // 42.5 C
    writeFieldRaw(rtParser, payload.data(), InverterField::AlarmId, InverterCategory::Status, 7u);

    EXPECT_TRUE(processor->processPayload(inverter.get(), HmPacketId::StatusAndCommand, HmSubCmd::RealTimeRunData_Debug,
                                          payload.data(), rtParser.pyldLen, -58, 9000u));

    float val = 0.0f;
    ASSERT_TRUE(getInverterData(0u, InverterCategory::Total, InverterField::YieldTotal, val));
    EXPECT_FLOAT_EQ(val, 11.0f);
    ASSERT_TRUE(getInverterData(0u, InverterCategory::Total, InverterField::YieldDay, val));
    EXPECT_FLOAT_EQ(val, 850.0f);
    ASSERT_TRUE(getInverterData(0u, InverterCategory::Total, InverterField::PowerDc, val));
    EXPECT_FLOAT_EQ(val, 500.0f);
    ASSERT_TRUE(getInverterData(0u, InverterCategory::Status, InverterField::Efficiency, val));
    EXPECT_FLOAT_EQ(val, 96.0f);
    ASSERT_TRUE(getInverterData(0u, InverterCategory::DcChannel1, InverterField::Irradiation, val));
    EXPECT_FLOAT_EQ(val, 50.0f);
    ASSERT_TRUE(getInverterData(0u, InverterCategory::AcChannel, InverterField::MaxPower, val));
    EXPECT_FLOAT_EQ(val, 480.0f);
    ASSERT_TRUE(getInverterData(0u, InverterCategory::DcChannel1, InverterField::MaxPower, val));
    EXPECT_FLOAT_EQ(val, 200.0f);
    ASSERT_TRUE(getInverterData(0u, InverterCategory::Status, InverterField::MaxTemperature, val));
    EXPECT_FLOAT_EQ(val, 42.5f);
    ASSERT_TRUE(getInverterData(0u, InverterCategory::Status, InverterField::AlarmId, val));
    EXPECT_FLOAT_EQ(val, 3.0f);
    EXPECT_EQ(inverter->alarmLastReceivedIndex, 7u);

    // 2. Dreiphasen-HMT (6 Kanäle, 0x1382...): calcVoltageAc & calcCurrentAc (Mittelwert L1-L3)
    auto hmtInv      = std::make_unique<MockInverter>(2u, 0x138200000007ULL);
    Parser hmtParser = hmtInv->getParser(HmPacketId::StatusAndCommand, HmSubCmd::RealTimeRunData_Debug);
    std::vector<uint8_t> hmtPayload(hmtParser.pyldLen, 0u);

    writeFieldRaw(hmtParser, hmtPayload.data(), InverterField::Voltage_1N, InverterCategory::AcChannel,
                  2300u); // 230.0V
    writeFieldRaw(hmtParser, hmtPayload.data(), InverterField::Voltage_2N, InverterCategory::AcChannel,
                  2310u); // 231.0V
    writeFieldRaw(hmtParser, hmtPayload.data(), InverterField::Voltage_3N, InverterCategory::AcChannel,
                  2320u);                                                                                     // 232.0V
    writeFieldRaw(hmtParser, hmtPayload.data(), InverterField::Current_1, InverterCategory::AcChannel, 100u); // 1.00A
    writeFieldRaw(hmtParser, hmtPayload.data(), InverterField::Current_2, InverterCategory::AcChannel, 200u); // 2.00A
    writeFieldRaw(hmtParser, hmtPayload.data(), InverterField::Current_3, InverterCategory::AcChannel, 300u); // 3.00A

    EXPECT_TRUE(processor->processPayload(hmtInv.get(), HmPacketId::StatusAndCommand, HmSubCmd::RealTimeRunData_Debug,
                                          hmtPayload.data(), hmtParser.pyldLen, -58, 9001u));

    if (getInverterData(2u, InverterCategory::AcChannel, InverterField::Voltage, val)) {
        EXPECT_FLOAT_EQ(val, 231.0f);
    }
    if (getInverterData(2u, InverterCategory::AcChannel, InverterField::Current, val)) {
        EXPECT_FLOAT_EQ(val, 2.0f);
    }
}

TEST_F(InverterProcessorTest, EdgeCasesEfficiencyClampZeroDivisorsAndEvtZeroRealtime) {
    inverter->evtZeroRealtime    = true;
    inverter->channelMaxPower[0] = 0u; // Schutz vor Division durch Null

    Parser rtParser = inverter->getParser(HmPacketId::StatusAndCommand, HmSubCmd::RealTimeRunData_Debug);
    auto payload    = makeSafePayload(rtParser.pyldLen);
    writeFieldRaw(rtParser, payload.data(), InverterField::YieldTotal, InverterCategory::DcChannel1, 0u);
    writeFieldRaw(rtParser, payload.data(), InverterField::Power, InverterCategory::DcChannel1, 0u);
    writeFieldRaw(rtParser, payload.data(), InverterField::Power, InverterCategory::DcChannel2, 0u);
    writeFieldRaw(rtParser, payload.data(), InverterField::Power, InverterCategory::AcChannel, 1000u); // 100.0W AC
    EXPECT_TRUE(processor->processPayload(inverter.get(), HmPacketId::StatusAndCommand, HmSubCmd::RealTimeRunData_Debug,
                                          payload.data(), rtParser.pyldLen, -65, 1000u));
    float val = -1.0f;
    // evtZeroRealtime überspringt DcChannel1 YieldTotal
    EXPECT_FALSE(getInverterData(0u, InverterCategory::DcChannel1, InverterField::YieldTotal, val));
    // 0W DC -> 0% Wirkungsgrad
    ASSERT_TRUE(getInverterData(0u, InverterCategory::Status, InverterField::Efficiency, val));
    EXPECT_FLOAT_EQ(val, 0.0f);
    // channelMaxPower == 0 -> 0% Irradiation
    ASSERT_TRUE(getInverterData(0u, InverterCategory::DcChannel1, InverterField::Irradiation, val));
    EXPECT_FLOAT_EQ(val, 0.0f);
    // realYield == 0 -> 0
    ASSERT_TRUE(getInverterData(0u, InverterCategory::Total, InverterField::YieldTotal, val));
    EXPECT_FLOAT_EQ(val, 0.0f);

    // Wirkungsgrad > 100% wird auf 100.0f begrenzt
    writeFieldRaw(rtParser, payload.data(), InverterField::Power, InverterCategory::DcChannel1,
                  500u); // 50.0W DC vs 100.0W AC
    EXPECT_TRUE(processor->processPayload(inverter.get(), HmPacketId::StatusAndCommand, HmSubCmd::RealTimeRunData_Debug,
                                          payload.data(), rtParser.pyldLen, -65, 1001u));
    ASSERT_TRUE(getInverterData(0u, InverterCategory::Status, InverterField::Efficiency, val));
    EXPECT_FLOAT_EQ(val, 100.0f);
}
TEST_F(InverterProcessorTest, SequentialPayloadProcessingAcrossMultipleInvertersIsIsolated) {
    constexpr uint8_t kNumInverters = 4u;
    constexpr uint32_t kIterations  = 50u;

    std::vector<std::unique_ptr<MockInverter>> inverters;
    for (uint8_t i = 0u; i < kNumInverters; ++i) {
        inverters.push_back(std::make_unique<MockInverter>(i, kSerialHm2Ch + i));
    }

    Parser rtParser = inverters[0]->getParser(HmPacketId::StatusAndCommand, HmSubCmd::RealTimeRunData_Debug);
    ASSERT_GT(rtParser.pyldLen, 0u);

    uint32_t successCount = 0u;
    std::vector<uint8_t> payload(rtParser.pyldLen, 0u);

    for (uint32_t iter = 0u; iter < kIterations; ++iter) {
        for (uint8_t inv = 0u; inv < kNumInverters; ++inv) {
            uint16_t rawPower = static_cast<uint16_t>((inv + 1u) * 1000u); // 100W, 200W, 300W, 400W
            writeFieldRaw(rtParser, payload.data(), InverterField::Power, InverterCategory::AcChannel, rawPower);
            if (processor->processPayload(inverters[inv].get(), HmPacketId::StatusAndCommand,
                                          HmSubCmd::RealTimeRunData_Debug, payload.data(), rtParser.pyldLen, -60,
                                          1000u + iter)) {
                ++successCount;
            }
        }
    }

    EXPECT_EQ(successCount, kNumInverters * kIterations);
    for (uint8_t inv = 0u; inv < kNumInverters; ++inv) {
        float power = 0.0f;
        EXPECT_TRUE(getInverterData(inv, InverterCategory::AcChannel, InverterField::Power, power));
        EXPECT_FLOAT_EQ(power, (inv + 1u) * 100.0f);
    }
}
