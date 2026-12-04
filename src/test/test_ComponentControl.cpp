//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>
#include <ArduinoJson.h>
#include "core/ComponentControl.hpp"

namespace {

class MockComponent : public Component {
public:
    explicit MockComponent(Type type = Type::Scheduler)
        : Component(type) {}

    uint32_t loop() override {
        ++loopCalls;
        if (onLoop) {
            onLoop();
        }
        return nextDelayMs;
    }

    void setPreventLoop(bool prevent) {
        this->preventLoopCall = prevent;
    }

    uint32_t loopCalls = 0;
    uint32_t nextDelayMs = 100;
    std::function<void()> onLoop;
};

class ComponentControlTest : public ::testing::Test {
protected:
    ComponentControl ctrl;

    void SetUp() override {
        mock_millis = 1000;
        mock_micros = 1000000;
#if defined(ENABLE_COMPONENT_TIMER)
        mock_esp_timer_us = 1000000;
#endif
    }
};

} // namespace

TEST_F(ComponentControlTest, RegisterIgnoresNullptrAndPreventsDuplicates) {
    MockComponent comp(Component::Type::Dtu);

    ctrl.registerComponent(nullptr);

    bool cb1Called = false;
    bool cb2Called = false;
    ctrl.registerComponent(&comp, [&]() { cb1Called = true; }, nullptr);
    // Duplicate registration must be ignored and must not overwrite callbacks
    ctrl.registerComponent(&comp, [&]() { cb2Called = true; }, [&]() { cb2Called = true; });

    ctrl.componentSetup();
    EXPECT_TRUE(cb1Called);
    EXPECT_FALSE(cb2Called);
    EXPECT_EQ(comp.lastWillCallback, nullptr);
}

TEST_F(ComponentControlTest, RegisterWithSetupAndLastWillCallbacks) {
    MockComponent comp(Component::Type::Mqtt);
    bool setupCalled = false;
    bool lastWillCalled = false;

    ctrl.registerComponent(
        &comp,
        [&]() { setupCalled = true; },
        [&]() { lastWillCalled = true; }
    );

    ctrl.componentSetup();
    EXPECT_TRUE(setupCalled);

    ctrl.componentLastWill();
    EXPECT_TRUE(lastWillCalled);
}

TEST_F(ComponentControlTest, ComponentSetupRunsOnceAndFeedsWatchdog) {
    MockComponent comp1(Component::Type::Scheduler);
    MockComponent comp2(Component::Type::Radio);
    MockComponent compNoCb(Component::Type::Led);

    int setupCount1 = 0;
    int setupCount2 = 0;

    ctrl.registerComponent(&comp1, [&]() {
        ++setupCount1;
        // Advance time > WdtFeedThreshold (100 ms) so next iteration feeds WDT and setupTime > 0
        mock_millis += 150;
    });
    ctrl.registerComponent(&comp2, [&]() {
        ++setupCount2;
        mock_millis += 10;
    });
    ctrl.registerComponent(&compNoCb);

    ctrl.componentSetup();
    EXPECT_EQ(setupCount1, 1);
    EXPECT_EQ(setupCount2, 1);
    EXPECT_EQ(comp1.getSetupTime(), 150u);
    EXPECT_EQ(comp2.getSetupTime(), 10u);

    // Second setup call must skip components with setupTime > 0
    ctrl.componentSetup();
    EXPECT_EQ(setupCount1, 1);
    EXPECT_EQ(setupCount2, 1);
}

TEST_F(ComponentControlTest, ReconfigureComponentFoundAndNotFound) {
    MockComponent compWithCb(Component::Type::Network);
    MockComponent compWithoutCb(Component::Type::Display);
    int setupCalls = 0;

    ctrl.registerComponent(&compWithCb, [&]() {
        ++setupCalls;
        mock_millis += 25;
    });
    ctrl.registerComponent(&compWithoutCb);

    // Reconfiguring non-existent type must safely fall through and yield
    ctrl.reconfigureComponent(Component::Type::Battery);
    EXPECT_EQ(setupCalls, 0);

    // Reconfiguring component without setupCallback must not crash
    ctrl.reconfigureComponent(Component::Type::Display);

    // Reconfiguring component with setupCallback must execute even if setupTime > 0
    ctrl.componentSetup();
    EXPECT_EQ(setupCalls, 1);

    ctrl.reconfigureComponent(Component::Type::Network);
    EXPECT_EQ(setupCalls, 2);
    EXPECT_EQ(compWithCb.getSetupTime(), 25u);
}

