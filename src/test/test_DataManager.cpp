//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>
#include <string>
#include <vector>
#include <freertos/semphr.h>
#include "dataManager/FlatMap.hpp"
#include "dataManager/SubscriptionTopic.hpp"
#include "dataManager/DataPoint.hpp"
#include "dataManager/DataRegistry.hpp"
#include "dataManager/DataStore.hpp"
#include "utils/Scheduler.hpp"

using namespace DataManagement;

using DataManagement::FlatMap;

class FlatMapTest : public ::testing::Test {
    protected:
        FlatMap<int, std::string, 4> map; // Small GrowStep (4) to easily test reallocation
};

TEST_F(FlatMapTest, InitialState_IsEmpty) {
    EXPECT_TRUE(map.empty());
    EXPECT_EQ(map.size(), 0u);
    EXPECT_EQ(map.begin(), map.end());

    const auto& constMap = map;
    EXPECT_EQ(constMap.begin(), constMap.end());
    EXPECT_EQ(constMap.find(42), constMap.end());
}

TEST_F(FlatMapTest, SubscriptOperator_InsertsInSortedOrderAndUpdatesExisting) {
    // Insert out of order (front, back, middle)
    map[20] = "twenty";
    map[10] = "ten";
    map[30] = "thirty";
    map[15] = "fifteen";

    EXPECT_FALSE(map.empty());
    EXPECT_EQ(map.size(), 4u);

    // Verify sorted order via iteration
    std::vector<int> keys;
    for (const auto& kv : map) {
        keys.push_back(kv.first);
    }
    EXPECT_EQ(keys, (std::vector<int> {10, 15, 20, 30}));

    // Update existing key (covers early-return branch in operator[])
    map[15] = "FIFTEEN";
    EXPECT_EQ(map.size(), 4u);
    EXPECT_EQ(map[15], "FIFTEEN");
}

TEST_F(FlatMapTest, SubscriptOperator_TriggersCapacityGrowthWithoutIteratorInvalidation) {
    // GrowStep is 4; inserting 10 elements in reverse order forces multiple reallocations
    // while inserting at index 0 (worst case for iterator invalidation)
    for (int i = 10; i >= 1; --i) {
        map[i] = "val_" + std::to_string(i);
    }

    EXPECT_EQ(map.size(), 10u);
    for (int i = 1; i <= 10; ++i) {
        EXPECT_EQ(map[i], "val_" + std::to_string(i));
    }
}

TEST_F(FlatMapTest, Find_HandlesExistingMissingAndBoundaryKeys) {
    map[10] = "a";
    map[20] = "b";
    map[30] = "c";

    // Mutable find: hit, miss in middle (lowerBound != end, key < it->first), miss past end (lowerBound == end)
    auto itHit = map.find(20);
    ASSERT_NE(itHit, map.end());
    EXPECT_EQ(itHit->second, "b");

    EXPECT_EQ(map.find(5), map.end());  // Before first element
    EXPECT_EQ(map.find(15), map.end()); // Between elements
    EXPECT_EQ(map.find(99), map.end()); // After last element

    // Const find: covers const lowerBound() and both branches of const find()
    const auto& constMap = map;
    auto cItHit          = constMap.find(30);
    ASSERT_NE(cItHit, constMap.end());
    EXPECT_EQ(cItHit->second, "c");

    EXPECT_EQ(constMap.find(5), constMap.end());
    EXPECT_EQ(constMap.find(25), constMap.end());
    EXPECT_EQ(constMap.find(99), constMap.end());

    // Const iterators
    int count = 0;
    for (auto it = constMap.begin(); it != constMap.end(); ++it) {
        ++count;
    }
    EXPECT_EQ(count, 3);
}

TEST_F(FlatMapTest, Erase_RemovesExistingAndIgnoresMissingKeys) {
    map[10] = "a";
    map[20] = "b";
    map[30] = "c";

    // Erase non-existent key
    EXPECT_EQ(map.erase(99), 0u);
    EXPECT_EQ(map.size(), 3u);

    // Erase middle key
    EXPECT_EQ(map.erase(20), 1u);
    EXPECT_EQ(map.size(), 2u);
    EXPECT_EQ(map.find(20), map.end());

    // Erase remaining keys
    EXPECT_EQ(map.erase(10), 1u);
    EXPECT_EQ(map.erase(30), 1u);
    EXPECT_TRUE(map.empty());
    EXPECT_EQ(map.erase(10), 0u);
}

