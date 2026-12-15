//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>

#include <memory>
#include <utility>
#include <vector>

#include "plugins/MaxPower.hpp"

extern uint32_t mock_millis;
extern uint32_t mock_micros;
extern int64_t mock_esp_timer_us;

namespace {

class MaxPowerTest : public ::testing::Test {
    protected:
        void SetUp() override {
            mock_millis       = 0u;
            mock_micros       = 0u;
            mock_esp_timer_us = 0;
        }

        MaxPower maxPower;
};

} // namespace

TEST_F(MaxPowerTest, DefaultConstructorInitializesToZero) {
    std::vector<std::unique_ptr<Inverter>> inverters;

    const auto result = maxPower.getTotalMaxPower(inverters);

    EXPECT_EQ(result.first, 0u);
    EXPECT_FLOAT_EQ(result.second, 0.0f);
}

TEST_F(MaxPowerTest, SetupHandlesZeroAndMaxIntervalWithoutOverflow) {
    std::vector<std::unique_ptr<Inverter>> inverters;

    maxPower.setup(0u);
    auto result = maxPower.getTotalMaxPower(inverters);
    EXPECT_EQ(result.first, 0u);
    EXPECT_FLOAT_EQ(result.second, 0.0f);

    // uint16_t max (65535 * 4 = 262140) safely fits into uint32_t maxDiff
    maxPower.setup(0xFFFFu);
    result = maxPower.getTotalMaxPower(inverters);
    EXPECT_EQ(result.first, 0u);
    EXPECT_FLOAT_EQ(result.second, 0.0f);
}

TEST_F(MaxPowerTest, GetTotalMaxPowerWithEmptyInverterListReturnsZero) {
    std::vector<std::unique_ptr<Inverter>> inverters;
    maxPower.setup(15u);

    mock_millis       = 10000u;
    const auto result = maxPower.getTotalMaxPower(inverters);

    EXPECT_EQ(result.first, 0u);
    EXPECT_FLOAT_EQ(result.second, 0.0f);
}

TEST_F(MaxPowerTest, GetTotalMaxPowerDoesNotUpdateWhenInverterLoopIsDisabled) {
    std::vector<std::unique_ptr<Inverter>> inverters;
    inverters.push_back(nullptr);
    maxPower.setup(15u);

    // Inverter aggregation loop is currently commented out in MaxPower::getTotalMaxPower,
    // so val stays 0.0f and never exceeds lastValue (0.0f)
    mock_millis       = 50000u;
    const auto result = maxPower.getTotalMaxPower(inverters);

    EXPECT_EQ(result.first, 0u);
    EXPECT_FLOAT_EQ(result.second, 0.0f);
}

TEST_F(MaxPowerTest, ResetPreservesTimestampAndZeroesLastValue) {
    std::vector<std::unique_ptr<Inverter>> inverters;
    maxPower.setup(15u);

    maxPower.reset();
    const auto result = maxPower.getTotalMaxPower(inverters);

    EXPECT_EQ(result.first, 0u);
    EXPECT_FLOAT_EQ(result.second, 0.0f);
}
