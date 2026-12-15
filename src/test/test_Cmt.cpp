#include <gtest/gtest.h>
#include "hms/Cmt2300aHardware.h"
#include "hms/cmt2300a.h"

class Cmt2300aTest : public ::testing::Test {
    protected:
        Cmt2300a radio;
        const uint32_t previousMillis = mock_millis;
        const uint32_t previousMicros = mock_micros;

        void TearDown() override {
            mock_on_task_delay = nullptr;
            mock_millis        = previousMillis;
            mock_micros        = previousMicros;
            gMock.reset();
        }

        void SetUp() override {
            gMock.reset();
            // Simulate hardware state machine transitions on MODE_CTL writes
            gMock.onWriteReg = [](uint8_t addr, uint8_t val) {
                if (addr == CMT2300A_CUS_MODE_CTL) {
                    uint8_t nextState = CMT2300A_STA_IDLE;
                    if (val & CMT2300A_GO_STBY)
                        nextState = CMT2300A_STA_STBY;
                    else if (val & CMT2300A_GO_RX)
                        nextState = CMT2300A_STA_RX;
                    else if (val & CMT2300A_GO_TX)
                        nextState = CMT2300A_STA_TX;
                    else if (val & CMT2300A_GO_SLEEP)
                        nextState = CMT2300A_STA_SLEEP;
                    gMock.registers[CMT2300A_CUS_MODE_STA] = nextState;
                }
            };
        }
};

// --- Initialization & Regions ---

TEST_F(Cmt2300aTest, Setup_InitializesOnceAndSetsDefaultState) {
    radio.setup(1, 2, 3, 4);
    EXPECT_TRUE(radio.isTxReady());
    EXPECT_FALSE(radio.hasPendingTx());
    EXPECT_EQ(radio.getCurrentChannel(), 0x20);

    // Calling setup again must skip re-initialization
    radio.setup(1, 2, 3, 4);
    EXPECT_TRUE(radio.isTxReady());
}

TEST_F(Cmt2300aTest, Reset_FailsWhenHardwareUnresponsive) {
    radio.setup(1, 2, 3, 4);

    // Register 0x62 readback mismatch
    gMock.onReadReg = [](uint8_t addr) -> uint8_t { return (addr == 0x62) ? 0x00 : gMock.registers[addr]; };
    EXPECT_FALSE(radio.reset(RegionCfg::Europe));
}

TEST_F(Cmt2300aTest, Reset_ConfiguresAllRegionsCorrectly) {
    radio.setup(1, 2, 3, 4);

    // Europe
    ASSERT_TRUE(radio.reset(RegionCfg::Europe));
    EXPECT_EQ(radio.getBaseFreqMhz(), 860);
    EXPECT_EQ(radio.getBootCh(), 32); // 868 MHz
    EXPECT_EQ(radio.getMaxChannels(), 41);
    EXPECT_EQ(radio.getFreqRangeMhz(), std::make_pair(uint16_t(860), uint16_t(870)));

    // USA
    ASSERT_TRUE(radio.reset(RegionCfg::USA));
    EXPECT_EQ(radio.getBaseFreqMhz(), 905);
    EXPECT_EQ(radio.getBootCh(), 40); // 915 MHz
    EXPECT_EQ(radio.getMaxChannels(), 81);
    EXPECT_EQ(gMock.registers[0x27], 0x0B);
    EXPECT_EQ(radio.getFreqRangeMhz(), std::make_pair(uint16_t(905), uint16_t(925)));

    // Brazil
    ASSERT_TRUE(radio.reset(RegionCfg::Brazil));
    EXPECT_EQ(radio.getBaseFreqMhz(), 915);
    EXPECT_EQ(radio.getBootCh(), 0); // 915 MHz
    EXPECT_EQ(radio.getMaxChannels(), 53);
    EXPECT_EQ(gMock.registers[0x27], 0x0B);
    EXPECT_EQ(radio.getFreqRangeMhz(), std::make_pair(uint16_t(915), uint16_t(928)));
}

TEST_F(Cmt2300aTest, Reset_FailsOnEveryStateMachineTransitionTimeout) {
    radio.setup(1, 2, 3, 4);

    // Test failure at each of the 5 state transitions inside reset()
    for (int failStep = 1; failStep <= 5; ++failStep) {
        int stepCount    = 0;
        gMock.onWriteReg = [&](uint8_t addr, uint8_t val) {
            if (addr == CMT2300A_CUS_MODE_CTL) {
                stepCount++;
                if (stepCount == failStep)
                    return; // Block state change
                if (val & CMT2300A_GO_STBY)
                    gMock.registers[CMT2300A_CUS_MODE_STA] = CMT2300A_STA_STBY;
                else if (val & CMT2300A_GO_SLEEP)
                    gMock.registers[CMT2300A_CUS_MODE_STA] = CMT2300A_STA_SLEEP;
            }
        };
        EXPECT_FALSE(radio.reset(RegionCfg::Europe)) << "Failed at step " << failStep;
    }
}

