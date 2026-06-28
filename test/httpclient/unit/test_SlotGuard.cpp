#include <gtest/gtest.h>
#include <atomic>
#include "../../../src/utils/HttpClient/http/HttpTypes.hpp"

TEST(SlotGuard, ConstructorDecrementsSlot) {
    std::atomic<uint8_t> slots{5};
    { SlotGuard g(&slots); EXPECT_EQ(slots.load(), 4); }
}

TEST(SlotGuard, DestructorIncrementsSlot) {
    std::atomic<uint8_t> slots{5};
    { SlotGuard g(&slots); }
    EXPECT_EQ(slots.load(), 5);
}

TEST(SlotGuard, ReleaseIncrementsEarly) {
    std::atomic<uint8_t> slots{5};
    {
        SlotGuard g(&slots);
        EXPECT_EQ(slots.load(), 4);
        g.release();
        EXPECT_EQ(slots.load(), 5);
        // destructor should NOT double-increment
    }
    EXPECT_EQ(slots.load(), 5);
}

TEST(SlotGuard, NullptrIsSafe) {
    // should not crash
    SlotGuard g(nullptr);
    g.release();
    // destructor also runs without crash
}
