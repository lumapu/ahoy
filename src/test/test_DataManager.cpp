//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>
#include <string>
#include <vector>
#include "dataManager/FlatMap.hpp"
#include "dataManager/SubscriptionTopic.hpp"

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
    EXPECT_EQ(keys, (std::vector<int>{10, 15, 20, 30}));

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

    EXPECT_EQ(map.find(5), map.end());   // Before first element
    EXPECT_EQ(map.find(15), map.end());  // Between elements
    EXPECT_EQ(map.find(99), map.end());  // After last element

    // Const find: covers const lowerBound() and both branches of const find()
    const auto& constMap = map;
    auto cItHit = constMap.find(30);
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