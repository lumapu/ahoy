#include <gtest/gtest.h>
#include <optional>

// Enable the plugin code only in this native test translation unit.
#define ENABLE_PLUGIN_POWERMETER
#define ENABLE_PLUGIN_ZEROEXPORT

#include "dataManager/DataRegistry.cpp"
#include "dataManager/DataStore.cpp"
#include "plugins/zeroExport/ZeroExport_Cfg.cpp"
#include "plugins/zeroExport/ZeroExport_Cfg_Inverter.cpp"

#undef ENABLE_PLUGIN_ZEROEXPORT
#undef ENABLE_PLUGIN_POWERMETER

namespace {
constexpr auto PowerSum = Powermeter_DataField::PowerSum;
constexpr auto PowerTtl = DataManagement::DataRegistry::DefaultTtlPowermeter;

class PowermeterDataStoreTest : public ::testing::Test {
protected:
    static constexpr uint8_t MeterId = 7;
    DataManagement::DataStore data;
    const DataManagement::SubscriptionTopic topic =
        DataManagement::SubscriptionTopic::makePowermeter(MeterId, PowerSum);
    const uint32_t previousTimestamp = Timer.getTimestamp();

    void SetUp() override { Timer.setTimestamp(1000); }
    void TearDown() override { Timer.setTimestamp(previousTimestamp); }
};
} // namespace

TEST(ZeroExportBufferTest, AveragesAndConsumesFullPowerWindow) {
    ZeroExport_Cfg cfg{0};
    cfg.pmValues = ZeroExport_Cfg::pmBufferValuesMax;

    for (const int32_t watts : {80, 90, 100, 110, 120}) {
        cfg.setPower(PowerSum, watts);
    }

    ASSERT_EQ(cfg.getPowerNewValues(PowerSum), cfg.pmValues);
    EXPECT_EQ(cfg.getPowerAvg(PowerSum), 100);
    EXPECT_EQ(cfg.getPowerNewValues(PowerSum), 0);
}

TEST_F(PowermeterDataStoreTest, RefreshesTimestampWhenPowerStaysEqual) {
    data.set(topic, 120, PowerTtl);
    DataManagement::DataPoint point;
    ASSERT_TRUE(data.getData(topic, point));
    EXPECT_EQ(point.timestamp, 1000U);
    EXPECT_FLOAT_EQ(point.value, 120.0f);

    Timer.setTimestamp(1001);
    data.set(topic, 120, PowerTtl);
    ASSERT_TRUE(data.getData(topic, point));
    EXPECT_EQ(point.timestamp, 1001U);
    EXPECT_EQ(point.lastChangeTimestamp, 1000U);
    EXPECT_FLOAT_EQ(point.value, 120.0f);
}

TEST_F(PowermeterDataStoreTest, KeepsMeterIdsAndExpirySeparate) {
    data.set(topic, 120, PowerTtl);
    Timer.setTimestamp(1000 + PowerTtl);
    const auto otherMeter = DataManagement::SubscriptionTopic::makePowermeter(MeterId + 1, PowerSum);
    data.set(otherMeter, 80, PowerTtl);

    DataManagement::DataPoint point;
    ASSERT_TRUE(data.getData(topic, point));
    EXPECT_FLOAT_EQ(point.value, 120.0f);
    EXPECT_FALSE(point.isValid(Timer.getTimestamp()));
    ASSERT_TRUE(data.getData(otherMeter, point));
    EXPECT_FLOAT_EQ(point.value, 80.0f);
    EXPECT_TRUE(point.isValid(Timer.getTimestamp()));
}
