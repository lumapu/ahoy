//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>

#include <atomic>
#include <cstdint>
#include <thread>
#include <vector>

#include "hm/AhoyInverterInfo.hpp"
#include "hm/AhoyInverterInfo.cpp"

extern uint32_t mock_millis;
extern uint32_t mock_micros;
extern int64_t mock_esp_timer_us;

namespace {
AhoyLib::HmSerial makeSerial(uint8_t b5, uint8_t b4, uint8_t b3, uint8_t b2, uint8_t b1, uint8_t b0) {
    AhoyLib::HmSerial serial {};
    serial.b[5] = b5;
    serial.b[4] = b4;
    serial.b[3] = b3;
    serial.b[2] = b2;
    serial.b[1] = b1;
    serial.b[0] = b0;
    return serial;
}

class AhoyInverterInfoTest : public ::testing::Test {
    protected:
        void SetUp() override {
            mock_millis = 0u;
            mock_micros = 0u;
            mock_esp_timer_us = 0;
        }
};

}  // namespace

TEST_F(AhoyInverterInfoTest, InitializesDefaultMetadataAndRadioIdMapping) {
    const AhoyLib::HmSerial serial = makeSerial(0x00u, 0x00u, 0x12u, 0x34u, 0x56u, 0x78u);
    const AhoyLib::AhoyInverterInfo info(serial);

    EXPECT_EQ(info.serial.b[5], 0x00u);
    EXPECT_EQ(info.serial.b[4], 0x00u);
    EXPECT_EQ(info.serial.b[3], 0x12u);
    EXPECT_EQ(info.serial.b[2], 0x34u);
    EXPECT_EQ(info.serial.b[1], 0x56u);
    EXPECT_EQ(info.serial.b[0], 0x78u);

    // radioId maps serial bytes [0..3] to [4..1] and sets byte [0] to 0x01
    EXPECT_EQ(info.radioId.b[4], 0x78u);
    EXPECT_EQ(info.radioId.b[3], 0x56u);
    EXPECT_EQ(info.radioId.b[2], 0x34u);
    EXPECT_EQ(info.radioId.b[1], 0x12u);
    EXPECT_EQ(info.radioId.b[0], 0x01u);

    EXPECT_EQ(info.generation, AhoyLib::Generation::UNKOWN);
    EXPECT_EQ(info.numCh, 0u);
    EXPECT_EQ(info.rssi, -128);
    EXPECT_EQ(info.firmwareVersion, 0u);
    EXPECT_EQ(info.firmwareBuild[0], 0u);
    EXPECT_EQ(info.firmwareBuild[1], 0u);
    EXPECT_EQ(info.firmwareBuild[2], 0u);
    EXPECT_EQ(info.bootloaderVersion, 0u);
    EXPECT_EQ(info.partNumber, 0u);
    EXPECT_EQ(info.hardwareVersion, 0u);
    EXPECT_EQ(info.gridProfileCode, 0u);
    EXPECT_EQ(info.gridProfileVersion, 0u);
    EXPECT_EQ(info.powerCapacity, 0u);
    EXPECT_EQ(info.radioHardwareVersion, 0u);
    EXPECT_EQ(info.radioFirmwareVersion, 0u);
}

TEST_F(AhoyInverterInfoTest, DetectsGenerationForPrefix0x10MiAndSpecialHm) {
    // Low nibble 0x02 maps to HM (special MI); other low nibbles map to MI
    const AhoyLib::AhoyInverterInfo specialHm(makeSerial(0x10u, 0x42u, 0x00u, 0x00u, 0x00u, 0x00u));
    EXPECT_EQ(specialHm.generation, AhoyLib::Generation::HM);
    EXPECT_EQ(specialHm.numCh, 2u);

    const AhoyLib::AhoyInverterInfo standardMi(makeSerial(0x10u, 0x61u, 0x00u, 0x00u, 0x00u, 0x00u));
    EXPECT_EQ(standardMi.generation, AhoyLib::Generation::MI);
    EXPECT_EQ(standardMi.numCh, 4u);
}

