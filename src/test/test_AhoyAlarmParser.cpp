//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>

#include <cstdint>
#include <thread>
#include <vector>

#include "hm/AhoyAlarmParser.hpp"
#include "hm/AhoyAlarmParser.cpp"

namespace {

constexpr uint32_t kTwelveHoursSec = 12u * 60u * 60u;

void appendEntry(std::vector<uint8_t>& buf, uint16_t wCode, uint16_t seqIdx, uint16_t startRaw, uint16_t endRaw) {
    buf.push_back(static_cast<uint8_t>((wCode >> 8) & 0xFFu));
    buf.push_back(static_cast<uint8_t>(wCode & 0xFFu));
    buf.push_back(static_cast<uint8_t>((seqIdx >> 8) & 0xFFu));
    buf.push_back(static_cast<uint8_t>(seqIdx & 0xFFu));
    buf.push_back(static_cast<uint8_t>((startRaw >> 8) & 0xFFu));
    buf.push_back(static_cast<uint8_t>(startRaw & 0xFFu));
    buf.push_back(static_cast<uint8_t>((endRaw >> 8) & 0xFFu));
    buf.push_back(static_cast<uint8_t>(endRaw & 0xFFu));

    // Pad with zeros in case AlarmDataLogEntryLength exceeds 8 bytes
    for (size_t i = 8u; i < AhoyLib::AlarmDataLogEntryLength; ++i) {
        buf.push_back(0x00u);
    }
}

} // namespace

class AhoyAlarmParserTest : public ::testing::Test {
    protected:
        void SetUp() override { entries_.clear(); }

        AhoyAlarmParser::AlarmCallback collectCallback() {
            return [this](AhoyAlarmParser::AlarmEntry entry) { entries_.push_back(entry); };
        }

        std::vector<AhoyAlarmParser::AlarmEntry> entries_;
};

TEST_F(AhoyAlarmParserTest, AlarmEntryConstructorsInitializeFieldsProperly) {
    AhoyAlarmParser::AlarmEntry defaultEntry;
    EXPECT_EQ(defaultEntry.id, 0u);
    EXPECT_EQ(defaultEntry.code, 0u);
    EXPECT_EQ(defaultEntry.seqIdx, 0u);
    EXPECT_EQ(defaultEntry.start, 0u);
    EXPECT_EQ(defaultEntry.end, 0u);

    AhoyAlarmParser::AlarmEntry customEntry(7u, 141u, 1000u, 2000u, 42u);
    EXPECT_EQ(customEntry.id, 7u);
    EXPECT_EQ(customEntry.code, 141u);
    EXPECT_EQ(customEntry.seqIdx, 42u);
    EXPECT_EQ(customEntry.start, 1000u);
    EXPECT_EQ(customEntry.end, 2000u);

    AhoyAlarmParser::AlarmEntry defaultSeqEntry(1u, 2u, 3u, 4u);
    EXPECT_EQ(defaultSeqEntry.seqIdx, 0u);
}

TEST_F(AhoyAlarmParserTest, ParseAlarmLogIgnoresEmptyOrTruncatedPayloads) {
    const uint8_t dummy[16] = {0u};

    AhoyAlarmParser::parseAlarmLog(dummy, 0u, collectCallback());
    EXPECT_TRUE(entries_.empty());

    AhoyAlarmParser::parseAlarmLog(dummy, 2u, collectCallback());
    EXPECT_TRUE(entries_.empty());

    // One byte short of a single complete entry after the 2-byte header
    const uint16_t incompleteLen = static_cast<uint16_t>(2u + AhoyLib::AlarmDataLogEntryLength - 1u);
    AhoyAlarmParser::parseAlarmLog(dummy, incompleteLen, collectCallback());
    EXPECT_TRUE(entries_.empty());
}

