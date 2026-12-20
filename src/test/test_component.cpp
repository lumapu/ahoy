//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>
#include "core/Component.hpp"

class TestComponent : public Component {
    public:
        explicit TestComponent(Type type = Type::Scheduler)
            : Component(type) {}

        uint32_t loop() override { return 42; }

        void setPreventLoop(bool prevent) { this->preventLoopCall = prevent; }
};

class ComponentTest : public ::testing::Test {
    protected:
        TestComponent comp {Component::Type::Dtu};
};

TEST_F(ComponentTest, ConstructorInitializesDefaults) {
    EXPECT_EQ(comp.getType(), Component::Type::Dtu);
    EXPECT_FALSE(comp.getPreventLoop());
    EXPECT_EQ(comp.getSetupTime(), 0u);
    EXPECT_EQ(comp.nextRun, 0u);
    EXPECT_EQ(comp.setupCallback, nullptr);
    EXPECT_EQ(comp.lastWillCallback, nullptr);

#if defined(ENABLE_COMPONENT_TIMER)
    EXPECT_EQ(comp.getTotalLoopTimeUs(), 0u);
    EXPECT_EQ(comp.getLoopCallCount(), 0u);
    EXPECT_EQ(comp.getMaxLoopTimeUs(), 0u);
#endif
}

TEST_F(ComponentTest, PreventLoopGetterReflectsState) {
    EXPECT_FALSE(comp.getPreventLoop());

    comp.setPreventLoop(true);
    EXPECT_TRUE(comp.getPreventLoop());
}

TEST_F(ComponentTest, SetSetupTimeUpdatesOnlyWhenGreater) {
    comp.setSetupTime(100);
    EXPECT_EQ(comp.getSetupTime(), 100u);

    // Smaller or equal values must not overwrite setupTime
    comp.setSetupTime(50);
    EXPECT_EQ(comp.getSetupTime(), 100u);

    comp.setSetupTime(100);
    EXPECT_EQ(comp.getSetupTime(), 100u);

    comp.setSetupTime(250);
    EXPECT_EQ(comp.getSetupTime(), 250u);
}

TEST_F(ComponentTest, PublicMembersAndCallbacksWork) {
    bool setupCalled    = false;
    bool lastWillCalled = false;

    comp.nextRun          = 12345;
    comp.setupCallback    = [&]() { setupCalled = true; };
    comp.lastWillCallback = [&]() { lastWillCalled = true; };

    ASSERT_NE(comp.setupCallback, nullptr);
    ASSERT_NE(comp.lastWillCallback, nullptr);

    comp.setupCallback();
    comp.lastWillCallback();

    EXPECT_EQ(comp.nextRun, 12345u);
    EXPECT_TRUE(setupCalled);
    EXPECT_TRUE(lastWillCalled);
}

TEST_F(ComponentTest, VirtualDestructorDeletesDerivedSafely) {
    Component* basePtr = new TestComponent(Component::Type::Mqtt);
    EXPECT_EQ(basePtr->loop(), 42u);
    delete basePtr;
}

TEST_F(ComponentTest, ImmediateRunFlagSetsAndConsumesAtomically) {
    EXPECT_FALSE(comp.consumeImmediateRun());

    comp.triggerImmediateRun();
    EXPECT_TRUE(comp.consumeImmediateRun());

    // Must be cleared after consumption
    EXPECT_FALSE(comp.consumeImmediateRun());
}

#if defined(ENABLE_COMPONENT_TIMER)
TEST_F(ComponentTest, UpdateTimeInfoTracksStatsAndMax) {
    comp.updateTimeInfo(150);
    EXPECT_EQ(comp.getTotalLoopTimeUs(), 150u);
    EXPECT_EQ(comp.getLoopCallCount(), 1u);
    EXPECT_EQ(comp.getMaxLoopTimeUs(), 150u);

    // Smaller or equal values must not update maxLoopTimeUs
    comp.updateTimeInfo(80);
    EXPECT_EQ(comp.getTotalLoopTimeUs(), 230u);
    EXPECT_EQ(comp.getLoopCallCount(), 2u);
    EXPECT_EQ(comp.getMaxLoopTimeUs(), 150u);

    comp.updateTimeInfo(150);
    EXPECT_EQ(comp.getTotalLoopTimeUs(), 380u);
    EXPECT_EQ(comp.getLoopCallCount(), 3u);
    EXPECT_EQ(comp.getMaxLoopTimeUs(), 150u);

    comp.updateTimeInfo(300);
    EXPECT_EQ(comp.getTotalLoopTimeUs(), 680u);
    EXPECT_EQ(comp.getLoopCallCount(), 4u);
    EXPECT_EQ(comp.getMaxLoopTimeUs(), 300u);
}
#endif
