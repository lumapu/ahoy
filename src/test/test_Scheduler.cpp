//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>

#include <atomic>
#include <cstdint>
#include <thread>
#include <vector>

#include <ArduinoJson.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "utils/Scheduler.hpp"

// External Arduino / ESP-IDF mock hooks provided by the test environment
extern uint32_t mock_millis;

namespace {

constexpr uint8_t kMaxTickers   = 50u;
constexpr uint8_t kMaxMsTickers = 20u;

class SchedulerTest : public ::testing::Test {
    protected:
        Scheduler scheduler;

        void SetUp() override {
            mock_millis = 0u;
            scheduler.setup();
        }

        void TearDown() override { scheduler.resetTicker(); }

        void advanceMillis(uint32_t ms) {
            mock_millis += ms;
            scheduler.loop();
        }
};

} // namespace

TEST_F(SchedulerTest, SetupInitializesTimestampsAndResetsTickers) {
    mock_millis = 1234u;
    scheduler.setTimestamp(1000u);
    scheduler.once([]() {}, 5u, "pre_setup");

    scheduler.setup();

    EXPECT_EQ(scheduler.getUptime(), 0u);
    EXPECT_EQ(scheduler.getTimestamp(), 1000u);
    // tsMillis is initialized to 1234 % 1000 = 234 -> (1000 * 1000) + ((1234 - 234) % 1000)
    EXPECT_EQ(scheduler.getTimestampMs(), 1000000ULL);

    JsonDocument doc;
    scheduler.getTimerList(doc.to<JsonObject>());
    EXPECT_EQ(doc["timer"].size(), 0u);
}

TEST_F(SchedulerTest, LoopDoesNotAdvanceSecondsBeforeOneSecondElapsed) {
    uint32_t count = 0u;
    scheduler.everySec([&count]() { count++; }, "sec");

    advanceMillis(999u);

    EXPECT_EQ(count, 0u);
    EXPECT_EQ(scheduler.getUptime(), 0u);
    EXPECT_EQ(scheduler.getTimestamp(), 0u);
    EXPECT_EQ(scheduler.getTimestampMs(), 999ULL);

    advanceMillis(1u);

    EXPECT_EQ(count, 1u);
    EXPECT_EQ(scheduler.getUptime(), 1u);
    EXPECT_EQ(scheduler.getTimestamp(), 1u);
    EXPECT_EQ(scheduler.getTimestampMs(), 1000ULL);
}

TEST_F(SchedulerTest, LoopHandlesMultiSecondJump) {
    uint32_t count = 0u;
    scheduler.once([&count]() { count++; }, 3u, "three_sec");

    // Jump 3500 ms at once (triggers diff >= 2000 branch)
    advanceMillis(3500u);

    EXPECT_EQ(count, 1u);
    EXPECT_EQ(scheduler.getUptime(), 3u);
    EXPECT_EQ(scheduler.getTimestamp(), 3u);
    EXPECT_EQ(scheduler.getTimestampMs(), 3500ULL);
}

TEST_F(SchedulerTest, LoopHandlesMillisOverflowCorrectly) {
    mock_millis = 0xFFFFFF00u;
    scheduler.setup();

    uint32_t count = 0u;
    scheduler.everySec([&count]() { count++; }, "overflow_test");

    // Wrap around past 0xFFFFFFFF:
    // Note: unsigned diff = 0x00000100u - 0xFFFFFF00u = 0x200u (512 ms < 1000 ms)
    mock_millis = 0x00000100u;
    scheduler.loop();
    EXPECT_EQ(count, 0u);

    // Advance so unsigned diff >= 2000 while localMillis < prevMillis
    // 0x00000700u - 0xFFFFFF00u = 0x800u (2048 ms >= 2000 ms), localMillis (1792) >= 1000
    mock_millis = 0x00000700u;
    scheduler.loop();
    EXPECT_EQ(count, 1u);
    EXPECT_EQ(scheduler.getUptime(), 1u);
}

TEST_F(SchedulerTest, LoopHandlesMillisOverflowEarlyReturnWhenLocalMillisBelowThousand) {
    // Force condition: diff >= 2000 AND localMillis < prevMillis AND localMillis < 1000
    mock_millis = 0xFFFFF000u; // prevMillis = 4294963200
    scheduler.setup();

    // unsigned diff = 500 - 4294963200 = 4596 (>= 2000), localMillis = 500 (< 1000)
    mock_millis = 500u;
    EXPECT_EQ(scheduler.loop(), 0u);
    EXPECT_EQ(scheduler.getUptime(), 0u);
}

