//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>
#include <time.h>

#include "utils/helper.h"
#include "utils/helper.cpp"

namespace {
    class ScopedTimezone {
    public:
        explicit ScopedTimezone(const char *tz) {
            const char *old = std::getenv("TZ");
            if (old != nullptr) {
                hadOld_ = true;
                oldTz_ = old;
            }
            setenv("TZ", tz, 1);
            tzset();
        }

        ~ScopedTimezone() {
            if (hadOld_) {
                setenv("TZ", oldTz_.c_str(), 1);
            } else {
                unsetenv("TZ");
            }
            tzset();
        }

    private:
        bool hadOld_{false};
        std::string oldTz_{};
    };

    class HelperTest : public ::testing::Test {
    protected:
        void SetUp() override {
            // Ensure deterministic timezone behavior across all time formatting tests
            setenv("TZ", "UTC0", 1);
            tzset();
        }
    };
} // namespace

//-----------------------------------------------------------------------------
// Macros
//-----------------------------------------------------------------------------

TEST_F(HelperTest, CheckMaskEvaluatesBitmasksAccurately) {
    EXPECT_TRUE(CHECK_MASK(0x0Fu, 0x05u));
    EXPECT_TRUE(CHECK_MASK(0xFFu, 0xFFu));
    EXPECT_FALSE(CHECK_MASK(0x04u, 0x05u));
    EXPECT_FALSE(CHECK_MASK(0x00u, 0x01u));
}

TEST_F(HelperTest, CopyU32MacrosSerializeBytesInExpectedOrder) {
    uint8_t buf[4] = {0u, 0u, 0u, 0u};
    const uint32_t val = 0x12345678u;

    CP_U32_LittleEndian(buf, val);
    EXPECT_EQ(buf[0], 0x12u);
    EXPECT_EQ(buf[1], 0x34u);
    EXPECT_EQ(buf[2], 0x56u);
    EXPECT_EQ(buf[3], 0x78u);

    CP_U32_BigEndian(buf, val);
    EXPECT_EQ(buf[0], 0x78u);
    EXPECT_EQ(buf[1], 0x56u);
    EXPECT_EQ(buf[2], 0x34u);
    EXPECT_EQ(buf[3], 0x12u);
}

//-----------------------------------------------------------------------------
// IP Conversion
//-----------------------------------------------------------------------------

TEST_F(HelperTest, Ip2ArrParsesValidIpv4Strings) {
    uint8_t ip[4] = {0xFFu, 0xFFu, 0xFFu, 0xFFu};

    ah::ip2Arr(ip, "192.168.178.42");
    EXPECT_EQ(ip[0], 192u);
    EXPECT_EQ(ip[1], 168u);
    EXPECT_EQ(ip[2], 178u);
    EXPECT_EQ(ip[3], 42u);
}

TEST_F(HelperTest, Ip2ArrHandlesEmptyAndBoundaryStrings) {
    uint8_t ip[4] = {1u, 2u, 3u, 4u};

    ah::ip2Arr(ip, "");
    EXPECT_EQ(ip[0], 0u);
    EXPECT_EQ(ip[1], 0u);
    EXPECT_EQ(ip[2], 0u);
    EXPECT_EQ(ip[3], 0u);

    // 15 characters max before the 16-char loop bound stops parsing
    ah::ip2Arr(ip, "255.255.255.255");
    EXPECT_EQ(ip[0], 255u);
    EXPECT_EQ(ip[1], 255u);
    EXPECT_EQ(ip[2], 255u);
    EXPECT_EQ(ip[3], 255u);
}

TEST_F(HelperTest, Ip2CharFormatsValidAndZeroLeadingIps) {
    char buf[16];
    std::memset(buf, 'X', sizeof(buf));

    uint8_t zeroIp[4] = {0u, 168u, 1u, 1u};
    ah::ip2Char(zeroIp, buf);
    EXPECT_EQ(buf[0], '\0');

    uint8_t validIp[4] = {10u, 0u, 12u, 254u};
    ah::ip2Char(validIp, buf);
    EXPECT_STREQ(buf, "10.0.12.254");
}

//-----------------------------------------------------------------------------
// Rounding Helpers
//-----------------------------------------------------------------------------

TEST_F(HelperTest, RoundFunctionsRoundToExpectedDecimals) {
    EXPECT_FLOAT_EQ(ah::round1(1.24f), 1.2f);
    EXPECT_FLOAT_EQ(ah::round1(1.26f), 1.3f);
    EXPECT_FLOAT_EQ(ah::round1(-2.36f), -2.4f);

    EXPECT_FLOAT_EQ(ah::round2(3.14159f), 3.14f);
    EXPECT_FLOAT_EQ(ah::round2(3.146f), 3.15f);
    EXPECT_FLOAT_EQ(ah::round2(-0.006f), -0.01f);

    EXPECT_FLOAT_EQ(ah::round3(1.2344f), 1.234f);
    EXPECT_FLOAT_EQ(ah::round3(1.2346f), 1.235f);
    EXPECT_FLOAT_EQ(ah::round3(0.0f), 0.0f);
}

//-----------------------------------------------------------------------------
// Date & Time Formatting
//-----------------------------------------------------------------------------

TEST_F(HelperTest, GetDateTimeStrFormatsEpochAndHandlesZero) {
    EXPECT_EQ(ah::getDateTimeStr(0), String("n/a"));

    // 2023-11-14 22:13:20 UTC
    const time_t sample = 1700000000;
    EXPECT_EQ(ah::getDateTimeStr(sample), String("2023-11-14 22:13:20"));
}

