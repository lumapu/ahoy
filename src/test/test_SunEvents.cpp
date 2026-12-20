//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "plugins/SunEvents.hpp"
#include "plugins/SunEvents.cpp"
#include "utils/Scheduler.hpp"

extern uint32_t mock_millis;

namespace {

struct TimerInfo {
        std::string name;
        uint32_t timeout;
        bool isTime;
};

// Exposes protected Component members for white-box verification
class TestSunEvents : public SunEvents {
    public:
        bool isLoopCallPrevented() const { return preventLoopCall; }
};

std::vector<TimerInfo> getActiveTimers() {
    JsonDocument doc;
    JsonObject root = doc.to<JsonObject>();
    Timer.getTimerList(root);

    std::vector<TimerInfo> list;
    JsonArray arr = root["timer"].as<JsonArray>();
    for (JsonObject item : arr) {
        list.push_back(
            TimerInfo {item["name"].as<std::string>(), item["timeout"].as<uint32_t>(), item["isTime"].as<bool>()});
    }
    return list;
}

// Advances Scheduler by one 1-second tick at the given UTC timestamp so expired onceAt timers fire
void triggerSchedulerAt(uint32_t targetTimestamp) {
    // Set timestamp 1 second prior because Scheduler::loop() increments timestamp by diffSeconds (1s)
    Timer.setTimestamp(targetTimestamp - 1u);
    mock_millis += 1000u;
    Timer.loop();
}

} // namespace

class SunEventsTest : public ::testing::Test {
    protected:
        void SetUp() override {
            mock_millis = 1000u;
            Timer.setup();
            Timer.resetTicker();
            Timer.setTimestamp(0u);
        }

        void TearDown() override { Timer.resetTicker(); }

        TestSunEvents sunEvents_;
};

TEST_F(SunEventsTest, ConstructorInitializesDefaultsAndDisablesLoop) {
    EXPECT_EQ(sunEvents_.getType(), Component::Type::SunEvents);
    EXPECT_TRUE(sunEvents_.isLoopCallPrevented());
    EXPECT_EQ(sunEvents_.loop(), 0u);

    EXPECT_EQ(sunEvents_.sunrise, 0u);
    EXPECT_EQ(sunEvents_.sunset, 0u);
    EXPECT_EQ(sunEvents_.calculatedTimezoneOffset, 0);
    EXPECT_EQ(sunEvents_.onUpdateCb, nullptr);
    EXPECT_EQ(sunEvents_.onSunriseCb, nullptr);
    EXPECT_EQ(sunEvents_.idTimer, Scheduler::InvalidTimerId);
    EXPECT_EQ(sunEvents_.idTimerMqtt, Scheduler::InvalidTimerId);
}

TEST_F(SunEventsTest, SetupStoresCoordinatesAndOffsets) {
    sunEvents_.setup(48.1351f, 11.5820f, -900, 1200);

    EXPECT_FLOAT_EQ(sunEvents_.lat, 48.1351f);
    EXPECT_FLOAT_EQ(sunEvents_.lon, 11.5820f);
    EXPECT_EQ(sunEvents_.offsetSecMorning, -900);
    EXPECT_EQ(sunEvents_.offsetSecEvening, 1200);
}

TEST_F(SunEventsTest, GettersReturnZeroPairWhenSunTimesAreUnset) {
    sunEvents_.setup(48.1351f, 11.5820f, -600, 600);

    EXPECT_EQ(sunEvents_.getSunrise(), 0u);
    EXPECT_EQ(sunEvents_.getSunset(), 0u);

    const auto rawPair = sunEvents_.getSunriseSunSet();
    EXPECT_EQ(rawPair.first, 0u);
    EXPECT_EQ(rawPair.second, 0u);

    // Must return {0, 0} rather than applying offsets to zero timestamps
    const auto offsetPair = sunEvents_.getSunriseSunSetWithOffset();
    EXPECT_EQ(offsetPair.first, 0u);
    EXPECT_EQ(offsetPair.second, 0u);

    // Cover half-zero branch (sunrise != 0, sunset == 0)
    sunEvents_.sunrise         = 1000u;
    sunEvents_.sunset          = 0u;
    const auto partialZeroPair = sunEvents_.getSunriseSunSetWithOffset();
    EXPECT_EQ(partialZeroPair.first, 0u);
    EXPECT_EQ(partialZeroPair.second, 0u);
}