TEST_F(SchedulerTest, FastTickerFiresImmediatelyOnNextLoopWithoutSecondTick) {
    bool fired = false;
    uint8_t id = scheduler.once([&fired]() { fired = true; }, 0u, "fast");
    EXPECT_NE(id, Scheduler::InvalidTimerId);

    // Only 10 ms elapsed, yet fastTicker must trigger checkTicker()
    advanceMillis(10u);

    EXPECT_TRUE(fired);
    EXPECT_EQ(scheduler.getUptime(), 0u);
    // One-shot fast ticker must be removed after firing
    EXPECT_EQ(scheduler.cancelTimer(id), id);
}

TEST_F(SchedulerTest, OnceAtFiresWhenTimestampReachesTarget) {
    scheduler.setTimestamp(100u);
    bool fired = false;
    uint8_t id = scheduler.onceAt([&fired]() { fired = true; }, 103u, "at_103");
    EXPECT_NE(id, Scheduler::InvalidTimerId);

    advanceMillis(1000u); // ts = 101
    EXPECT_FALSE(fired);

    advanceMillis(1000u); // ts = 102
    EXPECT_FALSE(fired);

    advanceMillis(1000u); // ts = 103
    EXPECT_TRUE(fired);

    // Must not fire again
    fired = false;
    advanceMillis(1000u); // ts = 104
    EXPECT_FALSE(fired);
}

TEST_F(SchedulerTest, PeriodicHelpersFireAtExpectedIntervals) {
    uint32_t secCount  = 0u;
    uint32_t minCount  = 0u;
    uint32_t hourCount = 0u;
    uint32_t h12Count  = 0u;
    uint32_t dayCount  = 0u;
    uint32_t customCnt = 0u;

    scheduler.everySec([&secCount]() { secCount++; }, "sec");
    scheduler.everyMin([&minCount]() { minCount++; }, "min");
    scheduler.everyHour([&hourCount]() { hourCount++; }, "hour");
    scheduler.every12h([&h12Count]() { h12Count++; }, "12h");
    scheduler.everyDay([&dayCount]() { dayCount++; }, "day");
    scheduler.every([&customCnt]() { customCnt++; }, 10u, "custom");

    // Advance 60 seconds in 1s steps
    for (uint32_t i = 0u; i < 60u; i++) {
        advanceMillis(1000u);
    }

    EXPECT_EQ(secCount, 60u);
    EXPECT_EQ(customCnt, 6u);
    EXPECT_EQ(minCount, 1u);
    EXPECT_EQ(hourCount, 0u);
    EXPECT_EQ(h12Count, 0u);
    EXPECT_EQ(dayCount, 0u);

    // Advance remaining 59 minutes (59 * 60s)
    for (uint32_t i = 0u; i < 3540u; i++) {
        advanceMillis(1000u);
    }
    EXPECT_EQ(hourCount, 1u);
    EXPECT_EQ(h12Count, 0u);

    // Advance 11 more hours (11 * 3600s)
    for (uint32_t i = 0u; i < 39600u; i++) {
        advanceMillis(1000u);
    }
    EXPECT_EQ(h12Count, 1u);
    EXPECT_EQ(dayCount, 0u);

    // Advance 12 more hours (12 * 3600s)
    for (uint32_t i = 0u; i < 43200u; i++) {
        advanceMillis(1000u);
    }
    EXPECT_EQ(dayCount, 1u);
}

TEST_F(SchedulerTest, NullCallbackDoesNotCrashWhenExpired) {
    uint8_t id = scheduler.once(nullptr, 1u, "null_cb");
    EXPECT_NE(id, Scheduler::InvalidTimerId);

    advanceMillis(1000u);
    EXPECT_EQ(scheduler.getUptime(), 1u);
}

TEST_F(SchedulerTest, TickerCapacityLimitAndCancellation) {
    std::vector<uint8_t> ids;
    for (uint8_t i = 0u; i < kMaxTickers; i++) {
        uint8_t id = scheduler.once([]() {}, 10u, "fill");
        ASSERT_NE(id, Scheduler::InvalidTimerId);
        ids.push_back(id);
    }

    // 51st ticker must fail
    EXPECT_EQ(scheduler.once([]() {}, 10u, "overflow"), Scheduler::InvalidTimerId);

    // Cancel invalid/out-of-range ID returns passed ID
    EXPECT_EQ(scheduler.cancelTimer(kMaxTickers), kMaxTickers);
    EXPECT_EQ(scheduler.cancelTimer(Scheduler::InvalidTimerId), Scheduler::InvalidTimerId);

    // Cancel valid ID returns InvalidTimerId
    EXPECT_EQ(scheduler.cancelTimer(ids[0]), Scheduler::InvalidTimerId);
    // Cancelling same ID again fails and returns original ID
    EXPECT_EQ(scheduler.cancelTimer(ids[0]), ids[0]);

    // Slot is free again
    EXPECT_EQ(scheduler.once([]() {}, 10u, "reused"), ids[0]);
}

