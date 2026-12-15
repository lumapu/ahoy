//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>
#include "utils/DebugPrint.hpp"
#include "plugins/zeroExport/Pid.hpp"

class PidTest : public ::testing::Test {
    protected:
        Pid pid;

        struct PidParams {
                int32_t setpoint  = 100;
                int32_t tolerance = 0;
                uint8_t kp        = 50;
                uint8_t ki        = 0;
                uint8_t kd        = 0;
        };

        void SetUp() override { mock_millis = 1000; }

        void TearDown() override { mock_semaphore_available = true; }

        void configure(const PidParams& p) { pid.setup(p.setpoint, p.tolerance, p.kp, p.ki, p.kd); }

        void step(int32_t measuredValue, unsigned long dtMs = 1000) {
            mock_millis += dtMs;
            pid.setX(measuredValue);
            pid.loop();
        }
};

// Ignore error 'E' within tolerance deadband
TEST_F(PidTest, ErrorWithinToleranceIsIgnored) {
    configure({.setpoint = 100, .tolerance = 10, .kp = 50});

    step(95); // E = 5 <= tolerance

    EXPECT_EQ(pid.getE(), 0);
    EXPECT_EQ(pid.getY(), 0);
}

// Verify proportional gain calculation
TEST_F(PidTest, ProportionalCalculation) {
    configure({.setpoint = 100, .tolerance = 5, .kp = 50});

    step(200); // E = -100 -> yp = 50 * -0.01 * (-100) = 50

    EXPECT_EQ(pid.getE(), -100);
    EXPECT_EQ(pid.getY(), 50);
}

// Clamp output to zero below Ymin threshold
TEST_F(PidTest, OutputBelowYminIsClampedToZero) {
    configure({.setpoint = 100, .tolerance = 0, .kp = 10});

    step(120); // E = -20 -> yp = 2 < Ymin (5)

    EXPECT_EQ(pid.getY(), 0);
}

// Skip calculation if no new measurement arrived (Ta == 0)
TEST_F(PidTest, LoopDoesNothingWithoutNewMeasurement) {
    configure({.setpoint = 100, .kp = 50});

    pid.loop();

    EXPECT_EQ(pid.getY(), 0);
}

// Verify integral accumulation over multiple steps
TEST_F(PidTest, IntegralAccumulatesOverTime) {
    configure({.setpoint = 100, .kp = 0, .ki = 1});

    // Step 1: E = -100 -> Esum = -100, ta = 500 ms -> yi = 1 * -0.001 * 500 * (-100) = 50
    step(200, 500);
    EXPECT_EQ(pid.getY(), 50);

    // Step 2: E = -100 -> Esum = -200, ta = 500 ms -> yi = 1 * -0.001 * 500 * (-200) = 100
    step(200, 500);
    EXPECT_EQ(pid.getY(), 100);
}

// Verify derivative term reacts to error rate of change
TEST_F(PidTest, DerivativeReactsToErrorChange) {
    configure({.setpoint = 100, .kp = 0, .kd = 100});

    // Step 1: E = -100, Eold = 0, ta = 1000 ms -> dE = -100
    // yd = 100 * -0.001 * (-100) / 1000 = 0.01 -> clamped to 0 (< Ymin)
    step(200, 1000);
    EXPECT_EQ(pid.getY(), 0);

    // Step 2: E = -100 again -> dE = 0 -> no derivative action
    step(200, 1000);
    EXPECT_EQ(pid.getY(), 0);
}

// Verify derivative term with fast sampling rate (dt = 10 ms)
TEST_F(PidTest, DerivativeScalesWithShortSampleTime) {
    configure({.setpoint = 100, .kp = 0, .kd = 100});

    // E = -1000, Eold = 0, ta = 10 ms -> yd = 100 * -0.001 * (-1000) / 10 = 10
    step(1100, 10);
    EXPECT_EQ(pid.getY(), 10);

    // E = -2000, Eold = -1000, ta = 20 ms -> yd = 100 * -0.001 * (-1000) / 20 = 5
    step(2100, 20);
    EXPECT_EQ(pid.getY(), 5);
}

// Verify negative output when measured value is below setpoint (grid import)
TEST_F(PidTest, NegativeOutputOnGridImport) {
    configure({.setpoint = 100, .kp = 50});

    // E = 100 - 0 = 100 -> yp = 50 * -0.01 * 100 = -50
    step(0, 1000);
    EXPECT_EQ(pid.getY(), -50);
}