TEST_F(SunEventsTest, OnTimeUpdateIgnoresZeroCoordinatesAndDuplicateTriggers) {
    // Both coordinates zero -> ignored
    sunEvents_.setup(0.0f, 0.0f, 0, 0);
    sunEvents_.onTimeUpdate(1700000000u);
    EXPECT_EQ(sunEvents_.getSunrise(), 0u);

    // Latitude zero, longitude non-zero -> ignored
    sunEvents_.setup(0.0f, 11.58f, 0, 0);
    sunEvents_.onTimeUpdate(1700000000u);
    EXPECT_EQ(sunEvents_.getSunrise(), 0u);

    // Latitude non-zero, longitude zero -> ignored
    sunEvents_.setup(48.13f, 0.0f, 0, 0);
    sunEvents_.onTimeUpdate(1700000000u);
    EXPECT_EQ(sunEvents_.getSunrise(), 0u);

    // Valid coordinates -> triggers initial calculation
    const uint32_t equinoxTs = 1710936000u; // 2024-03-20 12:00:00 UTC
    Timer.setTimestamp(equinoxTs);
    sunEvents_.setup(48.1351f, 11.5820f, 0, 0);
    sunEvents_.onTimeUpdate(equinoxTs);

    const uint32_t firstSunrise = sunEvents_.getSunrise();
    ASSERT_GT(firstSunrise, 0u);
    EXPECT_EQ(getActiveTimers().size(), 2u);

    // Subsequent onTimeUpdate must be a no-op once sunrise is already populated
    Timer.setTimestamp(equinoxTs + 3600u);
    sunEvents_.onTimeUpdate(equinoxTs + 3600u);
    EXPECT_EQ(sunEvents_.getSunrise(), firstSunrise);
    EXPECT_EQ(getActiveTimers().size(), 2u);
}

TEST_F(SunEventsTest, TimezoneOffsetRoundsCorrectlyForEastAndWestLongitudes) {
    const uint32_t equinoxTs = 1710936000u;
    Timer.setTimestamp(equinoxTs);

    // Eastern longitude: Munich (11.58 deg -> +1h = +3600s)
    sunEvents_.setup(48.1351f, 11.5820f, 0, 0);
    sunEvents_.onTimeUpdate(equinoxTs);
    EXPECT_EQ(sunEvents_.calculatedTimezoneOffset, 3600);

    // Western longitude: New York (-74.006 deg -> (-74.006 - 7.5)/15 = -5.43 -> -5h = -18000s)
    SunEvents westEvents;
    westEvents.setup(40.7128f, -74.0060f, 0, 0);
    westEvents.onTimeUpdate(equinoxTs);
    EXPECT_EQ(westEvents.calculatedTimezoneOffset, -18000);

    // Boundary just below +7.5 deg -> 0h offset
    SunEvents boundaryEast;
    boundaryEast.setup(50.0f, 7.4f, 0, 0);
    boundaryEast.onTimeUpdate(equinoxTs);
    EXPECT_EQ(boundaryEast.calculatedTimezoneOffset, 0);

    // Boundary just above -7.5 deg -> 0h offset
    SunEvents boundaryWest;
    boundaryWest.setup(50.0f, -7.4f, 0, 0);
    boundaryWest.onTimeUpdate(equinoxTs);
    EXPECT_EQ(boundaryWest.calculatedTimezoneOffset, 0);
}