TEST_F(AhoyAlarmParserTest, ParseAlarmLogDecodesAmPmFlagsAndMultipleEntries) {
    std::vector<uint8_t> payload = {0xAAu, 0x55u}; // 2-byte header skipped by parser

    // Entry 0: AM start (bit 13 = 0), AM end (bit 12 = 0)
    appendEntry(payload, 0x008Du, 0x0001u, 3600u, 7200u); // code 141 (0x08D)

    // Entry 1: PM start (bit 13 = 1), AM end (bit 12 = 0)
    appendEntry(payload, static_cast<uint16_t>((1u << 13) | 0x0001u), 0x0002u, 100u, 200u);

    // Entry 2: AM start (bit 13 = 0), PM end (bit 12 = 1)
    appendEntry(payload, static_cast<uint16_t>((1u << 12) | 0x03E8u), 0x0003u, 500u, 600u);

    // Entry 3: PM start (bit 13 = 1), PM end (bit 12 = 1), upper unused bits set (0xC000)
    appendEntry(payload, static_cast<uint16_t>(0xF000u | 0x0FFFu), 0xFFFFu, 0xFFFFu, 0xFFFFu);

    // Trailing incomplete bytes must be ignored without out-of-bounds reads
    payload.push_back(0xFFu);
    payload.push_back(0xFFu);

    AhoyAlarmParser::parseAlarmLog(payload.data(), static_cast<uint16_t>(payload.size()), collectCallback());

    ASSERT_EQ(entries_.size(), 4u);

    EXPECT_EQ(entries_[0].id, 0u);
    EXPECT_EQ(entries_[0].code, 141u);
    EXPECT_EQ(entries_[0].seqIdx, 1u);
    EXPECT_EQ(entries_[0].start, 3600u);
    EXPECT_EQ(entries_[0].end, 7200u);

    EXPECT_EQ(entries_[1].code, 1u);
    EXPECT_EQ(entries_[1].seqIdx, 2u);
    EXPECT_EQ(entries_[1].start, 100u + kTwelveHoursSec);
    EXPECT_EQ(entries_[1].end, 200u);

    EXPECT_EQ(entries_[2].code, 1000u);
    EXPECT_EQ(entries_[2].seqIdx, 3u);
    EXPECT_EQ(entries_[2].start, 500u);
    EXPECT_EQ(entries_[2].end, 600u + kTwelveHoursSec);

    // Lower 12-bit mask (0x0FFF) and uint16_t max timestamp + 12h offset check
    EXPECT_EQ(entries_[3].code, 0x0FFFu);
    EXPECT_EQ(entries_[3].seqIdx, 0xFFFFu);
    EXPECT_EQ(entries_[3].start, 0xFFFFu + kTwelveHoursSec);
    EXPECT_EQ(entries_[3].end, 0xFFFFu + kTwelveHoursSec);
}