TEST_F(FlatMapTest, Clear_EmptiesContainerAndAllowsReuse) {
    map[1] = "one";
    map[2] = "two";
    ASSERT_EQ(map.size(), 2u);

    map.clear();
    EXPECT_TRUE(map.empty());
    EXPECT_EQ(map.size(), 0u);

    // Re-insert after shrink_to_fit() (capacity == 0)
    map[5] = "five";
    EXPECT_EQ(map.size(), 1u);
    EXPECT_EQ(map[5], "five");
}

using DataManagement::SubscriptionTopic;

TEST(SubscriptionTopicTest, Constructors_InitializeFieldsProperly) {
    // Default constructor
    SubscriptionTopic defaultTopic;
    EXPECT_EQ(defaultTopic.category, 0u);
    EXPECT_EQ(defaultTopic.subCategory, 0u);
    EXPECT_EQ(defaultTopic.field, 0u);
    EXPECT_EQ(defaultTopic.index, 0u);

    // Raw uint8_t constructor
    SubscriptionTopic rawTopic(1, 2, 3, 4);
    EXPECT_EQ(rawTopic.category, 1u);
    EXPECT_EQ(rawTopic.subCategory, 2u);
    EXPECT_EQ(rawTopic.field, 3u);
    EXPECT_EQ(rawTopic.index, 4u);

    // Enum Category constructor
    SubscriptionTopic enumTopic(SubscriptionTopic::Category::Forecast, 5, 6, 7);
    EXPECT_EQ(enumTopic.category, static_cast<uint8_t>(SubscriptionTopic::Category::Forecast));
    EXPECT_EQ(enumTopic.subCategory, 5u);
    EXPECT_EQ(enumTopic.field, 6u);
    EXPECT_EQ(enumTopic.index, 7u);
}

TEST(SubscriptionTopicTest, Uint32Conversion_RoundTripsAllByteBoundaries) {
    SubscriptionTopic original(0x12, 0x34, 0x56, 0x78);
    const uint32_t packed = original.toUint32();
    EXPECT_EQ(packed, 0x12345678u);

    SubscriptionTopic unpacked = SubscriptionTopic::fromUint32(packed);
    EXPECT_EQ(unpacked, original);

    // Edge cases: all zeros and all 0xFF
    EXPECT_EQ(SubscriptionTopic::fromUint32(0x00000000u), SubscriptionTopic(0, 0, 0, 0));
    EXPECT_EQ(SubscriptionTopic::fromUint32(0xFFFFFFFFu), SubscriptionTopic(0xFF, 0xFF, 0xFF, 0xFF));
}

TEST(SubscriptionTopicTest, ComparisonOperators_FollowStrictLexicographicalOrder) {
    SubscriptionTopic base(2, 3, 4, 5);

    // Equality & Inequality (covering every short-circuit branch in operator==)
    EXPECT_TRUE(base == SubscriptionTopic(2, 3, 4, 5));
    EXPECT_FALSE(base != SubscriptionTopic(2, 3, 4, 5));

    EXPECT_TRUE(base != SubscriptionTopic(1, 3, 4, 5)); // category differs
    EXPECT_TRUE(base != SubscriptionTopic(2, 2, 4, 5)); // subCategory differs
    EXPECT_TRUE(base != SubscriptionTopic(2, 3, 3, 5)); // field differs
    EXPECT_TRUE(base != SubscriptionTopic(2, 3, 4, 4)); // index differs

    // Less-than operator (testing every precedence level: category > subCategory > field > index)
    EXPECT_TRUE(SubscriptionTopic(1, 9, 9, 9) < base);
    EXPECT_FALSE(SubscriptionTopic(3, 0, 0, 0) < base);

    EXPECT_TRUE(SubscriptionTopic(2, 2, 9, 9) < base);
    EXPECT_FALSE(SubscriptionTopic(2, 4, 0, 0) < base);

    EXPECT_TRUE(SubscriptionTopic(2, 3, 3, 9) < base);
    EXPECT_FALSE(SubscriptionTopic(2, 3, 5, 0) < base);

    EXPECT_TRUE(SubscriptionTopic(2, 3, 4, 4) < base);
    EXPECT_FALSE(SubscriptionTopic(2, 3, 4, 5) < base); // Equal is not less
    EXPECT_FALSE(SubscriptionTopic(2, 3, 4, 6) < base);
}

