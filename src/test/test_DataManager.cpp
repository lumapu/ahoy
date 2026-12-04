//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>
#include <string>
#include <vector>
#include "dataManager/FlatMap.hpp"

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