// --- Frequency & Channel Edge Cases ---

TEST_F(Cmt2300aTest, Freq2Chan_HandlesBoundariesAndInvalidSteps) {
    radio.reset(RegionCfg::Europe); // 860 - 870 MHz, 250 kHz steps

    EXPECT_EQ(radio.freq2Chan(860100), 0xFF); // Invalid step
    EXPECT_EQ(radio.freq2Chan(859750), 0xFF); // Below min
    EXPECT_EQ(radio.freq2Chan(870250), 0xFF); // Above max
    EXPECT_EQ(radio.freq2Chan(860000), 0);    // Lower bound
    EXPECT_EQ(radio.freq2Chan(870000), 40);   // Upper bound
}

TEST_F(Cmt2300aTest, ChannelSwitching_DeferredVsImmediate) {
    radio.reset(RegionCfg::Europe);

    radio.switchChannel(12);
    radio.switchChannelImmediately(10);
    EXPECT_EQ(radio.getCurrentChannel(), 10);
    EXPECT_EQ(radio.getFreqKhz(), 862500u);
    EXPECT_EQ(radio.getFreqKhz(20), 865000u);

    // Deferred switch to same channel does nothing
    radio.switchChannel(10);
    EXPECT_EQ(radio.getFreqKhz(), 862500u);

    // Deferred switch to new channel updates requested frequency immediately
    radio.switchChannel(15);
    EXPECT_EQ(radio.getCurrentChannel(), 10);
    EXPECT_EQ(radio.getFreqKhz(), 863750u);
}

// --- PA Power Level ---

TEST_F(Cmt2300aTest, SetPaLevel_ClampsOutOfRangeAndSwitchesThresholds) {
    // Clamp below -10 dBm -> index 0 (< 15)
    radio.setPaLevel(-50);
    EXPECT_EQ(gMock.registers[CMT2300A_CUS_TX5], 0x13);
    EXPECT_EQ(gMock.registers[CMT2300A_CUS_TX10], 0x18);
    EXPECT_EQ(gMock.registers[CMT2300A_CUS_TX8], 0x17);

    // Threshold +5 dBm -> index 15 (>= 15)
    radio.setPaLevel(5);
    EXPECT_EQ(gMock.registers[CMT2300A_CUS_TX5], 0x07);
    EXPECT_EQ(gMock.registers[CMT2300A_CUS_TX10], 0x3F);
    EXPECT_EQ(gMock.registers[CMT2300A_CUS_TX8], 0x22);

    // Clamp above +20 dBm -> index 30
    radio.setPaLevel(99);
    EXPECT_EQ(gMock.registers[CMT2300A_CUS_TX8], 0x8C);
    EXPECT_EQ(gMock.registers[CMT2300A_CUS_TX9], 0x1C);
}

// --- RX Flow & Error Paths ---

TEST_F(Cmt2300aTest, GoRx_HandlesInterruptFlagsAndStateErrors) {
    radio.setup(1, 2, 3, 4);

    // Branch: INT_CLR1 == 0x08 after TX
    gMock.registers[CMT2300A_CUS_INT_CLR1] = 0x08;
    EXPECT_EQ(radio.goRx(), CmtStatus::Success);
    EXPECT_EQ(gMock.registers[CMT2300A_CUS_INT_CLR1], 0x04);

    // Calling goRx again when already in RX returns immediately
    EXPECT_EQ(radio.goRx(), CmtStatus::Success);

    // Reset state and test INT_CLR1 == 0x10 branch
    radio.reset(RegionCfg::Europe);
    gMock.registers[CMT2300A_CUS_INT_CLR1] = 0x10;
    EXPECT_EQ(radio.goRx(), CmtStatus::Success);
    EXPECT_EQ(gMock.registers[CMT2300A_CUS_INT_CLR2], 0x10);
}