TEST_F(SchedulerTest, GetTimerListExportsActiveTickersToJson) {
    scheduler.setTimestamp(500u);
    scheduler.once([]() {}, 15u, "t_once");
    scheduler.every([]() {}, 30u, "t_every");
    scheduler.onceAt([]() {}, 600u, "t_at");

    JsonDocument doc;
    scheduler.getTimerList(doc.to<JsonObject>());

    JsonArray arr = doc["timer"].as<JsonArray>();
    ASSERT_EQ(arr.size(), 3u);

    EXPECT_STREQ(arr[0]["name"], "t_once");
    EXPECT_EQ(arr[0]["timeout"], 15u);
    EXPECT_EQ(arr[0]["reload"], 0u);
    EXPECT_FALSE(arr[0]["isTime"].as<bool>());

    EXPECT_STREQ(arr[1]["name"], "t_every");
    EXPECT_EQ(arr[1]["timeout"], 30u);
    EXPECT_EQ(arr[1]["reload"], 30u);
    EXPECT_FALSE(arr[1]["isTime"].as<bool>());

    EXPECT_STREQ(arr[2]["name"], "t_at");
    EXPECT_EQ(arr[2]["timeout"], 600u);
    EXPECT_EQ(arr[2]["reload"], 0u);
    EXPECT_TRUE(arr[2]["isTime"].as<bool>());
}

TEST_F(SchedulerTest, MsTimerAutoCallbackLifecycle) {
    uint32_t callCount = 0u;
    uint8_t id         = scheduler.registerMsTimer([&callCount]() { callCount++; }, 50u);
    ASSERT_NE(id, Scheduler::InvalidTimerId);

    EXPECT_FALSE(scheduler.isMsTimerElapsed(id));

    advanceMillis(30u);
    EXPECT_EQ(callCount, 0u);
    EXPECT_FALSE(scheduler.isMsTimerElapsed(id));
    EXPECT_EQ(scheduler.getRemainingTimeMsTimer(id), 20u);

    advanceMillis(20u);
    EXPECT_EQ(callCount, 1u);
    EXPECT_TRUE(scheduler.isMsTimerElapsed(id));
    EXPECT_EQ(scheduler.getRemainingTimeMsTimer(id), 0u);

    // Must not re-fire on subsequent loops unless restarted
    advanceMillis(50u);
    EXPECT_EQ(callCount, 1u);

    // Restart timer
    EXPECT_TRUE(scheduler.startMsTimer(id, 40u));
    EXPECT_FALSE(scheduler.isMsTimerElapsed(id));
    advanceMillis(40u);
    EXPECT_EQ(callCount, 2u);
    EXPECT_TRUE(scheduler.isMsTimerElapsed(id));

    EXPECT_TRUE(scheduler.unregisterMsTimer(id));
    EXPECT_FALSE(scheduler.isMsTimerElapsed(id));
}

TEST_F(SchedulerTest, MsTimerManualAndZeroTimeoutBehavior) {
    // Zero-timeout manual timer starts inactive and already elapsed
    uint8_t id = scheduler.registerMsTimer(0u);
    ASSERT_NE(id, Scheduler::InvalidTimerId);
    EXPECT_TRUE(scheduler.isMsTimerElapsed(id));
    EXPECT_EQ(scheduler.getRemainingTimeMsTimer(id), 0u);

    // Start manual timer and verify it does NOT invoke null callback when elapsed
    EXPECT_TRUE(scheduler.startMsTimer(id, 25u));
    EXPECT_FALSE(scheduler.isMsTimerElapsed(id));

    advanceMillis(25u);
    EXPECT_TRUE(scheduler.isMsTimerElapsed(id));
}
TEST_F(SchedulerTest, MsTimerStopWithAndWithoutFire) {
    uint32_t callCount = 0u;
    uint8_t id         = scheduler.registerMsTimer([&callCount]() { callCount++; }, 100u);
    ASSERT_NE(id, Scheduler::InvalidTimerId);

    // Stop without firing
    EXPECT_TRUE(scheduler.stopMsTimer(id, false));
    advanceMillis(150u);
    EXPECT_EQ(callCount, 0u);
    EXPECT_FALSE(scheduler.isMsTimerElapsed(id));

    // Restart and stop WITH immediate fire on next loop
    EXPECT_TRUE(scheduler.startMsTimer(id, 100u));
    advanceMillis(20u);
    EXPECT_TRUE(scheduler.stopMsTimer(id, true));
    advanceMillis(1u);
    EXPECT_EQ(callCount, 1u);
    EXPECT_TRUE(scheduler.isMsTimerElapsed(id));
}