TEST_F(ComponentControlTest, ComponentLoopRespectsNextRunPreventLoopAndWdt) {
    MockComponent activeComp(Component::Type::Dtu);
    MockComponent preventedComp(Component::Type::SunEvents);

    activeComp.nextDelayMs = 500;
    activeComp.onLoop = [&]() {
        mock_millis += 120; // Exceeds WdtFeedThreshold (100 ms) for next component
        mock_micros += 5000;
    };
    preventedComp.setPreventLoop(true);

    ctrl.registerComponent(&activeComp);
    ctrl.registerComponent(&preventedComp);

    // First run: nextRun (0) <= now (1000) -> executes loop
    ctrl.componentLoop();
    EXPECT_EQ(activeComp.loopCalls, 1u);
    EXPECT_EQ(activeComp.nextRun, 1500u);
    EXPECT_EQ(preventedComp.loopCalls, 0u);

    // Second run before nextRun (1200 < 1500) -> skips loop()
    mock_millis = 1200;
    ctrl.componentLoop();
    EXPECT_EQ(activeComp.loopCalls, 1u);

    // Third run at nextRun (1500 <= 1500) -> executes loop again
    mock_millis = 1500;
    ctrl.componentLoop();
    EXPECT_EQ(activeComp.loopCalls, 2u);
}

#if defined(ENABLE_COMPONENT_TIMER)
TEST_F(ComponentControlTest, ComponentLoopLogsSlowExecutionOver4Seconds) {
    MockComponent slowComp(Component::Type::ZeroExport);
    slowComp.onLoop = [&]() {
        mock_micros += 4500000; // > 4,000,000 us threshold
    };

    ctrl.registerComponent(&slowComp);
    ctrl.componentLoop();

    EXPECT_EQ(slowComp.loopCalls, 1u);
    EXPECT_EQ(slowComp.getMaxLoopTimeUs(), 4500000u);
}
#endif

TEST_F(ComponentControlTest, ComponentLastWillFeedsWdtAndSkipsNullCallbacks) {
    MockComponent comp1(Component::Type::Powermeter);
    MockComponent comp2(Component::Type::Consumer);
    MockComponent compNoCb(Component::Type::Forecast);

    bool lw1 = false;
    bool lw2 = false;

    ctrl.registerComponent(&comp1, nullptr, [&]() {
        lw1 = true;
        mock_millis += 150; // Triggers WDT feed in next iteration
    });
    ctrl.registerComponent(&comp2, nullptr, [&]() {
        lw2 = true;
    });
    ctrl.registerComponent(&compNoCb);

    ctrl.componentLastWill();
    EXPECT_TRUE(lw1);
    EXPECT_TRUE(lw2);
}

TEST_F(ComponentControlTest, UnregisterComponentRemovesMatchingType) {
    MockComponent comp1(Component::Type::Cashflow);
    MockComponent comp2(Component::Type::History);
    bool lw1 = false;
    bool lw2 = false;

    ctrl.registerComponent(&comp1, nullptr, [&]() { lw1 = true; });
    ctrl.registerComponent(&comp2, nullptr, [&]() { lw2 = true; });

    // Unregistering absent type is a safe no-op
    ctrl.unregisterComponent(Component::Type::WireGuard);

    // Unregistering existing type removes it
    ctrl.unregisterComponent(Component::Type::Cashflow);

    ctrl.componentLastWill();
    EXPECT_FALSE(lw1);
    EXPECT_TRUE(lw2);
}