TEST(SubscriptionTopicTest, Matches_EvaluatesExactAndWildcardSubscriptions) {
    constexpr uint8_t ALL = SubscriptionTopic::ALL;
    SubscriptionTopic event(1, 2, 3, 4);

    // Exact match
    EXPECT_TRUE(event.matches(SubscriptionTopic(1, 2, 3, 4)));

    // Category mismatch (never supports ALL wildcard)
    EXPECT_FALSE(event.matches(SubscriptionTopic(2, 2, 3, 4)));
    EXPECT_FALSE(event.matches(SubscriptionTopic(ALL, 2, 3, 4)));

    // SubCategory wildcard vs mismatch
    EXPECT_TRUE(event.matches(SubscriptionTopic(1, ALL, 3, 4)));
    EXPECT_FALSE(event.matches(SubscriptionTopic(1, 99, 3, 4)));

    // Field wildcard vs mismatch
    EXPECT_TRUE(event.matches(SubscriptionTopic(1, 2, ALL, 4)));
    EXPECT_FALSE(event.matches(SubscriptionTopic(1, 2, 99, 4)));

    // Index wildcard vs mismatch
    EXPECT_TRUE(event.matches(SubscriptionTopic(1, 2, 3, ALL)));
    EXPECT_FALSE(event.matches(SubscriptionTopic(1, 2, 3, 99)));

    // Full category wildcard
    EXPECT_TRUE(event.matches(SubscriptionTopic(1, ALL, ALL, ALL)));
}

TEST(SubscriptionTopicTest, MakeInverter_BuildsExpectedTopic) {
    auto cat = static_cast<AhoyLib::InverterCategory>(1);
    auto fld = static_cast<AhoyLib::InverterField>(5);

    SubscriptionTopic topic = SubscriptionTopic::makeInverter(2, cat, fld);
    EXPECT_EQ(topic.category, static_cast<uint8_t>(SubscriptionTopic::Category::Inverter));
    EXPECT_EQ(topic.subCategory, 1u);
    EXPECT_EQ(topic.field, 5u);
    EXPECT_EQ(topic.index, 2u);
}

#if defined(ENABLE_PLUGIN_POWERMETER)
TEST(SubscriptionTopicTest, MakePowermeter_BuildsExpectedTopic) {
    auto fld = static_cast<Powermeter_DataField>(3);

    SubscriptionTopic topic = SubscriptionTopic::makePowermeter(1, fld);
    EXPECT_EQ(topic.category, static_cast<uint8_t>(SubscriptionTopic::Category::Powermeter));
    EXPECT_EQ(topic.subCategory, 0u);
    EXPECT_EQ(topic.field, 3u);
    EXPECT_EQ(topic.index, 1u);
}
#endif

TEST(DataPointTest, DefaultInitializationAndValidityBounds) {
    DataPoint dp;
    EXPECT_FLOAT_EQ(dp.value, 0.0f);
    EXPECT_EQ(dp.timestamp, 0u);
    EXPECT_EQ(dp.lastChangeTimestamp, 0u);
    EXPECT_EQ(dp.ttl, 0u);
    EXPECT_FALSE(dp.wasResent);

    // TTL = 0 is immediately expired
    EXPECT_FALSE(dp.isValid(0));
    EXPECT_TRUE(dp.isExpired(0));

    // Boundary check: valid for [timestamp, timestamp + ttl - 1], expired at timestamp + ttl
    dp.timestamp = 100;
    dp.ttl       = 10;
    EXPECT_TRUE(dp.isValid(100));
    EXPECT_TRUE(dp.isValid(109));
    EXPECT_FALSE(dp.isValid(110));
    EXPECT_TRUE(dp.isExpired(110));

    // uint32_t wrap-around safety (timestamp near UINT32_MAX)
    dp.timestamp = 0xFFFFFFFAu;
    dp.ttl       = 10;
    EXPECT_TRUE(dp.isValid(0xFFFFFFFFu));   // 5s elapsed < 10
    EXPECT_TRUE(dp.isValid(0x00000003u));   // 9s elapsed < 10
    EXPECT_TRUE(dp.isExpired(0x00000004u)); // 10s elapsed >= 10
}

TEST(DataPointTest, DcStringData_ConstructorsInitializeCorrectly) {
    DcStringData empty;
    EXPECT_FLOAT_EQ(empty.power, 0.0f);
    EXPECT_FLOAT_EQ(empty.voltage, 0.0f);
    EXPECT_FLOAT_EQ(empty.current, 0.0f);

    DcStringData populated(350.5f, 40.2f, 8.7f);
    EXPECT_FLOAT_EQ(populated.power, 350.5f);
    EXPECT_FLOAT_EQ(populated.voltage, 40.2f);
    EXPECT_FLOAT_EQ(populated.current, 8.7f);
}

using Field  = AhoyLib::InverterField;
using Cat    = AhoyLib::InverterCategory;
using SubCat = SubscriptionTopic::Category;

class FakeSubscriber : public IDataSubscriber {
    public:
        SubscriberPriority prio;
        std::vector<SubscriptionTopic> subs;
        std::vector<std::pair<SubscriptionTopic, DataPoint>> received;
        std::function<void(const SubscriptionTopic&, const DataPoint&)> onUpdateCb = nullptr;