TEST_F(AhoyAlarmParserTest, GetAlarmStrReturnsExpectedStringsForAllStandardCodes) {
    struct TestCase {
            uint16_t code;
            const char* expected;
    };

    const TestCase cases[] = {{0u, "Unknown"},
                              {1u, "Inverter start"},
                              {2u, "Time calibration"},
                              {3u, "EEPROM reading and writing error during operation"},
                              {4u, "Offline"},
                              {5u, "Internal communication error (SCI, DSP-radio link)"},
                              {11u, "Grid voltage surge"},
                              {12u, "Grid voltage sharp drop"},
                              {13u, "Grid frequency mutation"},
                              {14u, "Grid phase mutation"},
                              {15u, "Grid transient fluctuation"},
                              {36u, "INV overvoltage or overcurrent"},
                              {46u, "FB-A: overcurrent"},
                              {47u, "FB-B: overcurrent"},
                              {48u, "FB-A: clamp overvoltage"},
                              {49u, "FB-B: clamp overvoltage"},
                              {50u, "FB-C: overcurrent"},
                              {51u, "FB-C: clamp overvoltage"},
                              {61u, "Calibration parameter error"},
                              {62u, "System configuration parameter error"},
                              {63u, "Abnormal power generation data"},
                              {71u, "Grid overvoltage load reduction (VW) function enable"},
                              {72u, "Power grid over-frequency load reduction (FW) function enable"},
                              {73u, "Over-temperature load reduction (TW) function enable"},
                              {74u, "Load reduction curve 2 function enable"},
                              {75u, "Load reduction curve 3 function enable"},
                              {95u, "PV-1: Module in suspected shadow"},
                              {96u, "PV-2: Module in suspected shadow"},
                              {97u, "PV-3: Module in suspected shadow"},
                              {98u, "PV-4: Module in suspected shadow"},
                              {121u, "Over temperature protection"},
                              {122u, "Microinverter is suspected of being stolen"},
                              {123u, "Locked by remote control"},
                              {124u, "Shut down by remote control"},
                              {125u, "Grid configuration parameter error"},
                              {126u, "EEPROM reading and writing error"},
                              {127u, "Firmware error"},
                              {128u, "Hardware configuration error"},
                              {129u, "Abnormal bias"},
                              {130u, "Offline"},
                              {141u, "Grid: Grid overvoltage"},
                              {142u, "Grid: 10 min value grid overvoltage"},
                              {143u, "Grid: Grid undervoltage"},
                              {144u, "Grid: Grid overfrequency"},
                              {145u, "Grid: Grid underfrequency"},
                              {146u, "Grid: Rapid grid frequency change rate"},
                              {147u, "Grid: Power grid outage"},
                              {148u, "Grid: Grid disconnection"},
                              {149u, "Grid: Island detected"},
                              {150u, "DCI exceeded"},
                              {151u, "Grid: Severe grid wave distortion"},
                              {171u, "Grid: Abnormal phase difference between phase to phase"},
                              {181u, "Abnormal insulation impedance"},
                              {182u, "Abnormal grounding"},
                              {205u, "MPPT-A: Input overvoltage"},
                              {206u, "MPPT-B: Input overvoltage"},
                              {207u, "MPPT-A: Input undervoltage"},
                              {208u, "MPPT-B: Input undervoltage"},
                              {209u, "PV-1: No input"},
                              {210u, "PV-2: No input"},
                              {211u, "PV-3: No input"},
                              {212u, "PV-4: No input"},
                              {213u, "MPPT-A: PV-1 & PV-2 abnormal wiring"},
                              {214u, "MPPT-B: PV-3 & PV-4 abnormal wiring"},
                              {220u, "PV-3: Input undervoltage"},
                              {222u, "PV-4: Input undervoltage"},
                              {223u, "Unknown - low Light"},
                              {301u, "FB-A: internal short circuit failure"},
                              {302u, "FB-B: internal short circuit failure"},
                              {303u, "FB-A: overcurrent protection failure"},
                              {304u, "FB-B: overcurrent protection failure"},
                              {305u, "FB-A: clamp circuit failure"},
                              {306u, "FB-B: clamp circuit failure"},
                              {307u, "INV power device failure"},
                              {308u, "INV overcurrent or overvoltage protection failure"},
                              {309u, "FB-C: internal short circuit failure"},
                              {312u, "FB-D: internal short circuit failure"},
                              {313u, "FB-D: overcurrent protection failure"},
                              {314u, "FB-D: clamp circuit failure"},
                              {5011u, "PV-1: MOSFET overcurrent (II)"},
                              {5012u, "PV-2: MOSFET overcurrent (II)"},
                              {5013u, "PV-3: MOSFET overcurrent (II)"},
                              {5014u, "PV-4: MOSFET overcurrent (II)"},
                              {5020u, "H-bridge MOSFET overcurrent or H-bridge overvoltage"},
                              {5041u, "PV-1: current overcurrent (II)"},
                              {5042u, "PV-2: current overcurrent (II)"},
                              {5043u, "PV-3: current overcurrent (II)"},
                              {5044u, "PV-4: current overcurrent (II)"},
                              {5051u, "PV Input 1 Overvoltage/Undervoltage"},
                              {5052u, "PV Input 2 Overvoltage/Undervoltage"},
                              {5053u, "PV Input 3 Overvoltage/Undervoltage"},
                              {5054u, "PV Input 4 Overvoltage/Undervoltage"},
                              {5060u, "Abnormal bias"},
                              {5070u, "Over temperature protection"},
                              {5080u, "Grid Overvoltage/Undervoltage"},
                              {5090u, "Grid Overfrequency/Underfrequency"},
                              {5100u, "Island detected"},
                              {5110u, "GFDI"},
                              {5120u, "EEPROM reading and writing error"},
                              {5141u, "FB clamp overvoltage"},
                              {5142u, "FB clamp overvoltage"},
                              {5143u, "FB clamp overvoltage"},
                              {5144u, "FB clamp overvoltage"},
                              {5150u, "10 min value grid overvoltage"},
                              {5160u, "Grid transient fluctuation"},
                              {5200u, "Firmware error"},
                              {8310u, "Shut down by remote control"},
                              {8320u, "Locked by remote control"},
                              {9000u, "Microinverter is suspected of being stolen"},
                              {65535u, "Unknown"}};
    for (const auto& tc : cases) {
        EXPECT_STREQ(AhoyAlarmParser::getAlarmStr(tc.code).c_str(), tc.expected) << "Failed for code: " << tc.code;
    }
}
TEST_F(AhoyAlarmParserTest, GetAlarmStrHandlesGenerationSpecificOverrides) {
    struct GenTestCase {
            uint16_t code;
            const char* nonHmtExpected;
            const char* hmtExpected;
    };
    const GenTestCase genCases[] = {{215u, "PV-1: Input overvoltage", "MPPT-C: Input overvoltage"},
                                    {216u, "PV-1: Input undervoltage", "MPPT-C: Input undervoltage"},
                                    {217u, "PV-2: Input overvoltage", "PV-5: No input"},
                                    {218u, "PV-2: Input undervoltage", "PV-6: No input"},
                                    {219u, "PV-3: Input overvoltage", "MPPT-C: PV-5 & PV-6 abnormal wiring"},
                                    {221u, "PV-4: Input overvoltage", "Abnormal wiring of grid neutral line"},
                                    {310u, "Hardware error code 310", "FB-C: overcurrent protection failure"},
                                    {311u, "Hardware error code 311", "FB-C: clamp circuit failure"}};
    for (const auto& tc : genCases) {
        EXPECT_STREQ(AhoyAlarmParser::getAlarmStr(tc.code, AhoyLib::Generation::UNKOWN).c_str(), tc.nonHmtExpected);
        EXPECT_STREQ(AhoyAlarmParser::getAlarmStr(tc.code, AhoyLib::Generation::HM).c_str(), tc.nonHmtExpected);
        EXPECT_STREQ(AhoyAlarmParser::getAlarmStr(tc.code, AhoyLib::Generation::HMT).c_str(), tc.hmtExpected);
    }
}

