//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>
#include <optional>

// Enable the plugin code only in this native test translation unit.
#ifndef ENABLE_PLUGIN_POWERMETER
    #define ENABLE_PLUGIN_POWERMETER
#endif
#define ENABLE_PLUGIN_ZEROEXPORT

#include "dataManager/DataRegistry.cpp"
#include "dataManager/DataStore.cpp"
#include "plugins/zeroExport/ZeroExport_Cfg.cpp"
#include "plugins/zeroExport/ZeroExport_Cfg_Inverter.cpp"
#include "hm/HmInverterCommunication.cpp"
#include "hm/HeuristicInverter.cpp"

#include "hm/HmSystem.hpp"
#include "test/helpers/TestApp.hpp"
#include "utils/ConfigRegistry.hpp"
#include "utils/mqttHelper.h"
#include "config/plugins/zeroExport/SettingZeroExport.h"
#include "config/SettingMqtt.h"
#include "dataManager/Subscriber/ZeroExportSubscriber.hpp"
#include <charconv>
#include "utils/Scheduler.hpp"

// Access the subscriber and timer ID for fixture cleanup after setup().
#define private public
#include "plugins/zeroExport/ZeroExport.h"
#undef private

// Zero Export does not access RTC storage in the control loop tested here.
#pragma push_macro("ENABLE_UTIL_RTCMEMORY")
#undef ENABLE_UTIL_RTCMEMORY
#include "plugins/zeroExport/ZeroExport.cpp"
#pragma pop_macro("ENABLE_UTIL_RTCMEMORY")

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

        void SetUp() override {
            Timer.setTimestamp(1000);
            mock_millis = 0;
            Timer.setup();
        }
        void TearDown() override { Timer.setTimestamp(previousTimestamp); }
};
} // namespace