TEST_F(HelperTest, GetDateTimeStrFileFormatsFilenameSafeString) {
    EXPECT_EQ(ah::getDateTimeStrFile(0), String("na"));

    // 2023-11-14 22:13:20 UTC
    const time_t sample = 1700000000;
    EXPECT_EQ(ah::getDateTimeStrFile(sample), String("2023-11-14_22-13-20"));
}

TEST_F(HelperTest, GetTimeStrFormatsTimeAndHandlesZero) {
    EXPECT_EQ(ah::getTimeStr(0), String("n/a"));

    // 2023-11-14 22:13:20 UTC
    const time_t sample = 1700000000;
    EXPECT_EQ(ah::getTimeStr(sample), String("22:13:20"));
}

TEST_F(HelperTest, GetTimeStrMsExtractsMillisecondsAndHandlesZero) {
    EXPECT_EQ(ah::getTimeStrMs(0u), String("n/a"));

    const String formatted = ah::getTimeStrMs(123456789ULL);
    ASSERT_EQ(formatted.length(), 12u);
    EXPECT_TRUE(formatted.endsWith(".789"));
}

TEST_F(HelperTest, GetTimeOffsetComputesUtcAndDayRolloverOffsets) {
    // 2023-11-14 23:30:00 UTC
    const time_t lateUtc = 1700004600;
    EXPECT_EQ(ah::getTimeOffset(lateUtc), 0);

    {
        // UTC+2: crosses midnight into next calendar day (local_tm.tm_mday > utc_tm.tm_mday)
        ScopedTimezone tz("UTC-2");
        EXPECT_EQ(ah::getTimeOffset(lateUtc), 7200);
    }

    // 2023-11-14 01:30:00 UTC
    const time_t earlyUtc = 1699925400;
    {
        // UTC-3: crosses midnight into previous calendar day (local_tm.tm_mday < utc_tm.tm_mday)
        ScopedTimezone tz("UTC+3");
        EXPECT_EQ(ah::getTimeOffset(earlyUtc), -10800);
    }
}

//-----------------------------------------------------------------------------
// Serial & String Formatting
//-----------------------------------------------------------------------------

TEST_F(HelperTest, Serial2u64ParsesFullAndTruncatedHexStrings) {
    EXPECT_EQ(ah::Serial2u64("112233445566"), 0x0000112233445566ULL);
    EXPECT_EQ(ah::Serial2u64("aabbccddeeff"), 0x0000AABBCCDDEEFFULL);
    EXPECT_EQ(ah::Serial2u64("AABBCCDDEEFF"), 0x0000AABBCCDDEEFFULL);

    // Stops on null terminator for odd or short strings
    EXPECT_EQ(ah::Serial2u64(""), 0ULL);
    EXPECT_EQ(ah::Serial2u64("1"), 0ULL);
    EXPECT_EQ(ah::Serial2u64("11223"), 0x0000112200000000ULL);
}

TEST_F(HelperTest, ToStringPrecFormatsFloatsAndHandlesInvalidPrecision) {
    EXPECT_EQ(ah::to_string_prec(12.3456f, 2), "12.35");
    EXPECT_EQ(ah::to_string_prec(12.6f, 0), "13");
    EXPECT_EQ(ah::to_string_prec(-0.125f, 3), "-0.125");

    // Negative precision causes snprintf to return < 0 on standard libc implementations
    const std::string negPrec = ah::to_string_prec(1.5f, -1);
    EXPECT_TRUE(negPrec.empty() || negPrec == "1.500000");
}

//-----------------------------------------------------------------------------
// Platform Specific Helpers
//-----------------------------------------------------------------------------

TEST_F(HelperTest, GetMaxAllocHeapRespectsReserve) {
#if defined(ESP32)
    const uint32_t freeDefault = ah::getMaxAllocHeap();
    const uint32_t freeZeroReserve = ah::getMaxAllocHeap(0);
    EXPECT_GE(freeZeroReserve, freeDefault);

    // Reserve exceeding available heap must clamp to 0 instead of underflowing
    EXPECT_EQ(ah::getMaxAllocHeap(0x7FFFFFFF), 0u);
#else
    EXPECT_EQ(ah::getMaxAllocHeap(1024), 0u);
#endif
}

TEST_F(HelperTest, ReadTemperatureReturnsValidReading) {
#if defined(ESP32)
    const float temp = ah::readTemperature();
    EXPECT_FALSE(std::isnan(temp));
#else
    EXPECT_FLOAT_EQ(ah::readTemperature(), 0.0f);
#endif
}

//-----------------------------------------------------------------------------
// Concurrency / Race Condition Checks
//-----------------------------------------------------------------------------

TEST_F(HelperTest, StatelessHelpersAreThreadSafeUnderConcurrentLoad) {
    constexpr size_t kNumThreads = 4u;
    constexpr int kIterations = 250;
    std::vector<std::thread> workers;
    workers.reserve(kNumThreads);

    for (size_t t = 0u; t < kNumThreads; ++t) {
        workers.emplace_back([t]() {
            uint8_t ip[4] = {0u, 0u, 0u, 0u};
            char ipStr[16] = {0};

            for (int i = 0; i < kIterations; ++i) {
                ah::ip2Arr(ip, "10.20.30.40");
                EXPECT_EQ(ip[0], 10u);
                EXPECT_EQ(ip[3], 40u);

                ah::ip2Char(ip, ipStr);
                EXPECT_STREQ(ipStr, "10.20.30.40");

                EXPECT_EQ(ah::Serial2u64("114182012345"), 0x0000114182012345ULL);
                EXPECT_EQ(ah::to_string_prec(static_cast<float>(t) + 0.25f, 2),
                          std::to_string(t) + ".25");
                EXPECT_EQ(ah::getTimeOffset(1700000000), 0);
            }
        });
    }

    for (auto &worker : workers) {
        worker.join();
    }
}
