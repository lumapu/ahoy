//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>
#include "utils/DebugPrint.hpp"
#include "plugins/zeroExport/Pid.cpp"

class PidTest : public ::testing::Test {
protected:
    Pid pid;

    struct PidParams {
        int32_t setpoint = 100;
        int32_t tolerance = 0;
        int32_t kp = 50;
        int32_t ki = 0;
        int32_t kd = 0;
    };

    void SetUp() override {
        mock_millis = 1000;
    }

    void configure(const PidParams& p) {
        pid.setup(p.setpoint, p.tolerance, p.kp, p.ki, p.kd);
    }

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
    configure({.setpoint = 100, .kp = 0, .ki = 100});

    // Step 1: E = -100, dt = 500 ms -> Esum = -50000 -> yi = 100 * -0.00001 * (-50000) = 50
    step(200, 500);
    EXPECT_EQ(pid.getY(), 50);

    // Step 2: E = -100, dt = 500 ms -> Esum = -100000 -> yi = 100
    step(200, 500);
    EXPECT_EQ(pid.getY(), 100);
}

// Verify derivative term reacts to error rate of change
TEST_F(PidTest, DerivativeReactsToErrorChange) {
    configure({.setpoint = 100, .kp = 0, .kd = 100});

    // Step 1: E = -100, Ealt = 0, dt = 1000 ms -> dE = -100
    // yd = Kd * -0.01 * (dE / Ta) = 100 * -0.01 * (-100 / 1000) = 0.1 -> clamped to 0 (< Ymin)
    step(200, 1000);
    EXPECT_EQ(pid.getY(), 0);

    // Step 2: E = -100 again -> dE = 0 -> no derivative action
    step(200, 1000);
    EXPECT_EQ(pid.getY(), 0);
}

// Verify derivative term with fast sampling rate (dt = 10 ms)
TEST_F(PidTest, DerivativeScalesWithShortSampleTime) {
    configure({.setpoint = 100, .kp = 0, .kd = 1000});

    // E = -100, Ealt = 0, dt = 10 ms -> yd = 1000 * -0.01 * (-100 / 10) = 100
    step(200, 10);
    EXPECT_EQ(pid.getY(), 100);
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
    configure({.setpoint = 100, .kp = 0, .ki = 100});
    step(200, 1000); // Esum = -100000 -> Y = 100
    ASSERT_EQ(pid.getY(), 100);

    // Reconfigure and run with zero error -> Y must drop to 0 if Esum was reset
    configure({.setpoint = 100, .kp = 0, .ki = 100});
    step(100, 1000);
    EXPECT_EQ(pid.getY(), 0);
}

/*
// Clamp positive output to Ymax (16000)
TEST_F(PidTest, PositiveOutputIsClampedToYmax) {
    configure({.setpoint = 0, .kp = 1000});

    // E = -2000 -> yp = 1000 * -0.01 * (-2000) = 20000 > Ymax
    step(2000);

    EXPECT_EQ(pid.getY(), 16000);
}

// Clamp negative output to -Ymax (-16000) -> catches sign bug
TEST_F(PidTest, NegativeOutputIsClampedToNegativeYmax) {
    configure({.setpoint = 2000, .kp = 1000});

    // E = 2000 -> yp = 1000 * -0.01 * 2000 = -20000 < -Ymax
    step(0);

    EXPECT_EQ(pid.getY(), -16000);
}

// Clamp negative integral windup to -EsumMax (-100000) -> catches sign bug
TEST_F(PidTest, NegativeIntegralWindupIsClampedToNegativeEsumMax) {
    configure({.setpoint = 200, .kp = 0, .ki = 100});

    // Step 1: E = 200, dt = 1000 ms -> Esum = 200 * 1000 = 200000 (clamped to 100000)
    // Wait: for negative Esum, measuredValue must be > setpoint (E < 0):
    // Let's use setpoint = 0, measured = 200 -> E = -200, dt = 1000 ms -> Esum = -200000
    configure({.setpoint = 0, .kp = 0, .ki = 100});
    step(200, 1000);

    // Esum must be clamped to -100000 (not +100000).
    // Next step with E = -100, dt = 1000 ms -> Esum = -100000 + (-100000) = -200000 -> clamped to -100000
    // yi = Ki * -0.00001 * Esum = 100 * -0.00001 * (-100000) = 100
    step(100, 1000);

    EXPECT_EQ(pid.getY(), 100);
}*/

int main(int argc, char **argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