        FakeSubscriber(SubscriberPriority p, std::vector<SubscriptionTopic> topics)
            : prio(p)
            , subs(std::move(topics)) {}

        SubscriberPriority getPriority() const override { return prio; }
        std::vector<SubscriptionTopic> getSubscriptions() const override { return subs; }

        void onDataUpdate(const SubscriptionTopic& topic, const DataPoint& data) override {
            received.emplace_back(topic, data);
            if (onUpdateCb)
                onUpdateCb(topic, data);
        }
};

class DataRegistryTest : public ::testing::Test {
    protected:
        void SetUp() override {
            mock_semaphore_available = true;
            Timer.setTimestamp(1000);
        }

        void TearDown() override { mock_semaphore_available = true; }
};

// --- Lifecycle & Mutex Failure Branches ---

TEST_F(DataRegistryTest, MutexFailure_AllOperationsFailSafely) {
    DataRegistry reg;

    SubscriptionTopic topic = SubscriptionTopic::makeInverter(0, Cat::AcChannel, Field::Power);
    FakeSubscriber sub(SubscriberPriority::Normal, {topic});

    mock_semaphore_available = false;

    EXPECT_FALSE(reg.update(topic, 100.0f, 10, 500));
    DataPoint out;
    EXPECT_FALSE(reg.get(topic, out));
    bool cbCalled = false;
    reg.getAll(topic, [&](const SubscriptionTopic&, const DataPoint&) { cbCalled = true; });
    EXPECT_FALSE(cbCalled);
    EXPECT_FALSE(reg.exists(topic));
    EXPECT_FALSE(reg.remove(topic));
    EXPECT_FALSE(reg.addSubscriber(&sub));
    EXPECT_FALSE(reg.removeSubscriber(&sub));
    EXPECT_TRUE(reg.getExpiredKeys(2000).empty());
    EXPECT_EQ(reg.size(), 0u);
    reg.clear(); // Must not crash
}

// --- CRUD, Timestamps & Resent Logic ---

TEST_F(DataRegistryTest, UpdateAndGet_HandlesNewKeysNowFlagAndResentTtl) {
    DataRegistry reg;
    SubscriptionTopic topic(SubscriptionTopic::Category::System, 0, 1, 0);
    FakeSubscriber sub(SubscriberPriority::Normal, {topic});
    ASSERT_TRUE(reg.addSubscriber(&sub));

    // 1. Insert new key with DataRegistry::Now (1) -> uses Timer.getTimestamp()
    Timer.setTimestamp(500);
    ASSERT_TRUE(reg.update(topic, 42.0f, 10, DataRegistry::Now));
    EXPECT_EQ(reg.size(), 1u);
    EXPECT_TRUE(reg.exists(topic));
    ASSERT_EQ(sub.received.size(), 1u);
    EXPECT_EQ(sub.received[0].second.timestamp, 500u);
    EXPECT_FALSE(sub.received[0].second.wasResent);

    // 2. Same value before FactorResentTtl * ttl (10 * 10 = 100s) -> NOT resent
    Timer.setTimestamp(599);
    ASSERT_TRUE(reg.update(topic, 42.0f, 10, 599));
    EXPECT_EQ(sub.received.size(), 1u);

    // 3. Same value at exact resent threshold (500 <= 600 - 100) -> RESENT
    Timer.setTimestamp(600);
    ASSERT_TRUE(reg.update(topic, 42.0f, 10, 600));
    ASSERT_EQ(sub.received.size(), 2u);
    EXPECT_TRUE(sub.received[1].second.wasResent);
    EXPECT_EQ(sub.received[1].second.lastChangeTimestamp, 600u);

    // 4. Value actually changes -> resets wasResent to false
    ASSERT_TRUE(reg.update(topic, 43.0f, 10, 610));
    ASSERT_EQ(sub.received.size(), 3u);
    EXPECT_FALSE(sub.received[2].second.wasResent);

    // 5. DataPoint::Infinity TTL -> never resent even after large time jump
    SubscriptionTopic infTopic(SubscriptionTopic::Category::Forecast, 0, 1, 0);
    ASSERT_TRUE(reg.update(infTopic, 10.0f, DataPoint::Infinity, 100));
    Timer.setTimestamp(999999);
    ASSERT_TRUE(reg.update(infTopic, 10.0f, DataPoint::Infinity, 999999));
    DataPoint dpOut;
    ASSERT_TRUE(reg.get(infTopic, dpOut));
    EXPECT_FALSE(dpOut.wasResent);

    // 6. Remove & Clear
    EXPECT_TRUE(reg.remove(topic));
    EXPECT_FALSE(reg.remove(topic)); // Already removed
    EXPECT_FALSE(reg.get(topic, dpOut));
    reg.clear();
    EXPECT_EQ(reg.size(), 0u);
}