TEST_F(AhoyInverterInfoTest, DetectsGenerationForPrefix0x11HmAndHmsFallthrough) {
    // Low nibble 0x01 and default branch map to HM
    const AhoyLib::AhoyInverterInfo hmExplicit(makeSerial(0x11u, 0x21u, 0x00u, 0x00u, 0x00u, 0x00u));
    EXPECT_EQ(hmExplicit.generation, AhoyLib::Generation::HM);
    EXPECT_EQ(hmExplicit.numCh, 1u);

    const AhoyLib::AhoyInverterInfo hmDefault(makeSerial(0x11u, 0x69u, 0x00u, 0x00u, 0x00u, 0x00u));
    EXPECT_EQ(hmDefault.generation, AhoyLib::Generation::HM);
    EXPECT_EQ(hmDefault.numCh, 4u);

    // Low nibbles 0x04 (fallthrough) and 0x06 map to HMS
    const AhoyLib::AhoyInverterInfo hms04(makeSerial(0x11u, 0x44u, 0x00u, 0x00u, 0x00u, 0x00u));
    EXPECT_EQ(hms04.generation, AhoyLib::Generation::HMS);
    EXPECT_EQ(hms04.numCh, 2u);

    const AhoyLib::AhoyInverterInfo hms06(makeSerial(0x11u, 0x46u, 0x00u, 0x00u, 0x00u, 0x00u));
    EXPECT_EQ(hms06.generation, AhoyLib::Generation::HMS);
    EXPECT_EQ(hms06.numCh, 2u);
}

TEST_F(AhoyInverterInfoTest, AppliesSpecialOverrideForPrefix0x1142ToFourChannels) {
    // Generic high nibble 0x04 yields 2 channels, but 0x1142 must override numCh to 4
    const AhoyLib::AhoyInverterInfo info(makeSerial(0x11u, 0x42u, 0x00u, 0x00u, 0x00u, 0x00u));
    EXPECT_EQ(info.generation, AhoyLib::Generation::HM);
    EXPECT_EQ(info.numCh, 4u);
    EXPECT_EQ(info.getType(), AhoyLib::AhoyInverterInfo::Type::INV_TYPE_4CH);
}

TEST_F(AhoyInverterInfoTest, DetectsGenerationForPrefix0x13Hmt) {
    const AhoyLib::AhoyInverterInfo info(makeSerial(0x13u, 0x82u, 0x00u, 0x00u, 0x00u, 0x00u));
    EXPECT_EQ(info.generation, AhoyLib::Generation::HMT);
    EXPECT_EQ(info.numCh, 6u);
    EXPECT_EQ(info.getType(), AhoyLib::AhoyInverterInfo::Type::INV_TYPE_6CH);
}

TEST_F(AhoyInverterInfoTest, DetectsGenerationAndChannelsForPrefix0x14HmsVariants) {
    // 0x1410 sets numCh = 2 explicitly (high nibble 0x01 would otherwise yield 0)
    const AhoyLib::AhoyInverterInfo hms2Ch(makeSerial(0x14u, 0x10u, 0x00u, 0x00u, 0x00u, 0x00u));
    EXPECT_EQ(hms2Ch.generation, AhoyLib::Generation::HMS);
    EXPECT_EQ(hms2Ch.numCh, 2u);

    // 0x1420 and 0x1421 set numCh = 4 explicitly (overriding high nibble 0x02 -> 1ch)
    const AhoyLib::AhoyInverterInfo hms4Ch20(makeSerial(0x14u, 0x20u, 0x00u, 0x00u, 0x00u, 0x00u));
    EXPECT_EQ(hms4Ch20.generation, AhoyLib::Generation::HMS);
    EXPECT_EQ(hms4Ch20.numCh, 4u);

    const AhoyLib::AhoyInverterInfo hms4Ch21(makeSerial(0x14u, 0x21u, 0x00u, 0x00u, 0x00u, 0x00u));
    EXPECT_EQ(hms4Ch21.generation, AhoyLib::Generation::HMS);
    EXPECT_EQ(hms4Ch21.numCh, 4u);

    // Other 0x14xx values fall back to generic high-nibble channel detection
    const AhoyLib::AhoyInverterInfo hmsGeneric6Ch(makeSerial(0x14u, 0x80u, 0x00u, 0x00u, 0x00u, 0x00u));
    EXPECT_EQ(hmsGeneric6Ch.generation, AhoyLib::Generation::HMS);
    EXPECT_EQ(hmsGeneric6Ch.numCh, 6u);
}

TEST_F(AhoyInverterInfoTest, DetectsGenerationForPrefix0x15Mit) {
    // Always sets Generation::MIT and numCh = 4 regardless of b[4] high nibble
    const AhoyLib::AhoyInverterInfo info(makeSerial(0x15u, 0x20u, 0x00u, 0x00u, 0x00u, 0x00u));
    EXPECT_EQ(info.generation, AhoyLib::Generation::MIT);
    EXPECT_EQ(info.numCh, 4u);
}

