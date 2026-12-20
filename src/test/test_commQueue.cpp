//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>
#include <vector>
#include <cstdint>

#include "hm/hmDefines.h"
#include <freertos/semphr.h>

// Exercise the firmware semaphore path with the native FreeRTOS mock.
#define ESP32
#include "hm/CommQueue.cpp"
#undef ESP32

// External mock clock from test/mocks/utils/DebugPrint.hpp
extern uint32_t mock_millis;

// TESTABLE SUBCLASS (exposes protected members & nested types for testing)
class TestableCommQueue : public CommQueue {
    public:
        using CommQueue::DefaultAttempts;
        using CommQueue::QueueElement;
        using CommQueue::QueueSize;

        using CommQueue::add;
        using CommQueue::addCommand;
        using CommQueue::addPriorityCommand;
        using CommQueue::cmdRequeue;
        using CommQueue::cmdReset;
        using CommQueue::get;
        using CommQueue::getPendingCount;
        using CommQueue::getQueueSize;
};

using QueueElement                = TestableCommQueue::QueueElement;
constexpr uint8_t DefaultAttempts = TestableCommQueue::DefaultAttempts;

// HM serials (prefix 0x1141...); the real Inverter requires a serial number
static AhoyLib::HmSerial makeSerial(uint64_t serial) {
    AhoyLib::HmSerial s {};
    s.u64 = serial;
    return s;
}

class CommQueueTest : public ::testing::Test {
    protected:
        TestableCommQueue queue;
        Inverter iv0 {makeSerial(0x114182001234ULL)};
        Inverter iv1 {makeSerial(0x114182001235ULL)};

        void SetUp() override {
            mock_millis = 1000;

            // Configure distinct inverter indices and firmware versions
            iv0.setIndex(0);
            iv0.info.firmwareVersion = 10110; // < 10112

            iv1.setIndex(1);
            iv1.info.firmwareVersion = 10112; // >= 10112
        }
};

// BASIC STATE & EMPTY QUEUE
TEST_F(CommQueueTest, InitialState_IsEmptyWithExpectedCapacity) {
    EXPECT_EQ(queue.getPendingCount(), 0);
    EXPECT_GT(queue.getQueueSize(), 0);

    bool callbackCalled = false;
    queue.get([&](QueueElement*) { callbackCalled = true; });

    EXPECT_FALSE(callbackCalled);
    EXPECT_EQ(queue.getPendingCount(), 0);
}

// FIFO & PRIORITY ORDERING
TEST_F(CommQueueTest, AddCommand_PreservesFifoOrder) {
    queue.addCommand(&iv0, HmPacketId::GetIvRFVersion, 0x00);
    queue.addCommand(&iv0, HmPacketId::StatusAndCommand, 0x0B);
    queue.addCommand(&iv1, HmPacketId::IvRssi, 0x01);

    EXPECT_EQ(queue.getPendingCount(), 3);

    std::vector<HmPacketId> order;
    while (queue.getPendingCount() > 0) {
        queue.get([&](QueueElement* q) {
            ASSERT_NE(q, nullptr);
            order.push_back(q->pid);
        });
    }

    ASSERT_EQ(order.size(), 3);
    EXPECT_EQ(order[0], HmPacketId::GetIvRFVersion);
    EXPECT_EQ(order[1], HmPacketId::StatusAndCommand);
    EXPECT_EQ(order[2], HmPacketId::IvRssi);
    EXPECT_EQ(queue.getPendingCount(), 0);
}

TEST_F(CommQueueTest, AddPriorityCommand_PlacesElementAtFrontAndWrapsReadPointer) {
    queue.addCommand(&iv0, HmPacketId::StatusAndCommand, 0x0B);
    queue.addPriorityCommand(&iv0, HmPacketId::ControlCommand, 0x01);
    queue.addPriorityCommand(&iv1, HmPacketId::GetIvRFVersion, 0x00);

    EXPECT_EQ(queue.getPendingCount(), 3);

    std::vector<HmPacketId> order;
    while (queue.getPendingCount() > 0) {
        queue.get([&](QueueElement* q) { order.push_back(q->pid); });
    }

    // Last added priority command must be popped first
    ASSERT_EQ(order.size(), 3);
    EXPECT_EQ(order[0], HmPacketId::GetIvRFVersion);
    EXPECT_EQ(order[1], HmPacketId::ControlCommand);
    EXPECT_EQ(order[2], HmPacketId::StatusAndCommand);
}