// --- Thresholds for all InverterFields ---

TEST_F(DataRegistryTest, HasValueChanged_CoversAllInverterFieldThresholds) {
    DataRegistry reg;

    auto checkThreshold = [&](Field fld, float initial, float belowDelta, float atDelta) {
        SubscriptionTopic t = SubscriptionTopic::makeInverter(0, Cat::AcChannel, fld);
        FakeSubscriber sub(SubscriberPriority::Normal, {t});
        reg.addSubscriber(&sub);

        reg.update(t, initial, DataPoint::Infinity, 100);
        sub.received.clear();

        reg.update(t, belowDelta, DataPoint::Infinity, 101);
        EXPECT_TRUE(sub.received.empty()) << "Field " << static_cast<int>(fld) << " triggered below threshold";

        reg.update(t, atDelta, DataPoint::Infinity, 102);
        EXPECT_EQ(sub.received.size(), 1u) << "Field " << static_cast<int>(fld) << " did not trigger at threshold";

        reg.removeSubscriber(&sub);
    };

    checkThreshold(Field::Power, 100.0f, 100.9f, 101.0f);           // >= 1.0
    checkThreshold(Field::MaxPower, 100.0f, 100.9f, 101.0f);        // >= 1.0
    checkThreshold(Field::Voltage, 230.0f, 230.4f, 230.5f);         // >= 0.5
    checkThreshold(Field::Current, 10.0f, 10.09f, 10.10f);          // >= 0.1
    checkThreshold(Field::Frequency, 0.0f, 0.09f, 0.10f);           // >= 0.1
    checkThreshold(Field::YieldDay, 500.0f, 509.0f, 510.0f);        // >= 10.0
    checkThreshold(Field::YieldTotal, 10.0f, 10.0005f, 10.002f);    // >= 0.001
    checkThreshold(Field::Temperature, 25.0f, 25.4f, 25.5f);        // >= 0.5
    checkThreshold(Field::MaxTemperature, 25.0f, 25.4f, 25.5f);     // >= 0.5
    checkThreshold(Field::Irradiation, 80.0f, 80.9f, 81.0f);        // >= 1.0
    checkThreshold(Field::ActivePowerControl, 80.0f, 80.9f, 81.0f); // >= 1.0
    checkThreshold(Field::Efficiency, 95.0f, 95.9f, 96.0f);         // >= 1.0
    checkThreshold(Field::QAc, 0.0f, 0.09f, 0.10f);                 // >= 0.1
    checkThreshold(Field::Powerfactor, 0.8f, 0.85f, 0.91f);         // >= 0.1
    checkThreshold(Field::AlarmId, 1.0f, 1.0f, 2.0f);               // > 0
    checkThreshold(Field::Rssi, -70.0f, -71.5f, -72.0f);            // >= 2.0
    checkThreshold(Field::PowerState, 1.0f, 1.0f, 2.0f);            // !=

    // YieldTotal regression guard: decreasing value > 0 must NOT propagate
    SubscriptionTopic yieldTopic = SubscriptionTopic::makeInverter(1, Cat::AcChannel, Field::YieldTotal);
    FakeSubscriber sub(SubscriberPriority::Normal, {yieldTopic});
    reg.addSubscriber(&sub);
    reg.update(yieldTopic, 50.0f, DataPoint::Infinity, 100);
    sub.received.clear();
    reg.update(yieldTopic, 49.0f, DataPoint::Infinity, 101);
    EXPECT_TRUE(sub.received.empty());

    // Explicit reset to 0.0f MUST propagate even below threshold
    SubscriptionTopic pwrTopic = SubscriptionTopic::makeInverter(1, Cat::AcChannel, Field::Power);
    FakeSubscriber pwrSub(SubscriberPriority::Normal, {pwrTopic});
    reg.addSubscriber(&pwrSub);
    reg.update(pwrTopic, 0.2f, DataPoint::Infinity, 100);
    pwrSub.received.clear();
    reg.update(pwrTopic, 0.0f, DataPoint::Infinity, 101);
    EXPECT_EQ(pwrSub.received.size(), 1u);

    // PayloadComplete & default branch always propagate even with identical value
    SubscriptionTopic compTopic(SubscriptionTopic::Category::InverterSum, 0,
                                static_cast<uint8_t>(Field::PayloadComplete), 0);
    FakeSubscriber compSub(SubscriberPriority::Normal, {compTopic});
    reg.addSubscriber(&compSub);
    reg.update(compTopic, 1.0f, DataPoint::Infinity, 100);
    compSub.received.clear();
    reg.update(compTopic, 1.0f, DataPoint::Infinity, 101);
    EXPECT_EQ(compSub.received.size(), 1u);
}