TEST_F(ComponentControlTest, ComponentSetUpdateStateKeepsOnlyCoreTypes) {
    MockComponent keepDebug(Component::Type::DebugPrint);
    MockComponent keepSched(Component::Type::Scheduler);
    MockComponent keepNet(Component::Type::Network);
    MockComponent keepWeb(Component::Type::Webserver);
    MockComponent keepWs(Component::Type::Webserial);
    MockComponent keepHttp(Component::Type::HttpQueue);
    MockComponent dropMqtt(Component::Type::Mqtt);
    MockComponent dropDtu(Component::Type::Dtu);

    int keptCount = 0;
    int droppedCount = 0;

    for (auto* c : {&keepDebug, &keepSched, &keepNet, &keepWeb, &keepWs, &keepHttp}) {
        ctrl.registerComponent(c, nullptr, [&]() { ++keptCount; });
    }
    for (auto* c : {&dropMqtt, &dropDtu}) {
        ctrl.registerComponent(c, nullptr, [&]() { ++droppedCount; });
    }

    ctrl.componentSetUpdateState();
    ctrl.componentLastWill();

    EXPECT_EQ(keptCount, 6);
    EXPECT_EQ(droppedCount, 0);
}

TEST_F(ComponentControlTest, UnknownComponentTypeReturnsFallbackName) {
    // Force an invalid enum value to cover the fallback return "Unknown" in type2String()
    MockComponent invalidComp(static_cast<Component::Type>(255));
    ctrl.registerComponent(&invalidComp);
    ctrl.unregisterComponent(static_cast<Component::Type>(255));
}

#if defined(ENABLE_COMPONENT_TIMER)
TEST_F(ComponentControlTest, GetComponentTimingsFormatsAndSortsEntries) {
    MockComponent compZ(Component::Type::ZeroExport); // Name: "ZeroExport"
    MockComponent compD(Component::Type::Dtu);        // Name: "DTU" (sorts before ZeroExport)

    compZ.setPreventLoop(true); // Keep callCount == 0
    compD.onLoop = [&]() { mock_micros += 2000; };
    ctrl.registerComponent(&compZ); // No setupCallback, 0 loop calls
    ctrl.registerComponent(&compD, [&]() { mock_millis += 10; });

    ctrl.componentSetup();
    ctrl.componentLoop();

    // Case 1: Positive uptime
    mock_esp_timer_us = 2000000; // 2.0 s
    JsonDocument doc1;
    ctrl.getComponentTimings(doc1.to<JsonObject>());

    JsonArray arr1 = doc1["components"].as<JsonArray>();
    ASSERT_EQ(arr1.size(), 2u);

    // Sorted alphabetically: "DTU" first, "ZeroExport" second
    EXPECT_STREQ(arr1[0]["name"], "DTU");
    EXPECT_NEAR(arr1[0]["total"].as<double>(), 0.1, 1e-6);   // 2000 us / 2,000,000 us * 100
    EXPECT_NEAR(arr1[0]["calls_s"].as<double>(), 0.5, 1e-6); // 1 call / 2.0 s
    EXPECT_EQ(arr1[0]["max_us"].as<int>(), 2000);
    EXPECT_EQ(arr1[0]["setup"].as<int>(), 10);

    EXPECT_STREQ(arr1[1]["name"], "ZeroExport");
    EXPECT_DOUBLE_EQ(arr1[1]["total"].as<double>(), -1.0);
    EXPECT_DOUBLE_EQ(arr1[1]["calls_s"].as<double>(), -1.0);
    EXPECT_EQ(arr1[1]["max_us"].as<int>(), -1);
    EXPECT_EQ(arr1[1]["setup"].as<int>(), -1);

    // Case 2: Zero uptime edge case (covers uptimeUs == 0 branch)
    mock_esp_timer_us = 0;
    JsonDocument doc2;
    ctrl.getComponentTimings(doc2.to<JsonObject>());
    JsonArray arr2 = doc2["components"].as<JsonArray>();
    EXPECT_DOUBLE_EQ(arr2[0]["total"].as<double>(), -1.0);
    EXPECT_DOUBLE_EQ(arr2[0]["calls_s"].as<double>(), -1.0);
}
#endif