// DUPLICATE DETECTION (isIncluded)
TEST_F(CommQueueTest, AddCommand_IgnoresExactDuplicates) {
    queue.addCommand(&iv0, HmPacketId::StatusAndCommand, 0x0B);
    queue.addCommand(&iv0, HmPacketId::StatusAndCommand, 0x0B);         // Exact duplicate
    queue.addPriorityCommand(&iv0, HmPacketId::StatusAndCommand, 0x0B); // Duplicate via priority

    EXPECT_EQ(queue.getPendingCount(), 1);
}

TEST_F(CommQueueTest, AddCommand_AllowsSamePidIfInverterOrSubDiffers) {
    queue.addCommand(&iv0, HmPacketId::StatusAndCommand, 0x0B);
    queue.addCommand(&iv1, HmPacketId::StatusAndCommand, 0x0B); // Different inverter index
    queue.addCommand(&iv0, HmPacketId::StatusAndCommand, 0x0C); // Different sub-command

    EXPECT_EQ(queue.getPendingCount(), 3);
}

TEST_F(CommQueueTest, DuplicateCanBeReAddedAfterBeingPopped) {
    queue.addCommand(&iv0, HmPacketId::StatusAndCommand, 0x0B);
    EXPECT_EQ(queue.getPendingCount(), 1);

    queue.get([](QueueElement*) {});
    EXPECT_EQ(queue.getPendingCount(), 0);

    // Now that it was removed, adding the same command again must succeed
    queue.addCommand(&iv0, HmPacketId::StatusAndCommand, 0x0B);
    EXPECT_EQ(queue.getPendingCount(), 1);
}

// DIRECT ADD OVERLOADS (BY VALUE & BY POINTER)
TEST_F(CommQueueTest, AddByValue_AppendsElementWithoutDuplicateCheck) {
    QueueElement el1(&iv0, HmPacketId::IvRssi, 0x00);
    QueueElement el2(&iv0, HmPacketId::IvRssi, 0x00);

    queue.add(std::move(el1));
    queue.add(std::move(el2));

    EXPECT_EQ(queue.getPendingCount(), 2);
}

TEST_F(CommQueueTest, AddByPointer_ResetsAttemptsOnlyWhenRequested) {
    QueueElement el1(&iv0, HmPacketId::StatusAndCommand, 0x0B);
    el1.attempts    = 1;
    el1.attemptsMax = 2;

    queue.add(&el1, false); // Keep modified attempts

    QueueElement el2(&iv0, HmPacketId::IvRssi, 0x00);
    el2.attempts    = 1;
    el2.attemptsMax = 2;

    queue.add(&el2, true); // Reset to DefaultAttempts

    EXPECT_EQ(queue.getPendingCount(), 2);

    queue.get([](QueueElement* q) {
        EXPECT_EQ(q->pid, HmPacketId::StatusAndCommand);
        EXPECT_EQ(q->attempts, 1);
        EXPECT_EQ(q->attemptsMax, 2);
    });

    queue.get([](QueueElement* q) {
        EXPECT_EQ(q->pid, HmPacketId::IvRssi);
        EXPECT_EQ(q->attempts, DefaultAttempts);
        EXPECT_EQ(q->attemptsMax, DefaultAttempts);
    });
}