TEST_F(SunEventsTest, CalculatesAccurateEquinoxTimesAndAppliesOffsets) {
    // 2024-03-20 12:00:00 UTC in Munich (48.1351 N, 11.5820 E)
    const uint32_t equinoxTs    = 1710936000u;
    const int16_t morningOffset = -1800; // -30 min
    const int16_t eveningOffset = 900;   // +15 min

    Timer.setTimestamp(equinoxTs);
    sunEvents_.setup(48.1351f, 11.5820f, morningOffset, eveningOffset);
    sunEvents_.onTimeUpdate(equinoxTs);

    const uint32_t sunrise = sunEvents_.getSunrise();
    const uint32_t sunset  = sunEvents_.getSunset();

    // Expected equinox sunrise ~05:17 UTC (1710911820), sunset ~17:27 UTC (1710955620)
    EXPECT_NEAR(static_cast<double>(sunrise), 1710911820.0, 600.0);
    EXPECT_NEAR(static_cast<double>(sunset), 1710955620.0, 600.0);
    EXPECT_LT(sunrise, sunset);

    EXPECT_EQ(sunEvents_.getSunriseWithOffset(), static_cast<uint32_t>(static_cast<int64_t>(sunrise) + morningOffset));
    EXPECT_EQ(sunEvents_.getSunsetWithOffset(), static_cast<uint32_t>(static_cast<int64_t>(sunset) + eveningOffset));

    const auto rawPair = sunEvents_.getSunriseSunSet();
    EXPECT_EQ(rawPair.first, sunrise);
    EXPECT_EQ(rawPair.second, sunset);

    const auto offsetPair = sunEvents_.getSunriseSunSetWithOffset();
    EXPECT_EQ(offsetPair.first, sunEvents_.getSunriseWithOffset());
    EXPECT_EQ(offsetPair.second, sunEvents_.getSunsetWithOffset());
}

TEST_F(SunEventsTest, BootAfterSunsetAdvancesCalculationToNextDay) {
    // Start at 22:00 UTC (1710972000), well after sunset (~17:27 UTC)
    const uint32_t lateEveningTs = 1710972000u;
    Timer.setTimestamp(lateEveningTs);
    sunEvents_.setup(48.1351f, 11.5820f, 0, 600);
    sunEvents_.onTimeUpdate(lateEveningTs);

    // Sunrise and sunset must have been shifted to the following day (+86400s)
    EXPECT_GT(sunEvents_.getSunrise(), lateEveningTs);
    EXPECT_GT(sunEvents_.getSunset(), sunEvents_.getSunrise());
}

