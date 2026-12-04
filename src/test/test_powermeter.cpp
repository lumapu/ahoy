#include <gtest/gtest.h>

#include "plugins/JsonHelper.hpp"

TEST(PowermeterJsonTest, ReadsTotalAndPhasePower) {
    JsonDocument payload;
    ASSERT_FALSE(deserializeJson(payload, R"({"total_power":120,"emeters":[{"power":-30}]})"));

    float watts = 0;
    ASSERT_TRUE(jsonHelper::evaluateJsonExpression(payload, "total_power", watts));
    EXPECT_FLOAT_EQ(watts, 120.0f);
    ASSERT_TRUE(jsonHelper::evaluateJsonExpression(payload, "emeters[0].power", watts));
    EXPECT_FLOAT_EQ(watts, -30.0f);
}

TEST(PowermeterJsonTest, DistinguishesZeroFromMissingOrInvalidPower) {
    JsonDocument payload;
    ASSERT_FALSE(deserializeJson(payload, R"({"total_power":0,"invalid_power":"offline"})"));

    float watts = 42.0f;
    ASSERT_TRUE(jsonHelper::evaluateJsonExpression(payload, "total_power", watts));
    EXPECT_FLOAT_EQ(watts, 0.0f);
    EXPECT_FALSE(jsonHelper::evaluateJsonExpression(payload, "missing_power", watts));
    EXPECT_FALSE(jsonHelper::evaluateJsonExpression(payload, "invalid_power", watts));
}