// CMD RESET & CMD REQUEUE
TEST_F(CommQueueTest, CmdReset_RestoresDefaultAttemptsAndAppendsToEnd) {
    queue.addCommand(&iv0, HmPacketId::GetIvRFVersion, 0x00);

    QueueElement el(&iv0, HmPacketId::StatusAndCommand, 0x0B);
    el.attempts    = 0;
    el.attemptsMax = 1;
    el.nextTryTs   = 0;

    queue.cmdReset(&el);
    EXPECT_EQ(queue.getPendingCount(), 2);

    // First item is GetIvRFVersion
    queue.get([](QueueElement* q) { EXPECT_EQ(q->pid, HmPacketId::GetIvRFVersion); });

    // Second item is the reset command
    queue.get([](QueueElement* q) {
        EXPECT_EQ(q->pid, HmPacketId::StatusAndCommand);
        EXPECT_EQ(q->attempts, DefaultAttempts);
        EXPECT_EQ(q->attemptsMax, DefaultAttempts);
        EXPECT_EQ(q->nextTryTs, 0); // Not a ControlCommand, so nextTryTs stays 0
    });
}

TEST_F(CommQueueTest, CmdReset_ControlCommandDelaysNextTryForNewFirmware) {
    mock_millis = 5000;

    // Firmware >= 10112 and nextTryTs == 0 -> adds 3600ms delay
    QueueElement elNewFw(&iv1, HmPacketId::ControlCommand, 0x01);
    elNewFw.attempts  = 1;
    elNewFw.nextTryTs = 0;

    queue.cmdReset(&elNewFw);

    queue.get([](QueueElement* q) {
        EXPECT_EQ(q->attempts, DefaultAttempts);
        EXPECT_EQ(q->nextTryTs, 5000 + 3600);
    });
}

TEST_F(CommQueueTest, CmdReset_ControlCommandDoesNotDelayForOldFirmwareOrExistingTimestamp) {
    mock_millis = 5000;

    // Case 1: Firmware < 10112 -> no delay
    QueueElement elOldFw(&iv0, HmPacketId::ControlCommand, 0x01);
    elOldFw.nextTryTs = 0;
    queue.cmdReset(&elOldFw);

    // Case 2: Firmware >= 10112, but nextTryTs already set -> do not overwrite
    QueueElement elExistingTs(&iv1, HmPacketId::ControlCommand, 0x02);
    elExistingTs.nextTryTs = 1234;
    queue.cmdReset(&elExistingTs);

    queue.get([](QueueElement* q) { EXPECT_EQ(q->nextTryTs, 0); });

    queue.get([](QueueElement* q) { EXPECT_EQ(q->nextTryTs, 1234); });
}

TEST_F(CommQueueTest, CmdRequeue_PreservesRemainingAttemptsAndAppendsToEnd) {
    queue.addCommand(&iv0, HmPacketId::GetIvRFVersion, 0x00);

    QueueElement el(&iv0, HmPacketId::StatusAndCommand, 0x0B);
    el.attempts    = 2;
    el.attemptsMax = 5;

    queue.cmdRequeue(&el);
    EXPECT_EQ(queue.getPendingCount(), 2);

    // Skip first item
    queue.get([](QueueElement*) {});

    // Verify requeued item kept its attempts count
    queue.get([](QueueElement* q) {
        EXPECT_EQ(q->pid, HmPacketId::StatusAndCommand);
        EXPECT_EQ(q->attempts, 2);
        EXPECT_EQ(q->attemptsMax, 5);
    });
}

// RING BUFFER WRAP-AROUND STRESS TEST
TEST_F(CommQueueTest, RingBuffer_HandlesMultipleWrapAroundCycles) {
    const uint8_t capacity  = queue.getQueueSize();
    const uint8_t batchSize = capacity - 1; // Keep below capacity so rdPtr != wrPtr

    // Cycle through the ring buffer 3 times to verify inc() wrap-around
    for (int cycle = 0; cycle < 3; ++cycle) {
        for (uint8_t i = 0; i < batchSize; ++i) {
            queue.addCommand(&iv0, HmPacketId::StatusAndCommand, i);
        }
        EXPECT_EQ(queue.getPendingCount(), batchSize);

        for (uint8_t i = 0; i < batchSize; ++i) {
            bool called = false;
            queue.get([&](QueueElement* q) {
                called = true;
                EXPECT_EQ(q->sub, i);
            });
            EXPECT_TRUE(called);
        }
        EXPECT_EQ(queue.getPendingCount(), 0);
    }
}