TEST_F(SchedulerTest, MsTimerCapacityAndInvalidIdGuards) {
    std::vector<uint8_t> ids;
    for (uint8_t i = 0u; i < kMaxMsTickers; i++) {
        uint8_t id = scheduler.registerMsTimer(100u);
        ASSERT_NE(id, Scheduler::InvalidTimerId);
        ids.push_back(id);
    }

    // 21st msTimer must fail
    EXPECT_EQ(scheduler.registerMsTimer(100u), Scheduler::InvalidTimerId);
    EXPECT_EQ(scheduler.registerMsTimer([]() {}, 100u), Scheduler::InvalidTimerId);

    // Out-of-bounds and inactive ID checks
    EXPECT_FALSE(scheduler.unregisterMsTimer(kMaxMsTickers));
    EXPECT_FALSE(scheduler.startMsTimer(kMaxMsTickers, 10u));
    EXPECT_FALSE(scheduler.stopMsTimer(kMaxMsTickers, false));
    EXPECT_FALSE(scheduler.isMsTimerElapsed(kMaxMsTickers));
    EXPECT_EQ(scheduler.getRemainingTimeMsTimer(kMaxMsTickers), 0u);

    // Unregister one slot and verify operations on unused slot fail gracefully
    EXPECT_TRUE(scheduler.unregisterMsTimer(ids[0]));
    EXPECT_FALSE(scheduler.startMsTimer(ids[0], 10u));
    EXPECT_FALSE(scheduler.stopMsTimer(ids[0], true));
    EXPECT_FALSE(scheduler.isMsTimerElapsed(ids[0]));
    EXPECT_EQ(scheduler.getRemainingTimeMsTimer(ids[0]), 0u);
}

TEST_F(SchedulerTest, MsTimerHandlesMillisWrapAround) {
    mock_millis = 0xFFFFFFE0u; // 32 ms before 32-bit wrap-around
    scheduler.setup();

    bool fired = false;
    uint8_t id = scheduler.registerMsTimer([&fired]() { fired = true; }, 64u);
    ASSERT_NE(id, Scheduler::InvalidTimerId);

    // Advance 32 ms -> mock_millis wraps to 0x00000000u (32 ms remaining)
    advanceMillis(32u);
    EXPECT_FALSE(fired);
    EXPECT_EQ(scheduler.getRemainingTimeMsTimer(id), 32u);

    // Advance remaining 32 ms -> mock_millis = 0x00000020u
    advanceMillis(32u);
    EXPECT_TRUE(fired);
    EXPECT_EQ(scheduler.getRemainingTimeMsTimer(id), 0u);
}

TEST_F(SchedulerTest, ReentrantCallbackModifiesTimersWithoutDeadlock) {
    bool childFired  = false;
    bool victimFired = false;
    uint8_t victimId = Scheduler::InvalidTimerId;

    // Callback schedules a new fast ticker and cancels a sibling ticker while executing
    scheduler.once(
        [&]() {
            scheduler.once([&childFired]() { childFired = true; }, 0u, "child_fast");
            scheduler.cancelTimer(victimId);
        },
        1u, "parent");

    victimId = scheduler.once([&victimFired]() { victimFired = true; }, 1u, "victim");

    // First tick fires "parent", which cancels "victim" before it runs and queues "child_fast"
    advanceMillis(1000u);
    EXPECT_FALSE(victimFired);
    EXPECT_FALSE(childFired);

    // Next loop executes the newly added fast ticker
    advanceMillis(1u);
    EXPECT_TRUE(childFired);
}

TEST_F(SchedulerTest, CallbackCallingResetTickerDoesNotCorruptIteration) {
    uint32_t secondCbCount = 0u;

    scheduler.once([&]() { scheduler.resetTicker(); }, 1u, "resetter");
    scheduler.once([&]() { secondCbCount++; }, 1u, "after_reset");

    advanceMillis(1000u);

    // Because resetTicker() cleared tickerInUse, the second callback must not execute
    EXPECT_EQ(secondCbCount, 0u);
}

TEST_F(SchedulerTest, ConcurrentRegistrationAndCancellationIsThreadSafe) {
    std::atomic<bool> stopWorker {false};
    std::atomic<uint32_t> firedCount {0u};

    // Background thread rapidly adds and cancels timers while loop() ticks
    std::thread worker([&]() {
        while (!stopWorker.load()) {
            uint8_t id = scheduler.once([&firedCount]() { firedCount++; }, 1u, "worker_timer");
            if (id != Scheduler::InvalidTimerId && (id % 2u == 0u)) {
                scheduler.cancelTimer(id);
            }
            std::this_thread::yield();
        }
    });

    for (uint32_t i = 0u; i < 20u; i++) {
        advanceMillis(1000u);
        std::this_thread::yield();
    }

    stopWorker.store(true);
    worker.join();

    // Ensure internal state remains consistent and all slots can be cleanly reset
    scheduler.resetTicker();
    JsonDocument doc;
    scheduler.getTimerList(doc.to<JsonObject>());
    EXPECT_EQ(doc["timer"].size(), 0u);
}