// --- Wildcard Queries & Expiration Filtering ---

TEST_F(DataRegistryTest, GetAllAndGetExpiredKeys_FilterProperly) {
    DataRegistry reg;
    auto t0   = SubscriptionTopic::makeInverter(0, Cat::AcChannel, Field::Power);
    auto t1   = SubscriptionTopic::makeInverter(1, Cat::AcChannel, Field::Power);
    auto tSys = SubscriptionTopic(SubscriptionTopic::Category::System, 0, 1, 0);

    reg.update(t0, 100.0f, 10, 1000); // expires at 1010
    reg.update(t1, 200.0f, 50, 1000); // expires at 1050
    reg.update(tSys, 1.0f, 10, 1000); // expires at 1010

    // getAll with wildcard on inverter index
    std::vector<SubscriptionTopic> matched;
    SubscriptionTopic invWildcard(SubscriptionTopic::Category::Inverter, SubscriptionTopic::ALL, SubscriptionTopic::ALL,
                                  SubscriptionTopic::ALL);
    reg.getAll(invWildcard, [&](const SubscriptionTopic& t, const DataPoint&) { matched.push_back(t); });
    EXPECT_EQ(matched.size(), 2u);

    // getExpiredKeys without filter (returns t0 and tSys at t=1020)
    auto expiredAll = reg.getExpiredKeys(1020);
    EXPECT_EQ(expiredAll.size(), 2u);

    // getExpiredKeys with filter (returns only t0)
    auto expiredInv = reg.getExpiredKeys(1020, invWildcard);
    ASSERT_EQ(expiredInv.size(), 1u);
    EXPECT_EQ(expiredInv[0], t0);
}

// --- Subscriber Management, Deduplication, Priority & Race Conditions ---

TEST_F(DataRegistryTest, Subscribers_PrioritySortingDeduplicationAndReentrancyRace) {
    DataRegistry reg;
    SubscriptionTopic topic = SubscriptionTopic::makeInverter(0, Cat::AcChannel, Field::Power);
    SubscriptionTopic wild(SubscriptionTopic::Category::Inverter, SubscriptionTopic::ALL, SubscriptionTopic::ALL, 0);

    // Nullptr guards
    EXPECT_FALSE(reg.addSubscriber(nullptr));
    EXPECT_FALSE(reg.removeSubscriber(nullptr));

    std::vector<SubscriberPriority> callOrder;

    // Subscriber with multiple matching subscriptions must only be notified ONCE per update
    FakeSubscriber subLow(SubscriberPriority::Low, {topic, wild});
    subLow.onUpdateCb = [&](const SubscriptionTopic&, const DataPoint&) {
        callOrder.push_back(SubscriberPriority::Low);
    };
    FakeSubscriber subCrit(SubscriberPriority::Critical, {topic});
    subCrit.onUpdateCb = [&](const SubscriptionTopic& t, const DataPoint&) {
        callOrder.push_back(SubscriberPriority::Critical);
        // RACE CONDITION 1: Re-entrant read inside notification callback
        DataPoint dp;
        EXPECT_TRUE(reg.get(t, dp));
        // RACE CONDITION 2: Unsubscribe another subscriber while notifySubscribers iterates over COW list
        EXPECT_TRUE(reg.removeSubscriber(&subLow));
    };
    FakeSubscriber subHigh(SubscriberPriority::High, {topic});
    subHigh.onUpdateCb = [&](const SubscriptionTopic&, const DataPoint&) {
        callOrder.push_back(SubscriberPriority::High);
    };
    // Add out of priority order
    ASSERT_TRUE(reg.addSubscriber(&subLow));
    ASSERT_TRUE(reg.addSubscriber(&subHigh));
    ASSERT_TRUE(reg.addSubscriber(&subCrit));
    // Duplicate registration must fail
    EXPECT_FALSE(reg.addSubscriber(&subHigh));
    // Trigger update: COW snapshot keeps subLow valid during current loop, unsubscribes for next
    reg.update(topic, 500.0f, 10, 1000);
    EXPECT_EQ(callOrder,
              (std::vector {SubscriberPriority::Critical, SubscriberPriority::High, SubscriberPriority::Low}));
    EXPECT_EQ(subLow.received.size(), 1u);
    // Next update: subLow is unsubscribed
    callOrder.clear();
    subCrit.onUpdateCb = [&](const SubscriptionTopic&, const DataPoint&) {
        callOrder.push_back(SubscriberPriority::Critical);
    };
    reg.update(topic, 600.0f, 10, 1005);
    EXPECT_EQ(callOrder, (std::vector {SubscriberPriority::Critical, SubscriberPriority::High}));
    // Removing an already removed subscriber returns false
    EXPECT_FALSE(reg.removeSubscriber(&subLow));
}
namespace {

class StoreTestSubscriber : public IDataSubscriber {
    public:
        std::vector<SubscriptionTopic> subs;
        std::vector<std::pair<SubscriptionTopic, DataPoint>> updates;