TEST_F(SunEventsTest, InvokesCallbacksAndReschedulesTimersOnTick) {
    uint32_t updateCount       = 0u;
    uint32_t sunriseCount      = 0u;
    uint32_t lastUpdateSunrise = 0u;
    uint32_t lastUpdateSunset  = 0u;
    int16_t lastMorningOffset  = 0;
    int16_t lastEveningOffset  = 0;

    sunEvents_.setCallbacks(
        [&](uint32_t sr, uint32_t ss, int16_t offM, int16_t offE) {
            ++updateCount;
            lastUpdateSunrise = sr;
            lastUpdateSunset  = ss;
            lastMorningOffset = offM;
            lastEveningOffset = offE;
        },
        [&](uint32_t sr, uint32_t ss, int16_t offM, int16_t offE) {
            ++sunriseCount;
            EXPECT_EQ(sr, sunEvents_.getSunrise());
            EXPECT_EQ(ss, sunEvents_.getSunset());
            EXPECT_EQ(offM, -300);
            EXPECT_EQ(offE, 600);
        });

    // Boot at 04:00 UTC (1710907200), before sunrise (~05:17 UTC) so both timers are in the future
    const uint32_t earlyMorningTs = 1710907200u;
    Timer.setTimestamp(earlyMorningTs);
    sunEvents_.setup(48.1351f, 11.5820f, -300, 600);
    sunEvents_.onTimeUpdate(earlyMorningTs);

    ASSERT_EQ(updateCount, 1u);
    EXPECT_EQ(sunriseCount, 0u);
    EXPECT_EQ(lastUpdateSunrise, sunEvents_.getSunrise());
    EXPECT_EQ(lastUpdateSunset, sunEvents_.getSunset());
    EXPECT_EQ(lastMorningOffset, -300);
    EXPECT_EQ(lastEveningOffset, 600);

    // Verify scheduled timer timestamps and names via Scheduler::getTimerList
    const auto timers = getActiveTimers();
    ASSERT_EQ(timers.size(), 2u);

    EXPECT_EQ(timers[0].name, "Sunrise");
    EXPECT_TRUE(timers[0].isTime);
    EXPECT_EQ(timers[0].timeout, sunEvents_.getSunsetWithOffset() + 60u);

    EXPECT_EQ(timers[1].name, "Sunrise MQTT");
    EXPECT_TRUE(timers[1].isTime);
    EXPECT_EQ(timers[1].timeout, sunEvents_.getSunriseWithOffset() + 1u);
    // Advance Scheduler to morning sunrise MQTT trigger
    triggerSchedulerAt(timers[1].timeout);
    EXPECT_EQ(sunriseCount, 1u);
    // Advance Scheduler to evening recalculation trigger
    const uint32_t prevSunrise = sunEvents_.getSunrise();
    triggerSchedulerAt(timers[0].timeout);
    EXPECT_EQ(updateCount, 2u);
    // Next day's sunrise should be roughly 24 hours later
    EXPECT_NEAR(static_cast<double>(sunEvents_.getSunrise() - prevSunrise), 86400.0, 300.0);
    // Old timers were consumed/cancelled and 2 fresh timers for the next day are active
    const auto nextTimers = getActiveTimers();
    ASSERT_EQ(nextTimers.size(), 2u);
    EXPECT_GT(nextTimers[0].timeout, timers[0].timeout);
    EXPECT_GT(nextTimers[1].timeout, timers[1].timeout);
}
TEST_F(SunEventsTest, NullCallbacksDoNotCrashWhenTimersFire) {
    sunEvents_.setCallbacks(nullptr, nullptr);
    const uint32_t earlyMorningTs = 1710907200u;
    Timer.setTimestamp(earlyMorningTs);
    sunEvents_.setup(48.1351f, 11.5820f, 0, 0);
    sunEvents_.onTimeUpdate(earlyMorningTs);
    const uint32_t mqttTrigger   = sunEvents_.getSunriseWithOffset() + 1u;
    const uint32_t recalcTrigger = sunEvents_.getSunsetWithOffset() + 60u;
    EXPECT_NO_FATAL_FAILURE(triggerSchedulerAt(mqttTrigger));
    EXPECT_NO_FATAL_FAILURE(triggerSchedulerAt(recalcTrigger));
}
TEST_F(SunEventsTest, HandlesSouthernHemisphereAndPolarExtremeEdgeCases) {
    // Southern hemisphere: Sydney (-33.8688 S, 151.2093 E) on March equinox
    const uint32_t equinoxTs = 1710936000u;
    Timer.setTimestamp(equinoxTs);
    sunEvents_.setup(-33.8688f, 151.2093f, 0, 0);
    sunEvents_.onTimeUpdate(equinoxTs);
    EXPECT_GT(sunEvents_.getSunrise(), 0u);
    EXPECT_GT(sunEvents_.getSunset(), sunEvents_.getSunrise());
    // Polar summer edge case: Svalbard (78.22 N, 15.65 E) on June solstice (midnight sun -> acos domain > 1 -> NaN)
    SunEvents polarEvents;
    const uint32_t solsticeTs = 1718971200u; // 2024-06-21 12:00:00 UTC
    Timer.setTimestamp(solsticeTs);
    polarEvents.setup(78.22f, 15.65f, 0, 0);
    EXPECT_NO_FATAL_FAILURE(polarEvents.onTimeUpdate(solsticeTs));
}