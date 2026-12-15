//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>

// Match the DataStore and SubscriptionTopic configuration in test_zeroexport.cpp.
#define ENABLE_PLUGIN_POWERMETER
#include "dataManager/Subscriber/MqttSubscriber.hpp"
#undef ENABLE_PLUGIN_POWERMETER

#include "utils/mqttHelper.h"
#include "utils/Scheduler.hpp"

TEST(MqttTopicTest, MatchesOnlyTheExactTopicWithoutWildcards) {
    const std::string filter = "shellypro3em/status/em:0";
    EXPECT_TRUE(mqttHelper::matchTopic(filter, "shellypro3em/status/em:0"));
    EXPECT_FALSE(mqttHelper::matchTopic(filter, "shellypro3em/status/emdata:0"));
    EXPECT_FALSE(mqttHelper::matchTopic(filter, "shellypro3em/status"));
    EXPECT_FALSE(mqttHelper::matchTopic(filter, "shellypro3em/status/em:0/extra"));
}

TEST(MqttTopicTest, PlusMatchesOneLevelAndHashMatchesRemainingLevels) {
    EXPECT_TRUE(mqttHelper::matchTopic("tele/+/SENSOR", "tele/meter/SENSOR"));
    EXPECT_FALSE(mqttHelper::matchTopic("tele/+/SENSOR", "tele/SENSOR"));
    EXPECT_FALSE(mqttHelper::matchTopic("tele/+/SENSOR", "tele/site/meter/SENSOR"));
    EXPECT_TRUE(mqttHelper::matchTopic("shelly/#", "shelly"));
    EXPECT_TRUE(mqttHelper::matchTopic("shelly/#", "shelly/emeter/0/power"));
    EXPECT_FALSE(mqttHelper::matchTopic("shelly/#", "shelly-backup/emeter/0/power"));
}

TEST(MqttPayloadTest, AcceptsBooleanValuesAndPreservesSettingOnInvalidInput) {
    bool value = false;
    ASSERT_TRUE(mqttHelper::getBoolProperty("true", &value, sizeof(value)));
    EXPECT_TRUE(value);
    ASSERT_TRUE(mqttHelper::getBoolProperty("0", &value, sizeof(value)));
    EXPECT_FALSE(value);
    ASSERT_TRUE(mqttHelper::getBoolProperty("1", &value, sizeof(value)));
    EXPECT_TRUE(value);
    EXPECT_FALSE(mqttHelper::getBoolProperty("on", &value, sizeof(value)));
    EXPECT_TRUE(value);
    ASSERT_TRUE(mqttHelper::getBoolProperty("false", &value, sizeof(value)));
    EXPECT_FALSE(value);
}

TEST(MqttPayloadTest, RejectsValuesOutsideTheIntegerSettingRange) {
    uint8_t value = 0;
    ASSERT_TRUE(mqttHelper::getIntProperty("255", &value, sizeof(value)));
    EXPECT_EQ(value, 255);
    EXPECT_FALSE(mqttHelper::getIntProperty("256", &value, sizeof(value)));
    EXPECT_EQ(value, 255);
    EXPECT_FALSE(mqttHelper::getIntProperty("-1", &value, sizeof(value)));
    EXPECT_EQ(value, 255);
}

TEST(MqttPayloadTest, TerminatesTruncatedTextWithinTheSettingBuffer) {
    char buffer[] = {'_', '_', '_', '_', '!'};
    ASSERT_TRUE(mqttHelper::getCharProperty("meter", buffer, 4));
    EXPECT_EQ(std::string(buffer, 4), std::string("met\0", 4));
    EXPECT_EQ(buffer[4], '!');
}

namespace {
using DataManagement::DataPoint;
using DataManagement::SubscriptionTopic;
using Category = SubscriptionTopic::Category;
using Channel  = AhoyLib::InverterCategory;
using Field    = AhoyLib::InverterField;
using Batch    = std::map<SubscriptionTopic, DataPoint>;

class MqttSubscriberTest : public ::testing::Test {
    protected:
        const SubscriptionTopic power    = SubscriptionTopic::makeInverter(7, Channel::AcChannel, Field::Power);
        const SubscriptionTopic complete = SubscriptionTopic::makeInverter(7, Channel::Status, Field::PayloadComplete);
        const SubscriptionTopic meter    = SubscriptionTopic::makePowermeter(7, Powermeter_DataField::PowerSum);
        std::vector<Batch> batches;
        DataManagement::MqttSubscriber subscriber {[this](Batch&& batch) { batches.push_back(std::move(batch)); }};
        const uint32_t previousTimestamp = Timer.getTimestamp();

        void SetUp() override {
            Data.clear();
            Timer.setTimestamp(1000);
            ASSERT_TRUE(Data.subscribe(&subscriber));
        }

        void TearDown() override {
            Data.unsubscribe(&subscriber);
            Data.clear();
            Timer.setTimestamp(previousTimestamp);
        }
};
} // namespace

TEST_F(MqttSubscriberTest, FlushesLatestInverterValuesOnPayloadComplete) {
    Data.set(power, 100);
    Data.set(power, 120);
    Data.set(meter, 250);
    EXPECT_TRUE(batches.empty());

    Data.set(complete, 1);
    ASSERT_EQ(batches.size(), 1U);
    ASSERT_EQ(batches.front().count(power), 1U);
    EXPECT_EQ(batches.front().size(), 1U);
    EXPECT_FLOAT_EQ(batches.front().at(power).value, 120.0f);
    EXPECT_EQ(batches.front().at(power).timestamp, 1000U);

    const auto voltage = SubscriptionTopic::makeInverter(7, Channel::AcChannel, Field::Voltage);
    Data.set(voltage, 230);
    Data.set(complete, 1);
    ASSERT_EQ(batches.size(), 2U);
    EXPECT_EQ(batches.back().size(), 1U);
    EXPECT_EQ(batches.back().count(voltage), 1U);
}

TEST_F(MqttSubscriberTest, SnapshotIncludesInverterDataTotalsAndInfo) {
    const SubscriptionTopic sum {Category::InverterSum, static_cast<uint8_t>(Channel::Total),
                                 static_cast<uint8_t>(Field::Power), SubscriptionTopic::ALL};
    const SubscriptionTopic info {Category::InverterInfo, static_cast<uint8_t>(Channel::Version),
                                  static_cast<uint8_t>(Field::FirmwareVersion), 7};
    Data.set(power, 120);
    Data.set(sum, 200);
    Data.set(info, 123);
    Data.set(meter, 250);
    Data.set(complete, 1);
    batches.clear();

    Batch snapshot;
    subscriber.getAllData([&snapshot](Batch&& batch) { snapshot.merge(batch); });

    EXPECT_TRUE(batches.empty());
    ASSERT_EQ(snapshot.size(), 3U);
    ASSERT_EQ(snapshot.count(power), 1U);
    ASSERT_EQ(snapshot.count(sum), 1U);
    ASSERT_EQ(snapshot.count(info), 1U);
    EXPECT_FLOAT_EQ(snapshot.at(power).value, 120.0f);
    EXPECT_FLOAT_EQ(snapshot.at(sum).value, 200.0f);
    EXPECT_FLOAT_EQ(snapshot.at(info).value, 123.0f);
}