        explicit StoreTestSubscriber(std::vector<SubscriptionTopic> topics)
            : subs(std::move(topics)) {}

        SubscriberPriority getPriority() const override { return SubscriberPriority::Normal; }
        std::vector<SubscriptionTopic> getSubscriptions() const override { return subs; }

        void onDataUpdate(const SubscriptionTopic& topic, const DataPoint& data) override {
            updates.emplace_back(topic, data);
        }
};

} // namespace

class DataStoreTest : public ::testing::Test {
    protected:
        DataStore store;

        void SetUp() override {
            mock_millis = 0;
            Timer.setTimestamp(1000);
            store.clear();
        }
};

// --- Basic Setters, Getters & Topic Transformations ---

TEST_F(DataStoreTest, SetAndGet_StoresAndQueriesAllDataTypes) {
    EXPECT_EQ(store.getDataPointCount(), 0u);
    EXPECT_EQ(store.getActiveInverterCount(), 0u);

    // 1. Generic set() uses DataRegistry::Now -> Timer.getTimestamp()
    Timer.setTimestamp(2500);
    SubscriptionTopic sysTopic(SubCat::System, 0, 1, 0);
    store.set(sysTopic, 12.5f, 30);

    EXPECT_TRUE(store.hasData(sysTopic));
    EXPECT_EQ(store.getDataPointCount(), 1u);

    DataPoint dp;
    ASSERT_TRUE(store.getData(sysTopic, dp));
    EXPECT_FLOAT_EQ(dp.value, 12.5f);
    EXPECT_EQ(dp.timestamp, 2500u);
    EXPECT_EQ(dp.ttl, 30u);

    // 2. setInverterData()
    store.setInverterData(2, Cat::AcChannel, Field::Power, 450.0f, 3000, 15);
    SubscriptionTopic invTopic = SubscriptionTopic::makeInverter(2, Cat::AcChannel, Field::Power);
    ASSERT_TRUE(store.getData(invTopic, dp));
    EXPECT_FLOAT_EQ(dp.value, 450.0f);
    EXPECT_EQ(dp.timestamp, 3000u);
    EXPECT_EQ(dp.ttl, 15u);

    // 3. setAggregationData() overrides category to InverterSum and index to ALL
    SubscriptionTopic srcTopic = SubscriptionTopic::makeInverter(1, Cat::AcChannel, Field::Power);
    store.setAggregationData(srcTopic, 900.0f, 3100);
    SubscriptionTopic expectedSumTopic(SubCat::InverterSum, static_cast<uint8_t>(Cat::AcChannel),
                                       static_cast<uint8_t>(Field::Power), SubscriptionTopic::ALL);
    ASSERT_TRUE(store.getData(expectedSumTopic, dp));
    EXPECT_FLOAT_EQ(dp.value, 900.0f);
    EXPECT_EQ(dp.ttl, DataRegistry::DefaultTtlInverterData);

    // 4. setForecastData() sets category Forecast, index = hour, subCategory = 0
    store.setForecastData(14, 3, 750.0f, 3200);
    SubscriptionTopic expectedFcTopic(SubCat::Forecast, 0, 3, 14);
    ASSERT_TRUE(store.getData(expectedFcTopic, dp));
    EXPECT_FLOAT_EQ(dp.value, 750.0f);
    EXPECT_EQ(dp.timestamp, 3200u);

    // 5. getAllData() wildcard query
    size_t count = 0;
    SubscriptionTopic allWildcard(SubCat::Inverter, SubscriptionTopic::ALL, SubscriptionTopic::ALL,
                                  SubscriptionTopic::ALL);
    store.getAllData(allWildcard, [&](const SubscriptionTopic& t, const DataPoint&) {
        EXPECT_EQ(t, invTopic);
        ++count;
    });
    EXPECT_EQ(count, 1u);

    // 6. clear() resets count and state
    store.clear();
    EXPECT_EQ(store.getDataPointCount(), 0u);
    EXPECT_FALSE(store.hasData(sysTopic));
}

