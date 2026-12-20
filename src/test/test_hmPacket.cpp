//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>
#include <vector>
#include <cstring>
#include <cstdint>

#define ALL_FRAMES 0x80
#define SINGLE_FRAME 0x81

#include "../hm/hmDefines.h"
#include "../hm/HmEncryption.hpp"
#include "../hm/HmPacket.hpp"
#include "../utils/Util.hpp"

class HmPacketTest : public ::testing::Test {
    protected:
        HmPacket packet;
        uint8_t testIvSn[4] = {0x11, 0x22, 0x33, 0x44};
        uint32_t testDtuSn  = 0xF007BAA1;

        std::vector<uint8_t> capturedPayload;
        bool callbackTriggered = false;

        HmPacket::RadioCallback getCallback() {
            return [this](const uint8_t* payload, const uint8_t len) {
                callbackTriggered = true;
                capturedPayload.assign(payload, payload + len);
            };
        }

        void SetUp() override {
            Timer.setTimestamp(0xAABBCCDD);
            packet.setDtuSn(testDtuSn);
            capturedPayload.clear();
            callbackTriggered = false;
        }
};

TEST_F(HmPacketTest, GetIvRFVersion_BuildsCorrectPacket) {
    bool result = packet.begin(testIvSn, HmPacketId::GetIvRFVersion, HmPacket::EmptyArgs {}, nullptr, getCallback());

    ASSERT_TRUE(result);
    ASSERT_TRUE(callbackTriggered);
    ASSERT_EQ(capturedPayload.size(), 11); // 10 bytes header + 1 byte CRC8

    // Packet ID
    EXPECT_EQ(capturedPayload[0], static_cast<uint8_t>(HmPacketId::GetIvRFVersion));

    // Inverter SN (byte order is reversed in setInverterSN)
    EXPECT_EQ(capturedPayload[1], 0x44);
    EXPECT_EQ(capturedPayload[2], 0x33);
    EXPECT_EQ(capturedPayload[3], 0x22);
    EXPECT_EQ(capturedPayload[4], 0x11);

    // DTU SN (Big Endian)
    EXPECT_EQ(capturedPayload[5], 0xF0);
    EXPECT_EQ(capturedPayload[6], 0x07);
    EXPECT_EQ(capturedPayload[7], 0xBA);
    EXPECT_EQ(capturedPayload[8], 0xA1);

    // Byte 9 padding & Byte 10 CRC8
    EXPECT_EQ(capturedPayload[9], 0x00);
    EXPECT_EQ(capturedPayload[10], Util::crc8(capturedPayload.data(), 10));
}

TEST_F(HmPacketTest, FirmwareDownload_FailsIfIvSnIsNull) {
    HmPacket::WriteMultiFrameArgs args {1, nullptr, 0};
    bool result = packet.begin(nullptr, HmPacketId::FirmwareDownload, args, nullptr, getCallback());

    EXPECT_FALSE(result);
    EXPECT_FALSE(callbackTriggered);
}

TEST_F(HmPacketTest, FirmwareDownload_FailsIfPayloadExceedsChunkSize) {
    uint8_t dummyData[HmPacket::ChunkSize + 1] = {0};
    HmPacket::WriteMultiFrameArgs args {1, dummyData, HmPacket::ChunkSize + 1};

    bool result = packet.begin(testIvSn, HmPacketId::FirmwareDownload, args, nullptr, getCallback());

    EXPECT_FALSE(result);
    EXPECT_FALSE(callbackTriggered);
}