TEST_F(AhoyInverterInfoTest, GenericChannelDetectionCoversAllValidAndDefaultNibbles) {
    const AhoyLib::AhoyInverterInfo ch1(makeSerial(0xFFu, 0x20u, 0x00u, 0x00u, 0x00u, 0x00u));
    EXPECT_EQ(ch1.numCh, 1u);
    EXPECT_EQ(ch1.getType(), AhoyLib::AhoyInverterInfo::Type::INV_TYPE_1CH);

    const AhoyLib::AhoyInverterInfo ch2(makeSerial(0xFFu, 0x40u, 0x00u, 0x00u, 0x00u, 0x00u));
    EXPECT_EQ(ch2.numCh, 2u);
    EXPECT_EQ(ch2.getType(), AhoyLib::AhoyInverterInfo::Type::INV_TYPE_2CH);

    const AhoyLib::AhoyInverterInfo ch4(makeSerial(0xFFu, 0x60u, 0x00u, 0x00u, 0x00u, 0x00u));
    EXPECT_EQ(ch4.numCh, 4u);
    EXPECT_EQ(ch4.getType(), AhoyLib::AhoyInverterInfo::Type::INV_TYPE_4CH);

    const AhoyLib::AhoyInverterInfo ch6(makeSerial(0xFFu, 0x80u, 0x00u, 0x00u, 0x00u, 0x00u));
    EXPECT_EQ(ch6.numCh, 6u);
    EXPECT_EQ(ch6.getType(), AhoyLib::AhoyInverterInfo::Type::INV_TYPE_6CH);

    // Unmapped high nibbles leave numCh at 0
    const AhoyLib::AhoyInverterInfo chUnknown(makeSerial(0xFFu, 0xA0u, 0x00u, 0x00u, 0x00u, 0x00u));
    EXPECT_EQ(chUnknown.numCh, 0u);
    EXPECT_EQ(chUnknown.getType(), AhoyLib::AhoyInverterInfo::Type::INV_TYPE_1CH);
}

TEST_F(AhoyInverterInfoTest, CalculatesProductionYearAndCalendarWeekAtBoundaries) {
    // Minimum nibbles: year = 0 + 2014 = 2014, week = (0 * 10) + 0 = 0
    const AhoyLib::AhoyInverterInfo minDate(makeSerial(0x11u, 0x41u, 0x00u, 0x00u, 0x00u, 0x00u));
    EXPECT_EQ(minDate.prodYear, 2014u);
    EXPECT_EQ(minDate.prodKw, 0u);

    // Typical BCD date: b[3] = 0x95 -> year = 2014 + 9 = 2023, week tens = 5; b[2] = 0x20 -> week ones = 2 -> KW 52
    const AhoyLib::AhoyInverterInfo typicalDate(makeSerial(0x11u, 0x41u, 0x95u, 0x20u, 0x00u, 0x00u));
    EXPECT_EQ(typicalDate.prodYear, 2023u);
    EXPECT_EQ(typicalDate.prodKw, 52u);

    // Maximum nibbles (0xF): year = 15 + 2014 = 2029, week = (15 * 10) + 15 = 165 (no uint8_t overflow)
    const AhoyLib::AhoyInverterInfo maxDate(makeSerial(0x11u, 0x41u, 0xFFu, 0xF0u, 0x00u, 0x00u));
    EXPECT_EQ(maxDate.prodYear, 2029u);
    EXPECT_EQ(maxDate.prodKw, 165u);
}

TEST_F(AhoyInverterInfoTest, ConcurrentConstructionAndReadsHaveNoDataRaces) {
    constexpr std::size_t kThreadCount = 8u;
    constexpr std::size_t kIterations = 250u;
    std::atomic<bool> startFlag {false};
    std::atomic<std::size_t> mismatchCount {0u};

    std::vector<std::thread> workers;
    workers.reserve(kThreadCount);

    for(std::size_t t = 0u; t < kThreadCount; ++t) {
        workers.emplace_back([&, t]() {
            while(!startFlag.load(std::memory_order_acquire)) {
                std::this_thread::yield();
            }

            for(std::size_t i = 0u; i < kIterations; ++i) {
                const uint8_t idByte = static_cast<uint8_t>((t * 31u + i) & 0xFFu);
                const AhoyLib::HmSerial serial = makeSerial(0x14u, 0x21u, 0x84u, 0x90u, 0x11u, idByte);
                const AhoyLib::AhoyInverterInfo info(serial);

                if((info.generation != AhoyLib::Generation::HMS)
                    || (info.numCh != 4u)
                    || (info.getType() != AhoyLib::AhoyInverterInfo::Type::INV_TYPE_4CH)
                    || (info.prodYear != 2022u)
                    || (info.prodKw != 49u)
                    || (info.radioId.b[4] != idByte)
                    || (info.radioId.b[0] != 0x01u)) {
                    mismatchCount.fetch_add(1u, std::memory_order_relaxed);
                }
            }
        });
    }

    startFlag.store(true, std::memory_order_release);
    for(auto &worker : workers) {
        worker.join();
    }

    EXPECT_EQ(mismatchCount.load(std::memory_order_relaxed), 0u);
}