// Verify negative deadband threshold (-Ymin = -5)
TEST_F(PidTest, NegativeOutputAboveMinusYminIsClampedToZero) {
    configure({.setpoint = 100, .kp = 10});

    // E = 20 -> yp = 10 * -0.01 * 20 = -2 (> -5)
    step(80, 1000);
    EXPECT_EQ(pid.getY(), 0);
}

// Verify re-running setup resets accumulated integral state
TEST_F(PidTest, SetupResetsIntegralHistory) {
    configure({.setpoint = 100, .kp = 0, .ki = 1});
    step(200, 1000); // E = -100 -> Esum = -100 -> yi = 1 * -0.001 * 1000 * (-100) = 100
    ASSERT_EQ(pid.getY(), 100);

    // Reconfigure and run with zero error -> Y must drop to 0 if Esum was reset
    configure({.setpoint = 100, .kp = 0, .ki = 1});
    step(100, 1000);
    EXPECT_EQ(pid.getY(), 0);
}

// Clamp positive output to Ymax (16000)
TEST_F(PidTest, PositiveOutputIsClampedToYmax) {
    configure({.setpoint = 0, .kp = 200});

    // E = -10000 -> yp = 200 * -0.01 * (-10000) = 20000 > Ymax (16000)
    step(10000);

    EXPECT_EQ(pid.getY(), 16000);
}

// Clamp negative output to -Ymax (-16000) -> catches sign bug
TEST_F(PidTest, NegativeOutputIsClampedToNegativeYmax) {
    configure({.setpoint = 10000, .kp = 200});

    // E = 10000 -> yp = 200 * -0.01 * 10000 = -20000 < -Ymax (-16000)
    step(0);

    EXPECT_EQ(pid.getY(), -16000);
}

TEST_F(PidTest, NegativeIntegralWindupIsClampedToNegativeEsumMax) {
    configure({.setpoint = 0, .kp = 0, .ki = 1});
    step(20000, 100);
    EXPECT_EQ(pid.getY(), 1600);
    step(0, 100);
    EXPECT_EQ(pid.getY(), 1600);
}

TEST_F(PidTest, PositiveIntegralWindupIsClampedBeforeCalculatingOutput) {
    configure({.setpoint = 20000, .kp = 0, .ki = 1});
    step(0, 100);
    EXPECT_EQ(pid.getY(), -1600);
    step(20000, 100);
    EXPECT_EQ(pid.getY(), -1600);
}

// Keep a negative proportional output inside the output range.
TEST_F(PidTest, NegativeOutputInsideLimitRetainsSign) {
    configure({.setpoint = 15000, .kp = 100});

    step(0);

    EXPECT_EQ(pid.getY(), -15000);
}

// A change in the sign of the error unwinds the accumulated integral.
TEST_F(PidTest, OppositeErrorUnwindsIntegral) {
    configure({.setpoint = 100, .kp = 0, .ki = 1});

    step(200, 500);
    ASSERT_EQ(pid.getY(), 50);

    step(0, 500);
    EXPECT_EQ(pid.getY(), 0);
}

TEST_F(PidTest, KeepsSamplesAndSettingsWhenMutexCannotBeTaken) {
    configure({.setpoint = 100, .kp = 100});
    step(120);
    EXPECT_EQ(pid.getY(), 20);
    mock_millis += 1000;
    pid.setX(150);

    mock_semaphore_available = false;
    configure({.setpoint = 200, .kp = 10});
    pid.setX(300);
    pid.loop();
    EXPECT_EQ(pid.getX(), 150);
    EXPECT_EQ(pid.getY(), 20);

    mock_semaphore_available = true;
    pid.loop();
    EXPECT_EQ(pid.getY(), 50);
}

TEST_F(PidTest, KeepsOutputAtTheDeadbandBoundaries) {
    configure({.setpoint = 100, .tolerance = 5, .kp = 100});
    step(95);
    EXPECT_EQ(pid.getY(), -5);
    step(105);
    EXPECT_EQ(pid.getY(), 5);
}

TEST_F(PidTest, KeepsExternallyConsumedOutputUntilTheNextSample) {
    configure({.setpoint = 100, .kp = 100});
    step(120);
    pid.setY(10);
    pid.loop();
    EXPECT_EQ(pid.getY(), 10);
    step(130);
    EXPECT_EQ(pid.getY(), 30);
}
