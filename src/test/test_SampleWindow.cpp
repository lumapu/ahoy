//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>
#include "utils/SampleWindow.hpp"

TEST(SampleWindowTest, HandlesEmptyWindowGracefully) {
    SampleWindow<int32_t, 5> window;
    EXPECT_EQ(window.newSamplesCount(), 0);
    EXPECT_EQ(window.validSamplesCount(), 0);
    EXPECT_EQ(window.consumeMin(), 0);
    EXPECT_EQ(window.consumeAvg(), 0);
    EXPECT_EQ(window.consumeMax(), 0);
}

TEST(SampleWindowTest, RetainsPreviousSamplesAcrossBatches) {
    SampleWindow<int32_t, 5> window;
    // Erster Batch: 2 Werte (z.B. pmValues = 2)
    window.push(100);
    window.push(200);
    EXPECT_EQ(window.newSamplesCount(), 2);
    EXPECT_EQ(window.consumeAvg(), 150);
    EXPECT_EQ(window.newSamplesCount(), 0);
    EXPECT_EQ(window.validSamplesCount(), 2);

    // Zweiter Batch: 2 neue Werte -> nutzt 2 alte + 2 neue = 4 Werte
    window.push(300);
    window.push(400);
    EXPECT_EQ(window.newSamplesCount(), 2);
    EXPECT_EQ(window.validSamplesCount(), 4);
    EXPECT_EQ(window.consumeAvg(), 250); // (100 + 200 + 300 + 400) / 4
}

TEST(SampleWindowTest, WrapsAroundBufferCorrectly) {
    SampleWindow<int32_t, 3> window;
    for (int32_t i = 1; i <= 7; ++i) {
        window.push(i * 10);
    }
    // Im 3er-Puffer liegen jetzt: 50, 60, 70
    EXPECT_EQ(window.validSamplesCount(), 3);
    EXPECT_EQ(window.newSamplesCount(), 3);
    EXPECT_EQ(window.consumeMin(), 50);
    EXPECT_EQ(window.newSamplesCount(), 0);

    window.push(-40);
    EXPECT_EQ(window.newSamplesCount(), 1);
    EXPECT_EQ(window.consumeMax(), 70); // max(60, 70, -40)
}

TEST(SampleWindowTest, ClearResetsBufferAndCounters) {
    SampleWindow<int32_t, 5> window;
    window.push(80);
    window.push(120);
    window.clear();

    EXPECT_EQ(window.validSamplesCount(), 0);
    EXPECT_EQ(window.newSamplesCount(), 0);
    EXPECT_EQ(window.consumeAvg(), 0);
}

TEST(SampleWindowTest, ConsumeLatestReturnsLastPushedValueAndResetsNewCount) {
    SampleWindow<int32_t, 5> window;
    window.push(42);
    window.push(99);

    EXPECT_EQ(window.consumeLatest(), 99);
    EXPECT_EQ(window.newSamplesCount(), 0);
    EXPECT_EQ(window.validSamplesCount(), 2);
}