TEST_F(AhoyAlarmParserTest, ConcurrentCallsAreThreadSafe) {
    // Verify stateless reentrancy across concurrent threads without shared mutable state
    std::vector<uint8_t> payload = {0x00u, 0x00u};
    appendEntry(payload, static_cast<uint16_t>((1u << 13) | 141u), 10u, 120u, 240u);
    appendEntry(payload, 215u, 11u, 300u, 400u);

    constexpr size_t kNumThreads = 4u;
    constexpr size_t kIterations = 250u;
    std::vector<std::thread> workers;
    workers.reserve(kNumThreads);

    for (size_t t = 0u; t < kNumThreads; ++t) {
        workers.emplace_back([&payload]() {
            for (size_t i = 0u; i < kIterations; ++i) {
                std::vector<AhoyAlarmParser::AlarmEntry> localEntries;
                AhoyAlarmParser::parseAlarmLog(
                    payload.data(), static_cast<uint16_t>(payload.size()),
                    [&localEntries](AhoyAlarmParser::AlarmEntry entry) { localEntries.push_back(entry); });

                ASSERT_EQ(localEntries.size(), 2u);
                EXPECT_EQ(localEntries[0].code, 141u);
                EXPECT_STREQ(AhoyAlarmParser::getAlarmStr(localEntries[0].code).c_str(), "Grid: Grid overvoltage");
                EXPECT_STREQ(AhoyAlarmParser::getAlarmStr(localEntries[1].code, AhoyLib::Generation::HMT).c_str(),
                             "MPPT-C: Input overvoltage");
            }
        });
    }

    for (auto& worker : workers) {
        worker.join();
    }
}