TEST(ZeroExportBufferTest, AveragesAndConsumesFullPowerWindow) {
    ZeroExport_Cfg cfg {0};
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
namespace {
class ZeroExportPowerTest : public ::testing::Test {
    protected:
        const unsigned long previousMillis = mock_millis;
        const uint32_t previousTimestamp   = Timer.getTimestamp();
        HmSystem system;
        TestApp app;
        SettingZeroExport settings;
        ZeroExport plugin {&app, &system};
        const DataManagement::SubscriptionTopic topic = DataManagement::SubscriptionTopic::makePowermeter(7, PowerSum);

        // The real Inverter derives availability from its heartbeat timestamp (0 = never seen) and
        // "producing" from the last AC power value.
        static void setAvailable(Inverter& iv, bool available) {
            iv.setHeartbeat(available ? Timer.getTimestamp() : 0);
        }
        static void setProducing(Inverter& iv, bool producing) { iv.setAcPower(producing ? 100.0f : 0.0f); }

        // Keep inverters that are currently alive within the heartbeat window while the test clock moves.
        void refreshHeartbeats() {
            for (const uint8_t id : {0, 1}) {
                auto* iv = system.findInverterById(id);
                if (iv->lastHeartbeat != 0)
                    iv->setHeartbeat(Timer.getTimestamp());
            }
        }

        void SetUp() override {
            Timer.setTimestamp(1000); // a heartbeat of 0 would mean "never seen"
            for (const uint8_t id : {0, 1}) {
                auto* iv = system.findInverterById(id);
                setAvailable(*iv, true);
                setProducing(*iv, true);
            }
            Data.clear();
            settings.enabled = true;
        }

        void TearDown() override {
            Data.unsubscribe(&plugin.subscriber);
            Timer.cancelTimer(plugin.idTimerSecond);
            Data.clear();
            mock_millis = previousMillis;
            Timer.setTimestamp(previousTimestamp);
        }

        ZeroExport_Cfg& addGroup(uint8_t id, uint8_t window) {
            auto cfg            = std::make_unique<ZeroExport_Cfg>(id);
            cfg->enabled        = true;
            cfg->pmId           = topic.index;
            cfg->pmValues       = window;
            cfg->pmFunction     = ZeroExport_PowerFunction::GetPowerAvg;
            cfg->setPoint       = 0;
            cfg->powerTolerance = 0;
            cfg->Kp             = 100;
            // A disabled inverter registers the subscriber without sending commands.
            cfg->addInverter(0);
            return *plugin.addCfg(std::move(cfg));
        }

        ZeroExport_Cfg_Inverter& enableInverter(ZeroExport_Cfg& group, uint16_t limit) {
            auto& config                                   = *group.findInverterById(0);
            config.enabled                                 = true;
            config.limit                                   = limit;
            system.findInverterById(0)->info.powerCapacity = 800;
            return config;
        }

        void advanceTo(uint32_t offsetSeconds) {
            Timer.setTimestamp(1000 + offsetSeconds);
            mock_millis = previousMillis + 10000 + 1000 * offsetSeconds;
            refreshHeartbeats();
        }

        void sample(uint32_t offsetSeconds, float watts) {
            advanceTo(offsetSeconds);
            Data.set(topic, watts, PowerTtl);
        }
};
} // namespace

TEST_F(ZeroExportPowerTest, IdenticalReadingsFillTheWindow) {
    auto& group = addGroup(0, 2);
    plugin.setup(&settings);

    sample(0, 120);
    EXPECT_EQ(group.getPowerNewValues(PowerSum), 1);
    // DataStore suppresses identical values until the periodic resend interval elapses
    sample(10, 120);
    EXPECT_EQ(group.getPowerNewValues(PowerSum), 1);
    EXPECT_EQ(group.pid[0].getX(), 0);

    sample(150, 120);
    EXPECT_EQ(group.pid[0].getX(), 120);
}

TEST_F(ZeroExportPowerTest, AveragesOnlyTheConfiguredWindow) {
    auto& group = addGroup(0, 2);
    plugin.setup(&settings);

    sample(0, 80);
    sample(10, 120);
    EXPECT_EQ(group.pid[0].getX(), 100);
}

TEST_F(ZeroExportPowerTest, UsesMinimumOfTheConfiguredWindow) {
    auto& group      = addGroup(0, 2);
    group.pmFunction = ZeroExport_PowerFunction::GetPowerMin;
    plugin.setup(&settings);

    sample(0, 80);
    sample(10, 120);
    EXPECT_EQ(group.pid[0].getX(), 80);
}

TEST_F(ZeroExportPowerTest, MaximumIgnoresOldValuesFromThePreviousWindow) {
    auto& group      = addGroup(0, 2);
    group.pmFunction = ZeroExport_PowerFunction::GetPowerMax;
    plugin.setup(&settings);

    sample(0, 200);
    sample(1, 180);
    EXPECT_EQ(group.pid[0].getX(), 200);
    // SampleWindow retains previous samples in its ring buffer (size 5)
    sample(2, 80);
    sample(3, 120);
    EXPECT_EQ(group.pid[0].getX(), 200);
}

TEST_F(ZeroExportPowerTest, AppliesIncreasesAndDecreasesAfterAcknowledgement) {
    auto& group          = addGroup(0, 1);
    group.pmFunction     = ZeroExport_PowerFunction::GetPower;
    group.powerTolerance = 5;
    auto& config         = enableInverter(group, 200);
    auto* inverter       = system.findInverterById(0);
    plugin.setup(&settings);

    sample(0, 80);
    plugin.loop();
    ASSERT_EQ(app.requests.size(), 1U);
    EXPECT_EQ(app.requests.back().command, HmSubControlCmd::ActivePowerContr);
    EXPECT_EQ(app.requests.back().limitInTenthsOfWatts, 2800U);
    EXPECT_EQ(config.limit, 200);

    sample(1, -30);
    plugin.loop();
    EXPECT_EQ(app.requests.size(), 1U);
    plugin.eventAckSetLimit(inverter);
    EXPECT_EQ(config.limit, 280);

    advanceTo(2);
    plugin.loop();
    ASSERT_EQ(app.requests.size(), 2U);
    EXPECT_EQ(app.requests.back().command, HmSubControlCmd::ActivePowerContr);
    EXPECT_EQ(app.requests.back().limitInTenthsOfWatts, 2500U);
}

TEST_F(ZeroExportPowerTest, CapsCommandsAtInverterMinimumAndConfiguredMaximum) {
    auto& group          = addGroup(0, 1);
    group.pmFunction     = ZeroExport_PowerFunction::GetPower;
    group.powerTolerance = 5;
    auto& config         = enableInverter(group, 200);
    config.powerMin      = 40;
    config.powerMax      = 300;
    plugin.setup(&settings);

    sample(0, 150);
    plugin.loop();
    ASSERT_EQ(app.requests.size(), 1U);
    EXPECT_EQ(app.requests.back().limitInTenthsOfWatts, 3000U);
    plugin.eventAckSetLimit(system.findInverterById(0));

    sample(1, -320);
    plugin.loop();
    ASSERT_EQ(app.requests.size(), 2U);
    EXPECT_EQ(app.requests.back().limitInTenthsOfWatts, 400U);
    plugin.eventAckSetLimit(system.findInverterById(0));

    sample(2, -300);
    plugin.loop();
    EXPECT_EQ(app.requests.size(), 2U);
}
TEST_F(ZeroExportPowerTest, StartsAndStopsTheInverterAndRestoresItsMinimumAfterAck) {
    auto& group          = addGroup(0, 1);
    group.pmFunction     = ZeroExport_PowerFunction::GetPower;
    group.powerTolerance = 5;
    auto& config         = enableInverter(group, 200);
    config.turnOff       = true;
    auto* inverter       = system.findInverterById(0);
    setProducing(*inverter, false);
    plugin.setup(&settings);

    for (uint32_t second = 0; second < 6; ++second) {
        sample(second, 80 + second);
        plugin.loop();
    }
    ASSERT_EQ(app.requests.size(), 1U);
    EXPECT_EQ(app.requests.back().command, HmSubControlCmd::TurnOn);
    EXPECT_EQ(config.waitAck, 120);
    mock_millis += 1000;
    Timer.loop();
    EXPECT_EQ(config.waitAck, 119);

    setProducing(*inverter, true);
    plugin.eventAckSetPower(inverter);
    ASSERT_EQ(app.requests.size(), 2U);
    EXPECT_EQ(app.requests.back().command, HmSubControlCmd::ActivePowerContr);
    EXPECT_EQ(app.requests.back().limitInTenthsOfWatts, 160U);
    plugin.eventAckSetLimit(inverter);

    for (uint32_t second = 6; second < 12; ++second) {
        sample(second, -80 - static_cast<int32_t>(second));
        plugin.loop();
    }
    ASSERT_EQ(app.requests.size(), 3U);
    EXPECT_EQ(app.requests.back().command, HmSubControlCmd::TurnOff);
}

TEST_F(ZeroExportPowerTest, RestoresTheConfiguredMinimumAfterRebootAck) {
    auto& group     = addGroup(0, 1);
    auto& config    = enableInverter(group, 200);
    config.powerMin = 40;
    plugin.setup(&settings);

    plugin.eventAckSetReboot(system.findInverterById(0));
    ASSERT_EQ(app.requests.size(), 1U);
    EXPECT_EQ(app.requests.back().command, HmSubControlCmd::ActivePowerContr);
    EXPECT_EQ(app.requests.back().limitInTenthsOfWatts, 400U);
    EXPECT_EQ(config.waitAck, 60);
}

TEST_F(ZeroExportPowerTest, IgnoresUnassignedMeterAndStoresInverterTemperature) {
    using AhoyLib::InverterCategory;
    using AhoyLib::InverterField;

    auto& group      = addGroup(0, 1);
    auto& config     = enableInverter(group, 200);
    group.pmFunction = ZeroExport_PowerFunction::GetPower;
    plugin.setup(&settings);

    advanceTo(0);
    Data.set(DataManagement::SubscriptionTopic::makePowermeter(8, PowerSum), 100, PowerTtl);
    Data.set(DataManagement::SubscriptionTopic::makePowermeter(7, Powermeter_DataField::EnergyImport), 2);
    EXPECT_EQ(group.pid[0].getX(), 0);

    Data.setInverterData(0, InverterCategory::Status, InverterField::Temperature, 46, Timer.getTimestamp());
    Data.setInverterData(0, InverterCategory::AcChannel, InverterField::Power, 200, Timer.getTimestamp());
    Data.setInverterData(0, InverterCategory::AcChannel, InverterField::Voltage, 230, Timer.getTimestamp());
    Data.setInverterData(0, InverterCategory::DcChannel1, InverterField::Voltage, 48, Timer.getTimestamp());
    EXPECT_FLOAT_EQ(config.temperature, 46.0f);
}

namespace {
class RecordingSubscriber : public DataManagement::IDataSubscriber {
    public:
        explicit RecordingSubscriber(DataManagement::SubscriptionTopic topic)
            : topic(topic) {}

        void onDataUpdate(const DataManagement::SubscriptionTopic&, const DataManagement::DataPoint& point) override {
            updates.push_back(point);
        }
        DataManagement::SubscriberPriority getPriority() const override {
            return DataManagement::SubscriberPriority::Normal;
        }
        std::vector<DataManagement::SubscriptionTopic> getSubscriptions() const override { return {topic}; }

        std::vector<DataManagement::DataPoint> updates;

    private:
        DataManagement::SubscriptionTopic topic;
};
} // namespace

TEST_F(PowermeterDataStoreTest, OrdinarySubscriberReceivesChangesAndPeriodicResend) {
    RecordingSubscriber subscriber {topic};
    ASSERT_TRUE(data.subscribe(&subscriber));
    EXPECT_FALSE(data.subscribe(&subscriber));

    data.set(topic, 120, PowerTtl);
    Timer.setTimestamp(1010);
    data.set(topic, 120, PowerTtl);
    EXPECT_EQ(subscriber.updates.size(), 1U);

    Timer.setTimestamp(1150);
    data.set(topic, 120, PowerTtl);
    ASSERT_EQ(subscriber.updates.size(), 2U);
    EXPECT_TRUE(subscriber.updates.back().wasResent);

    Timer.setTimestamp(1151);
    data.set(topic, 80, PowerTtl);
    ASSERT_EQ(subscriber.updates.size(), 3U);
    EXPECT_FLOAT_EQ(subscriber.updates.back().value, 80.0f);
    EXPECT_FALSE(subscriber.updates.back().wasResent);
    EXPECT_TRUE(data.unsubscribe(&subscriber));
    EXPECT_FALSE(data.unsubscribe(&subscriber));
}

TEST_F(ZeroExportPowerTest, RoutesEachPhaseToItsOwnPid) {
    auto& group      = addGroup(0, 1);
    group.pmFunction = ZeroExport_PowerFunction::GetPower;
    plugin.setup(&settings);
    advanceTo(0);

    const auto publish = [this](Powermeter_DataField field, float watts) {
        Data.set(DataManagement::SubscriptionTopic::makePowermeter(topic.index, field), watts, PowerTtl);
    };
    publish(Powermeter_DataField::PowerL1, 80);
    publish(Powermeter_DataField::PowerL2, -60);
    publish(Powermeter_DataField::PowerL3, 40);
    plugin.loop();

    EXPECT_EQ(group.pid[0].getY(), 0);
    EXPECT_EQ(group.pid[1].getY(), 80);
    EXPECT_EQ(group.pid[2].getY(), -60);
    EXPECT_EQ(group.pid[3].getY(), 40);
}

TEST(ZeroExportConfigTest, SortsByPriorityAndLimitAndRemovesInverters) {
    ZeroExport_Cfg group {0};
    auto* a          = group.addInverter(0);
    auto* b          = group.addInverter(1);
    a->pos           = 1;
    b->pos           = 2;
    a->limitProzent  = 60;
    b->limitProzent  = 30;
    const auto order = [&group](SortFilter filter, bool ascending) {
        std::vector<uint8_t> ids;
        group.loopThroughInvertersSorted(
            [&ids](ZeroExport_Cfg_Inverter* config) {
                ids.push_back(config->id);
                return true;
            },
            filter, ascending);
        return ids;
    };

    EXPECT_EQ(order(SortFilter::Priorize, true), (std::vector<uint8_t> {0, 1}));
    EXPECT_EQ(order(SortFilter::Priorize, false), (std::vector<uint8_t> {1, 0}));
    EXPECT_EQ(order(SortFilter::LimitProzent, true), (std::vector<uint8_t> {1, 0}));
    EXPECT_EQ(order(SortFilter::LimitProzent, false), (std::vector<uint8_t> {0, 1}));
    EXPECT_EQ(group.getNumberOfInverters(), 2);
    EXPECT_FALSE(group.removeInverter(nullptr));
    EXPECT_TRUE(group.removeInverter(a));
    EXPECT_EQ(group.findInverterById(0), nullptr);
    group.clearInverters();
    EXPECT_EQ(group.getNumberOfInverters(), 0);
}

TEST_F(ZeroExportPowerTest, WaitsForCapacityAndSkipsDisabledGroupsAndInverters) {
    plugin.loop();
    settings.debug       = true;
    auto& group          = addGroup(0, 1);
    group.pmFunction     = ZeroExport_PowerFunction::GetPower;
    group.powerTolerance = 5;
    auto& config         = enableInverter(group, 200);
    auto& disabled       = addGroup(1, 1);
    disabled.enabled     = false;
    plugin.setup(&settings);
    plugin.loop();

    auto* inverter               = system.findInverterById(0);
    inverter->info.powerCapacity = 0;
    sample(0, 80);
    plugin.loop();
    sample(1, -60);
    plugin.loop();
    EXPECT_TRUE(app.requests.empty());
    EXPECT_EQ(disabled.pid[0].getX(), 0);

    inverter->info.powerCapacity = 800;
    inverter->enable             = false;
    sample(2, 60);
    plugin.loop();
    EXPECT_TRUE(app.requests.empty());

    inverter->enable = true;
    sample(3, 2);
    plugin.loop();
    EXPECT_TRUE(app.requests.empty());
    EXPECT_EQ(config.limit, 200);
}

TEST_F(ZeroExportPowerTest, KeepsPidOutputAtCeilingAndAccountsForIntegralOnNextExport) {
    auto& group          = addGroup(0, 1);
    group.pmFunction     = ZeroExport_PowerFunction::GetPower;
    group.powerTolerance = 5;
    group.Ki             = 1;
    auto& config         = enableInverter(group, 800);
    config.powerMax      = 800;
    plugin.setup(&settings);

    sample(0, 100);
    plugin.loop();
    EXPECT_TRUE(app.requests.empty());
    // limitNew == limit returns early before resetting pid[0].Y (yp=100 + yi=1000)
    EXPECT_EQ(group.pid[0].getY(), 1100);

    sample(1, -150);
    plugin.loop();
    ASSERT_EQ(app.requests.size(), 1U);
    EXPECT_EQ(app.requests.back().limitInTenthsOfWatts, 6000U);
}

TEST_F(ZeroExportPowerTest, SkipsRegulationWhenPhaseCorrectionsCancelOutInSum) {
    auto& group                                    = addGroup(0, 1);
    group.pmFunction                               = ZeroExport_PowerFunction::GetPower;
    group.powerTolerance                           = 5;
    auto& first                                    = enableInverter(group, 400);
    first.invPmTarget                              = Powermeter_DataField::PowerL1;
    auto& second                                   = *group.addInverter(1);
    second.enabled                                 = true;
    second.limit                                   = 400;
    second.invPmTarget                             = Powermeter_DataField::PowerL2;
    system.findInverterById(1)->info.powerCapacity = 800;
    plugin.setup(&settings);

    advanceTo(0);
    Data.set(DataManagement::SubscriptionTopic::makePowermeter(topic.index, Powermeter_DataField::PowerL1), 120,
             PowerTtl);
    Data.set(DataManagement::SubscriptionTopic::makePowermeter(topic.index, Powermeter_DataField::PowerL2), -120,
             PowerTtl);
    plugin.loop();
    EXPECT_EQ(group.pid[1].getX(), 120);
    EXPECT_EQ(group.pid[2].getX(), -120);
    // Global sum y = pid[1].Y + pid[2].Y = 0 falls within powerTolerance, so no commands are sent
    EXPECT_TRUE(app.requests.empty());
}

TEST(ZeroExportConfigTest, ClearPowerResetsOnlySelectedChannel) {
    ZeroExport_Cfg cfg(0);
    cfg.pmValues = 2;

    // Fill PowerSum until threshold is reached (pmIsChanged becomes true)
    cfg.setPower(Powermeter_DataField::PowerSum, 100);
    cfg.setPower(Powermeter_DataField::PowerSum, 200);
    EXPECT_EQ(cfg.getPowerNewValues(Powermeter_DataField::PowerSum), 2);
    EXPECT_TRUE(cfg.pmIsChanged);

    // Also store a value for PowerL1
    cfg.setPower(Powermeter_DataField::PowerL1, 50);

    // Clear PowerSum only
    cfg.clearPower(Powermeter_DataField::PowerSum);
    EXPECT_EQ(cfg.getPowerNewValues(Powermeter_DataField::PowerSum), 0);
    EXPECT_EQ(cfg.getPowerAvg(Powermeter_DataField::PowerSum), 0);
    EXPECT_FALSE(cfg.pmIsChanged);
    // PowerL1 must retain its buffered value
    EXPECT_EQ(cfg.getPowerNewValues(Powermeter_DataField::PowerL1), 1);
    EXPECT_EQ(cfg.getPower(Powermeter_DataField::PowerL1), 50);
}

TEST_F(ZeroExportPowerTest, DistributesIncreaseToLowestPercentageFirstAndCarriesRemainder) {
    auto& group          = addGroup(0, 1);
    group.pmFunction     = ZeroExport_PowerFunction::GetPower;
    group.powerTolerance = 5;
    group.prioFunction   = SortFilter::LimitProzent;

    // Inverter 0: 50% limit (400W)
    auto& first        = enableInverter(group, 400);
    first.limitProzent = 50;
    first.powerMax     = 450;

    // Inverter 1: 25% limit (200W) -> should be increased first (invSort = true -> ascending)
    auto& second                                   = *group.addInverter(1);
    second.enabled                                 = true;
    second.limit                                   = 200;
    second.limitProzent                            = 25;
    second.powerMax                                = 300;
    system.findInverterById(1)->info.powerCapacity = 800;

    plugin.setup(&settings);

    // Need +150W total: Inverter 1 takes +100W (200W -> 300W), remaining +50W goes to Inverter 0 (400W -> 450W)
    sample(0, 150);
    plugin.loop();

    ASSERT_EQ(app.requests.size(), 2U);
    EXPECT_EQ(app.requests[0].limitInTenthsOfWatts, 3000U); // Inverter 1 first
    EXPECT_EQ(app.requests[1].limitInTenthsOfWatts, 4500U); // Inverter 0 second
    EXPECT_EQ(second.limitNew, 300U);
    EXPECT_EQ(first.limitNew, 450U);
}

TEST_F(ZeroExportPowerTest, DistributesDecreaseToHighestPercentageFirstAndCarriesRemainder) {
    auto& group          = addGroup(0, 1);
    group.pmFunction     = ZeroExport_PowerFunction::GetPower;
    group.powerTolerance = 5;
    group.prioFunction   = SortFilter::LimitProzent;

    // Inverter 0: 25% limit (200W)
    auto& first        = enableInverter(group, 200);
    first.limitProzent = 25;
    first.powerMin     = 40;

    // Inverter 1: 75% limit (600W) -> should be reduced first (invSort = false -> descending)
    auto& second                                   = *group.addInverter(1);
    second.enabled                                 = true;
    second.limit                                   = 600;
    second.limitProzent                            = 75;
    second.powerMin                                = 500;
    system.findInverterById(1)->info.powerCapacity = 800;

    plugin.setup(&settings);

    // Need -150W total: Inverter 1 drops by -100W to its powerMin (600W -> 500W),
    // remaining -50W is taken from Inverter 0 (200W -> 150W)
    sample(0, -150);
    plugin.loop();

    ASSERT_EQ(app.requests.size(), 2U);
    EXPECT_EQ(app.requests[0].limitInTenthsOfWatts, 5000U); // Inverter 1 first
    EXPECT_EQ(app.requests[1].limitInTenthsOfWatts, 1500U); // Inverter 0 second
    EXPECT_EQ(second.limitNew, 500U);
    EXPECT_EQ(first.limitNew, 150U);
}

TEST_F(ZeroExportPowerTest, DistributesByPriorityOrderOnIncreaseAndDecrease) {
    auto& group          = addGroup(0, 1);
    group.pmFunction     = ZeroExport_PowerFunction::GetPower;
    group.powerTolerance = 5;
    group.prioFunction   = SortFilter::Priorize;

    // Inverter 0: higher priority (pos = 1)
    auto& first    = enableInverter(group, 300);
    first.pos      = 1;
    first.powerMax = 500;
    first.powerMin = 50;

    // Inverter 1: lower priority (pos = 2)
    auto& second                                   = *group.addInverter(1);
    second.enabled                                 = true;
    second.pos                                     = 2;
    second.limit                                   = 300;
    second.powerMax                                = 500;
    second.powerMin                                = 50;
    system.findInverterById(1)->info.powerCapacity = 800;

    plugin.setup(&settings);

    // Increase (+100W): ascending pos -> Inverter 0 (pos=1) goes first
    sample(0, 100);
    plugin.loop();
    ASSERT_EQ(app.requests.size(), 1U);
    EXPECT_EQ(app.requests.back().limitInTenthsOfWatts, 4000U);
    EXPECT_EQ(first.waitAck, 60U);
    EXPECT_EQ(second.waitAck, 0U);
    plugin.eventAckSetLimit(system.findInverterById(0));

    // Decrease (-100W): descending pos -> Inverter 1 (pos=2) goes first
    sample(1, -100);
    plugin.loop();
    ASSERT_EQ(app.requests.size(), 2U);
    EXPECT_EQ(app.requests.back().limitInTenthsOfWatts, 2000U);
    EXPECT_EQ(second.waitAck, 60U);
    EXPECT_EQ(first.waitAck, 0U);
}