TEST_F(HmPacketTest, FirmwareDownload_ValidChunkUsesXorChecksumInsteadOfCrc8) {
    uint8_t data[4] = {0xAA, 0xBB, 0xCC, 0xDD};
    HmPacket::WriteMultiFrameArgs args {0x02, data, 4};

    bool result = packet.begin(testIvSn, HmPacketId::FirmwareDownload, args, nullptr, getCallback());

    ASSERT_TRUE(result);
    ASSERT_EQ(capturedPayload.size(), 15); // 10 header + 4 payload + 1 XOR checksum
    EXPECT_EQ(capturedPayload[9], 0x02);   // Frame ID
    EXPECT_EQ(capturedPayload[10], 0xAA);
    EXPECT_EQ(capturedPayload[13], 0xDD);

    // Verify XOR checksum over the first 14 bytes
    uint8_t expectedXor = 0;
    for (size_t i = 0; i < 14; ++i) {
        expectedXor ^= capturedPayload[i];
    }
    EXPECT_EQ(capturedPayload[14], expectedXor);
}

TEST_F(HmPacketTest, StatusAndCommand_NormalRequestIncludesAlarmIdAndCrc16) {
    HmPacket::StatusCommandArgs args {0x0B, 0x1234};

    bool result = packet.begin(testIvSn, HmPacketId::StatusAndCommand, args, nullptr, getCallback());

    ASSERT_TRUE(result);
    ASSERT_EQ(capturedPayload.size(), 27); // 24 payload + 2 CRC16 + 1 CRC8

    EXPECT_EQ(capturedPayload[9], 0x80);  // AllFrames
    EXPECT_EQ(capturedPayload[10], 0x0B); // Sub-command

    EXPECT_EQ(capturedPayload[12], 0xAA);
    EXPECT_EQ(capturedPayload[13], 0xBB);
    EXPECT_EQ(capturedPayload[14], 0xCC);
    EXPECT_EQ(capturedPayload[15], 0xDD);

    // Verify Alarm ID (Big Endian)
    EXPECT_EQ(capturedPayload[18], 0x12);
    EXPECT_EQ(capturedPayload[19], 0x34);

    // Verify CRC16 (calculated over bytes 10..23)
    uint16_t expectedCrc16 = Util::crc16(&capturedPayload[10], 14);
    EXPECT_EQ(capturedPayload[24], (expectedCrc16 >> 8) & 0xFF);
    EXPECT_EQ(capturedPayload[25], expectedCrc16 & 0xFF);

    // Verify trailing CRC8
    EXPECT_EQ(capturedPayload[26], Util::crc8(capturedPayload.data(), 26));
}

TEST_F(HmPacketTest, StatusAndCommand_RetransmitRequestOmitsCrc16) {
    HmPacket::StatusCommandArgs args {0x83, 0x0000}; // Bit 0x80 set -> retransmit frame 3

    bool result = packet.begin(testIvSn, HmPacketId::StatusAndCommand, args, nullptr, getCallback());

    ASSERT_TRUE(result);
    ASSERT_EQ(capturedPayload.size(), 11); // 10 header + 1 CRC8 (len == 10 skips CRC16)
    EXPECT_EQ(capturedPayload[9], 0x83);
    EXPECT_EQ(capturedPayload[10], Util::crc8(capturedPayload.data(), 10));
}

TEST_F(HmPacketTest, ControlCommand_ActivePowerLimitSetsSubCmd0x0BAndControlValue) {
    HmPacket::ControlCommandArgs args {
        static_cast<uint8_t>(HmSubControlCmd::ActivePowerContr),
        0x01900000 // e.g. 400W limit
    };

    bool result = packet.begin(testIvSn, HmPacketId::ControlCommand, args, nullptr, getCallback());

    ASSERT_TRUE(result);
    ASSERT_EQ(capturedPayload.size(), 19); // 16 payload + 2 CRC16 + 1 CRC8
    EXPECT_EQ(capturedPayload[9], 0x81);   // SingleFrame
    EXPECT_EQ(capturedPayload[10], 0x0B);  // Forced to 0x0B for power/PF control
    EXPECT_EQ(capturedPayload[12], 0x01);
    EXPECT_EQ(capturedPayload[13], 0x90);
    EXPECT_EQ(capturedPayload[14], 0x00);
    EXPECT_EQ(capturedPayload[15], 0x00);
}

