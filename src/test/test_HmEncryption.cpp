//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>
#include <cstring>
#include <vector>

#include "hm/HmEncryption.hpp"
#include "utils/Util.hpp"

#include "hm/HmEncryption.cpp"

class HmEncryptionTest : public ::testing::Test {
    protected:
        HmEncryption enc;
        // Sample Hoymiles frame header (Command + 4-byte Inverter ID + 4-byte DTU ID)
        const uint8_t baseHeader[9] = {0x15, 0x11, 0x22, 0x33, 0x44, 0x80, 0x01, 0x02, 0x03};

        void SetUp() override {
            Timer.setTimestamp(1700000000); // Fixed timestamp for deterministic buckets
            enc.setEnabled(false);
        }

        // Helper: Executes a complete successful handshake up to PendingConfirmation
        void performSuccessfulHandshake() {
            enc.setEnabled(true);
            ASSERT_EQ(enc.getHandshakePacketId(), HmPacketId::SeedExchange);

            // 1. SeedExchange TX
            uint8_t txFrame[32] = {};
            memcpy(txFrame, baseHeader, 9);
            txFrame[0]  = static_cast<uint8_t>(HmPacketId::SeedExchange);
            uint8_t len = 10;

            ASSERT_TRUE(enc.prepareTx(HmPacketId::SeedExchange, txFrame, len));
            ASSERT_EQ(len, 27);
            ASSERT_EQ(txFrame[9], 0x81);

            // 2. SeedExchange RX (inverter echoes seed back in 0xB5 frame)
            uint8_t rxSeed[27] = {};
            memcpy(rxSeed, txFrame, 27);
            rxSeed[0]  = 0xB5;
            rxSeed[26] = Util::crc8(rxSeed, 26);

            ASSERT_TRUE(enc.prepareRx(rxSeed, 27, Timer.getTimestamp()));
            ASSERT_EQ(enc.getHandshakePacketId(), HmPacketId::ConfigExchange);

            // 3. ConfigExchange TX
            uint8_t txConfig[32] = {};
            memcpy(txConfig, baseHeader, 9);
            txConfig[0] = static_cast<uint8_t>(HmPacketId::ConfigExchange);
            len         = 10;

            ASSERT_TRUE(enc.prepareTx(HmPacketId::ConfigExchange, txConfig, len));
            ASSERT_EQ(len, 27);
            EXPECT_TRUE(enc.canUseSession()); // State is now PendingConfirmation
        }
};

// 1. Test: Frames pass through unmodified when encryption is disabled
TEST_F(HmEncryptionTest, DisabledPassThrough) {
    enc.setEnabled(false);
    EXPECT_FALSE(enc.canUseSession());
    EXPECT_EQ(enc.getHandshakePacketId(), HmPacketId::Undefined);

    uint8_t frame[15] = {0x15, 1, 2, 3, 4, 5, 6, 7, 8, 0x80, 0xAA, 0xBB, 0xCC, 0xDD, 0x00};
    uint8_t len       = 15;
    EXPECT_TRUE(enc.prepareTx(HmPacketId::StatusAndCommand, frame, len));
    EXPECT_EQ(len, 15);
    EXPECT_EQ(frame[10], 0xAA);
}

// 2. Test: Handshake state machine (Seed -> Config -> Confirmed via status response)
TEST_F(HmEncryptionTest, HandshakeAndConfirmationFlow) {
    performSuccessfulHandshake();

    // Send status request while in PendingConfirmation state
    uint8_t txStatus[32] = {};
    memcpy(txStatus, baseHeader, 9);
    txStatus[0] = static_cast<uint8_t>(HmPacketId::StatusAndCommand);
    txStatus[9] = 0x00; // Not 0x80 so encryption is applied
    uint8_t len = 11;

    ASSERT_TRUE(enc.prepareTx(HmPacketId::StatusAndCommand, txStatus, len));
    EXPECT_EQ(len, 27);

    // Simulate valid encrypted response from inverter (0x95) via loopback
    uint8_t rxStatus[27] = {};
    memcpy(rxStatus, txStatus, 27);
    rxStatus[0]  = static_cast<uint8_t>(HmPacketId::StatusAndCommand) | 0x80; // 0x95
    rxStatus[26] = Util::crc8(rxStatus, 26);

    ASSERT_TRUE(enc.prepareRx(rxStatus, 27, Timer.getTimestamp()));
    // Payload should be decrypted back to original plaintext (byte 10 was 0x00)
    EXPECT_EQ(rxStatus[10], 0x00);
}

// 3. Test: Three consecutive failures reset the session
TEST_F(HmEncryptionTest, ResetAfterThreeFailures) {
    performSuccessfulHandshake();
    ASSERT_TRUE(enc.canUseSession());

    EXPECT_FALSE(enc.registerRequestFailure()); // Failure 1
    EXPECT_TRUE(enc.canUseSession());

    EXPECT_FALSE(enc.registerRequestFailure()); // Failure 2
    EXPECT_TRUE(enc.canUseSession());

    // An intermediate success resets the failure counter
    enc.registerRequestSuccess();
    EXPECT_FALSE(enc.registerRequestFailure()); // Failure 1 again
    EXPECT_FALSE(enc.registerRequestFailure()); // Failure 2 again

    EXPECT_TRUE(enc.registerRequestFailure()); // Failure 3 -> Triggers reset
    EXPECT_FALSE(enc.canUseSession());
    EXPECT_EQ(enc.getHandshakePacketId(), HmPacketId::SeedExchange);
}

// 4. Test: Key rotation after 300 seconds (bucket transition)
TEST_F(HmEncryptionTest, RekeyingAfter300Seconds) {
    performSuccessfulHandshake();

    uint8_t frame1[32] = {};
    memcpy(frame1, baseHeader, 9);
    frame1[9]    = 0x01;
    uint8_t len1 = 12;
    ASSERT_TRUE(enc.prepareTx(HmPacketId::StatusAndCommand, frame1, len1));

    // Advance time by 300 seconds to enter a new crypto bucket
    Timer.setTimestamp(Timer.getTimestamp() + 300);

    uint8_t frame2[32] = {};
    memcpy(frame2, baseHeader, 9);
    frame2[9]    = 0x01;
    uint8_t len2 = 12;
    ASSERT_TRUE(enc.prepareTx(HmPacketId::StatusAndCommand, frame2, len2));

    // Identical plaintext must produce different ciphertext
    EXPECT_NE(memcmp(frame1 + 10, frame2 + 10, 16), 0);
}

// 5. Test: Invalid RX CRC is rejected
TEST_F(HmEncryptionTest, RejectsInvalidCrcOnRx) {
    enc.setEnabled(true);
    uint8_t badFrame[27] = {0xB5, 1, 2, 3};
    badFrame[26]         = Util::crc8(badFrame, 26) ^ 0xFF; // Intentionally corrupted CRC

    EXPECT_FALSE(enc.prepareRx(badFrame, 27, Timer.getTimestamp()));
}