// --- Subscriber Forwarding ---

TEST_F(DataStoreTest, SubscribeAndUnsubscribe_ForwardsUpdatesToSubscribers) {
    SubscriptionTopic topic = SubscriptionTopic::makeInverter(0, Cat::AcChannel, Field::Voltage);
    StoreTestSubscriber sub({topic});

    EXPECT_TRUE(store.subscribe(&sub));
    EXPECT_FALSE(store.subscribe(&sub)); // Duplicate fails

    store.setInverterData(0, Cat::AcChannel, Field::Voltage, 231.5f, 1000);
    ASSERT_EQ(sub.updates.size(), 1u);
    EXPECT_FLOAT_EQ(sub.updates[0].second.value, 231.5f);

    EXPECT_TRUE(store.unsubscribe(&sub));
    EXPECT_FALSE(store.unsubscribe(&sub)); // Already unsubscribed

    store.setInverterData(0, Cat::AcChannel, Field::Voltage, 235.0f, 1005);
    EXPECT_EQ(sub.updates.size(), 1u); // No further updates
}

// --- Loop & RefreshCallback Throttling Edge Cases ---

TEST_F(DataStoreTest, Loop_RefreshCallbacksRespectExpirationAndMinRefreshInterval) {
    // 1. Empty refreshCallbacks returns immediately
    mock_millis = 10000;
    Timer.setTimestamp(1000);
    EXPECT_EQ(store.loop(), 0u);

    std::vector<SubCat> triggeredCategories;
    store.registerRefreshCallback(SubCat::Inverter, [&](SubCat cat) { triggeredCategories.push_back(cat); });

    // 2. Data present but NOT expired yet (timestamp=1000s, ttl=10s -> expires at 1010s)
    store.setInverterData(0, Cat::AcChannel, Field::Power, 100.0f, 1000, 10);
    Timer.setTimestamp(1009);
    mock_millis = 11000;
    store.loop();
    EXPECT_TRUE(triggeredCategories.empty());

    // 3. Data expires at Timer == 1010s -> triggers callback and records lastRefreshTrigger[Inverter] = 11000ms
    Timer.setTimestamp(1010);
    store.loop();
    ASSERT_EQ(triggeredCategories.size(), 1u);
    EXPECT_EQ(triggeredCategories[0], SubCat::Inverter);

    // 4. Within MinRefreshInterval (60000 ms): must be throttled even though keys are still expired
    mock_millis = 70999; // 11000 + 59999 (< 60000)
    store.loop();
    EXPECT_EQ(triggeredCategories.size(), 1u);

    // 5. At exact MinRefreshInterval boundary (11000 + 60000 == 71000): triggers again
    mock_millis = 71000;
    store.loop();
    EXPECT_EQ(triggeredCategories.size(), 2u);

    // 6. unregisterRefreshCallback() clears both callback and lastRefreshTrigger throttle state
    store.unregisterRefreshCallback(SubCat::Inverter);
    mock_millis = 71001;
    store.loop();
    EXPECT_EQ(triggeredCategories.size(), 2u);

    // Re-registering immediately after unregister must fire without waiting 60s
    store.registerRefreshCallback(SubCat::Inverter, [&](SubCat cat) { triggeredCategories.push_back(cat); });
    store.loop();
    EXPECT_EQ(triggeredCategories.size(), 3u);

    // 7. clear() also resets lastRefreshTrigger
    store.clear();
    store.setInverterData(0, Cat::AcChannel, Field::Power, 100.0f, 1000, 10);
    Timer.setTimestamp(1010);
    mock_millis = 71015; // Only 14ms after previous trigger at 71001, but clear() wiped throttle
    store.loop();
    EXPECT_EQ(triggeredCategories.size(), 4u);
}

// --- Edge Case: Unregistering callback inside loop() execution ---

TEST_F(DataStoreTest, Loop_HandlesMultipleCategoriesIndependently) {
    int invCount = 0;
    int sysCount = 0;

    store.registerRefreshCallback(SubCat::Inverter, [&](SubCat) { ++invCount; });
    store.registerRefreshCallback(SubCat::System, [&](SubCat) { ++sysCount; });

    // Inverter data valid until 1500s, System data valid until 1010s
    store.setInverterData(0, Cat::AcChannel, Field::Power, 100.0f, 1000, 500);
    SubscriptionTopic sysTopic(SubCat::System, 0, 1, 0);
    Timer.setTimestamp(1000);
    store.set(sysTopic, 1.0f, 10);

    Timer.setTimestamp(1010);
    mock_millis = 5000;
    store.loop();

    EXPECT_EQ(invCount, 0);
    EXPECT_EQ(sysCount, 1);
}