TEST_F(HmPacketTest, WriteGridProfile_MultiFrameAccumulatesCrc16AcrossFrames) {
    uint8_t frame1Data[16] = {0x01, 0x02, 0x03, 0x04};
    uint8_t frame2Data[4]  = {0x05, 0x06, 0x07, 0x08};

    // Frame 1 (initializes multiFrameCrc = 0xFFFF)
    HmPacket::WriteMultiFrameArgs args1 {0x01, frame1Data, 16};
    ASSERT_TRUE(packet.begin(testIvSn, HmPacketId::WriteGridProfile, args1, nullptr, getCallback()));
    ASSERT_EQ(capturedPayload.size(), 27); // 26 + 1 CRC8
    EXPECT_EQ(capturedPayload[9], 0x01);

    // Frame 2 (last frame has ALL_FRAMES bit 0x80 set -> appends accumulated CRC16)
    HmPacket::WriteMultiFrameArgs args2 {0x82, frame2Data, 4};
    ASSERT_TRUE(packet.begin(testIvSn, HmPacketId::WriteGridProfile, args2, nullptr, getCallback()));
    ASSERT_EQ(capturedPayload.size(), 17); // 10 header + 4 payload + 2 CRC16 + 1 CRC8
    EXPECT_EQ(capturedPayload[9], 0x82);

    // Calculate expected accumulated CRC16
    uint16_t expectedCrc = Util::crc16(frame1Data, 16, 0xFFFF);
    expectedCrc          = Util::crc16(frame2Data, 4, expectedCrc);

    EXPECT_EQ(capturedPayload[14], (expectedCrc >> 8) & 0xFF);
    EXPECT_EQ(capturedPayload[15], expectedCrc & 0xFF);
}

TEST_F(HmPacketTest, ChannelChange_SetsFrequencyBytesAndChannel) {
    HmPacket::ChannelChangeArgs args {23};

    bool result = packet.begin(testIvSn, HmPacketId::ChannelChange, args, nullptr, getCallback());

    ASSERT_TRUE(result);
    ASSERT_EQ(capturedPayload.size(), 15); // 14 + 1 CRC8
    EXPECT_EQ(capturedPayload[9], 0x02);
    EXPECT_EQ(capturedPayload[10], 0x15);
    EXPECT_EQ(capturedPayload[11], 0x21);
    EXPECT_EQ(capturedPayload[12], 23);
    EXPECT_EQ(capturedPayload[13], 0x14);
}

TEST_F(HmPacketTest, UnknownPacketId_ReturnsFalse) {
    auto invalidPid = static_cast<HmPacketId>(0xFF);
    bool result     = packet.begin(testIvSn, invalidPid, HmPacket::EmptyArgs {}, nullptr, getCallback());

    EXPECT_FALSE(result);
    EXPECT_FALSE(callbackTriggered);
}

TEST_F(HmPacketTest, WriteGridProfile_OversizedPayload) {
    uint8_t oversizedData[30] = {0xFF};
    HmPacket::WriteMultiFrameArgs args {0x81, oversizedData, 25};

    bool result = packet.begin(testIvSn, HmPacketId::WriteGridProfile, args, nullptr, getCallback());
    EXPECT_FALSE(result);
    EXPECT_FALSE(callbackTriggered);
}

TEST_F(HmPacketTest, AnyPacket_IvSnIsNull) {
    bool result = packet.begin(nullptr, HmPacketId::GetIvRFVersion, HmPacket::EmptyArgs {}, nullptr, getCallback());
    EXPECT_FALSE(result);
}

TEST_F(HmPacketTest, MismatchedVariantArgs) {
    EXPECT_NO_THROW({
        bool result =
            packet.begin(testIvSn, HmPacketId::ControlCommand, HmPacket::EmptyArgs {}, nullptr, getCallback());
        EXPECT_FALSE(result);
    });
}

TEST_F(HmPacketTest, ControlCommand_PowerOnOffTooHighCmd) {
    HmPacket::ControlCommandArgs args {0x06, 0x12345678};

    bool result = packet.begin(testIvSn, HmPacketId::ControlCommand, args, nullptr, getCallback());

    ASSERT_FALSE(result);
}