TEST_F(Cmt2300aTest, GetRx_ReadsPacketAndHandlesStateFailures) {
    radio.setup(1, 2, 3, 4);
    uint8_t buf[32] = {0};
    uint8_t len     = 0;
    int8_t rssi     = 0;

    // Empty FIFO
    gMock.registers[CMT2300A_CUS_INT_FLAG] = 0x00;
    EXPECT_EQ(radio.getRx(buf, &len, sizeof(buf), &rssi), CmtStatus::FifoEmpty);

    // Valid packet (0x1B = PREAM + SYNC + CRC + PKT_OK)
    gMock.registers[CMT2300A_CUS_INT_FLAG] = 0x1B;
    gMock.registers[CMT2300A_CUS_RSSI_DBM] = 48; // 48 - 128 = -80 dBm
    gMock.rxFifoData                       = {3, 0xAA, 0xBB, 0xCC};

    EXPECT_EQ(radio.getRx(buf, &len, sizeof(buf), &rssi), CmtStatus::Success);
    EXPECT_EQ(len, 3);
    EXPECT_EQ(rssi, -80);
    EXPECT_EQ(buf[0], 0xAA);
    EXPECT_EQ(buf[2], 0xCC);

    // State transition failure during getRx (RX -> STBY -> SLEEP -> STBY)
    const auto transition = gMock.onWriteReg;
    for (int failStep = 1; failStep <= 3; ++failStep) {
        SCOPED_TRACE(failStep);
        gMock.onWriteReg = transition;
        ASSERT_EQ(radio.goRx(), CmtStatus::Success);
        int stepCount    = 0;
        gMock.onWriteReg = [&](uint8_t addr, uint8_t val) {
            if (addr == CMT2300A_CUS_MODE_CTL) {
                stepCount++;
                if (stepCount == failStep)
                    return;
                if (val & CMT2300A_GO_STBY)
                    gMock.registers[CMT2300A_CUS_MODE_STA] = CMT2300A_STA_STBY;
                else if (val & CMT2300A_GO_SLEEP)
                    gMock.registers[CMT2300A_CUS_MODE_STA] = CMT2300A_STA_SLEEP;
            }
        };
        EXPECT_EQ(radio.getRx(buf, &len, sizeof(buf), &rssi), CmtStatus::ErrorSwitchState);
    }
}

// --- TX Flow & Race Conditions ---

TEST_F(Cmt2300aTest, Tx_RaceConditionAsyncCompletionDuringWaitLoop) {
    radio.setup(1, 2, 3, 4);
    radio.goRx();

    uint8_t payload[] = {0x11, 0x22, 0x33};
    radio.switchChannel(5);

    ASSERT_EQ(radio.tx(payload, sizeof(payload)), CmtStatus::Success);
    EXPECT_TRUE(radio.hasPendingTx());
    EXPECT_EQ(radio.getCurrentChannel(), 5);
    EXPECT_EQ(radio.goRx(), CmtStatus::ErrorTxPending);

    // Race Condition: Second TX arrives while first TX is pending,
    // and loop() finishes first TX asynchronously inside vTaskDelay()
    mock_on_task_delay = [&](uint32_t) {
        gMock.registers[CMT2300A_CUS_INT_CLR1] = CMT2300A_MASK_TX_DONE_FLG;
        radio.loop();
    };

    EXPECT_EQ(radio.tx(payload, sizeof(payload)), CmtStatus::Success);
    EXPECT_TRUE(radio.hasPendingTx());
    EXPECT_EQ(gMock.txFifoWritten.size(), 2 * sizeof(payload));
}

TEST_F(Cmt2300aTest, Tx_TimeoutRecoveryWhenHardwareNeverFinishes) {
    radio.setup(1, 2, 3, 4);
    uint8_t payload[] = {0x01};

    ASSERT_EQ(radio.tx(payload, sizeof(payload)), CmtStatus::Success);
    EXPECT_TRUE(radio.hasPendingTx());

    // Simulate > 40ms elapsed without TX_DONE flag
    mock_millis += 50;
    EXPECT_EQ(radio.tx(payload, sizeof(payload)), CmtStatus::ErrorTxPending);
    EXPECT_FALSE(radio.hasPendingTx());
}

TEST_F(Cmt2300aTest, Tx_HandlesStateSwitchFailures) {
    radio.setup(1, 2, 3, 4);
    radio.goRx();
    uint8_t payload[] = {0x01};

    // Fail switching from RX to STBY
    gMock.onWriteReg = nullptr;
    EXPECT_EQ(radio.tx(payload, sizeof(payload)), CmtStatus::ErrorSwitchState);

    // Succeed RX->STBY, fail STBY->TX
    gMock.onWriteReg = [](uint8_t addr, uint8_t val) {
        if (addr == CMT2300A_CUS_MODE_CTL && (val & CMT2300A_GO_STBY)) {
            gMock.registers[CMT2300A_CUS_MODE_STA] = CMT2300A_STA_STBY;
        }
    };
    EXPECT_EQ(radio.tx(payload, sizeof(payload)), CmtStatus::ErrorSwitchState);
}
