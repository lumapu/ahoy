//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>

#include <ArduinoJson.h>
#include <cmath>
#include <limits>
#include <string>
#include <thread>
#include <vector>

#include "plugins/JsonHelper.hpp"

namespace {

class JsonHelperTest : public ::testing::Test {
    protected:
        JsonDocument doc;

        void SetUp() override { doc.clear(); }

        void populateSampleDoc() {
            const char* json         = R"({
            "power": 123.5,
            "intVal": 42,
            "negVal": -10.5,
            "zero": 0,
            "flag": true,
            "text": "hello",
            "em:0": {
                "voltage": 230.2,
                "current": 1.5
            },
            "emeters": [
                { "power": 100.0, "nested": { "val": 7.5 } },
                { "power": 250.5, "nested": { "val": 12.5 } }
            ],
            "deep": {
                "level1": {
                    "level2": 99.9
                }
            }
        })";
            DeserializationError err = deserializeJson(doc, json);
            ASSERT_EQ(err, DeserializationError::Ok);
        }
};

// ----------------------------------------------------------------------------
// trim()
// ----------------------------------------------------------------------------

TEST_F(JsonHelperTest, TrimRemovesLeadingAndTrailingWhitespace) {
    EXPECT_EQ(jsonHelper::trim(""), "");
    EXPECT_EQ(jsonHelper::trim("   \t\n\r  "), "");
    EXPECT_EQ(jsonHelper::trim("  abc  "), "abc");
    EXPECT_EQ(jsonHelper::trim("\t\nhello world\r\n"), "hello world");
    EXPECT_EQ(jsonHelper::trim("no_spaces"), "no_spaces");
}

// ----------------------------------------------------------------------------
// getValueFromJson (safe bool overload)
// ----------------------------------------------------------------------------

TEST_F(JsonHelperTest, GetValueFromJsonResolvesValidPaths) {
    populateSampleDoc();
    float val = 0.0f;

    EXPECT_TRUE(jsonHelper::getValueFromJson(doc, "power", val));
    EXPECT_FLOAT_EQ(val, 123.5f);

    EXPECT_TRUE(jsonHelper::getValueFromJson(doc, "  intVal \t", val));
    EXPECT_FLOAT_EQ(val, 42.0f);

    EXPECT_TRUE(jsonHelper::getValueFromJson(doc, "deep.level1.level2", val));
    EXPECT_FLOAT_EQ(val, 99.9f);

    EXPECT_TRUE(jsonHelper::getValueFromJson(doc, "em:0.voltage", val));
    EXPECT_FLOAT_EQ(val, 230.2f);

    EXPECT_TRUE(jsonHelper::getValueFromJson(doc, "emeters[0].power", val));
    EXPECT_FLOAT_EQ(val, 100.0f);

    EXPECT_TRUE(jsonHelper::getValueFromJson(doc, "emeters[1].nested.val", val));
    EXPECT_FLOAT_EQ(val, 12.5f);
}

TEST_F(JsonHelperTest, GetValueFromJsonRejectsInvalidOrMissingPaths) {
    populateSampleDoc();
    float val = -1.0f;

    EXPECT_FALSE(jsonHelper::getValueFromJson(doc, "", val));
    EXPECT_FALSE(jsonHelper::getValueFromJson(doc, "nonexistent", val));
    EXPECT_FALSE(jsonHelper::getValueFromJson(doc, "missing.intermediate.key", val));
    EXPECT_FALSE(jsonHelper::getValueFromJson(doc, "text", val));

    // Malformed array syntax and out-of-bounds indices
    EXPECT_FALSE(jsonHelper::getValueFromJson(doc, "emeters0].power", val));
    EXPECT_FALSE(jsonHelper::getValueFromJson(doc, "emeters[].power", val));
    EXPECT_FALSE(jsonHelper::getValueFromJson(doc, "emeters[-1].power", val));
    EXPECT_FALSE(jsonHelper::getValueFromJson(doc, "emeters[abc].power", val));
    EXPECT_FALSE(jsonHelper::getValueFromJson(doc, "emeters[1a].power", val));
    EXPECT_FALSE(jsonHelper::getValueFromJson(doc, "emeters[99999999999999999999].power", val));
    EXPECT_FALSE(jsonHelper::getValueFromJson(doc, "emeters[5].power", val));

    // Ensure read-only traversal did not mutate the document
    EXPECT_TRUE(doc["missing"].isNull());
}

// ----------------------------------------------------------------------------
// evaluateJsonExpression (safe bool overload)
// ----------------------------------------------------------------------------

TEST_F(JsonHelperTest, EvaluateJsonExpressionComputesArithmeticAndPrecedence) {
    populateSampleDoc();
    float res = 0.0f;

    EXPECT_TRUE(jsonHelper::evaluateJsonExpression(doc, "10 + 20 * 3", res));
    EXPECT_FLOAT_EQ(res, 70.0f);

    EXPECT_TRUE(jsonHelper::evaluateJsonExpression(doc, "(10 + 20) * 3", res));
    EXPECT_FLOAT_EQ(res, 90.0f);

    EXPECT_TRUE(jsonHelper::evaluateJsonExpression(doc, "emeters[0].power + emeters[1].power / 2.0", res));
    EXPECT_FLOAT_EQ(res, 225.25f);

    EXPECT_TRUE(jsonHelper::evaluateJsonExpression(doc, "  ( power - 23.5 ) / 2 + intVal ", res));
    EXPECT_FLOAT_EQ(res, 92.0f);

    EXPECT_TRUE(jsonHelper::evaluateJsonExpression(doc, "em:0.voltage * em:0.current", res));
    EXPECT_FLOAT_EQ(res, 345.3f);
}

TEST_F(JsonHelperTest, EvaluateJsonExpressionHandlesUnaryMinusAndDivisionByZero) {
    populateSampleDoc();
    float res = 0.0f;

    EXPECT_TRUE(jsonHelper::evaluateJsonExpression(doc, "-power", res));
    EXPECT_FLOAT_EQ(res, -123.5f);

    EXPECT_TRUE(jsonHelper::evaluateJsonExpression(doc, "--intVal", res));
    EXPECT_FLOAT_EQ(res, 42.0f);

    EXPECT_TRUE(jsonHelper::evaluateJsonExpression(doc, "-(10 + 5)", res));
    EXPECT_FLOAT_EQ(res, -15.0f);

    // Division by zero leaves the left-hand operand unchanged
    EXPECT_TRUE(jsonHelper::evaluateJsonExpression(doc, "100 / 0", res));
    EXPECT_FLOAT_EQ(res, 100.0f);

    EXPECT_TRUE(jsonHelper::evaluateJsonExpression(doc, "intVal / zero", res));
    EXPECT_FLOAT_EQ(res, 42.0f);
}

TEST_F(JsonHelperTest, EvaluateJsonExpressionHandlesErrorsAndOverflow) {
    populateSampleDoc();
    float res = 0.0f;

    EXPECT_FALSE(jsonHelper::evaluateJsonExpression(doc, "", res));
    EXPECT_FALSE(jsonHelper::evaluateJsonExpression(doc, "   ", res));
    EXPECT_FALSE(jsonHelper::evaluateJsonExpression(doc, "power + unknown_key", res));
    EXPECT_FALSE(jsonHelper::evaluateJsonExpression(doc, "12.34.56", res));

    // Float overflow triggers ERANGE in strtof
    EXPECT_FALSE(jsonHelper::evaluateJsonExpression(doc, "1e500", res));
}

// ----------------------------------------------------------------------------
// evaluateJsonExpression ("+." root wildcard lookup)
// ----------------------------------------------------------------------------

TEST_F(JsonHelperTest, EvaluateWildcardFieldSucceedsWhenUniqueNumericMemberExists) {
    const char* json = R"({
        "scalarRoot": 123,
        "arrayRoot": [],
        "deviceA": { "total_power": 512.75 },
        "deviceB": { "other_metric": 10 }
    })";
    ASSERT_EQ(deserializeJson(doc, json), DeserializationError::Ok);

    float res = 0.0f;
    EXPECT_TRUE(jsonHelper::evaluateJsonExpression(doc, "+.total_power", res));
    EXPECT_FLOAT_EQ(res, 512.75f);

    EXPECT_TRUE(jsonHelper::evaluateJsonExpression(doc, "+.other_metric", res));
    EXPECT_FLOAT_EQ(res, 10.0f);
}

TEST_F(JsonHelperTest, EvaluateWildcardFieldRejectsInvalidSyntaxDuplicatesAndNonNumerics) {
    const char* json = R"({
        "dev1": { "dup": 10.0, "flag": true, "str": "abc" },
        "dev2": { "dup": 20.0 }
    })";
    ASSERT_EQ(deserializeJson(doc, json), DeserializationError::Ok);

    float res = 0.0f;

    // Invalid field names
    EXPECT_FALSE(jsonHelper::evaluateJsonExpression(doc, "+.", res));
    EXPECT_FALSE(jsonHelper::evaluateJsonExpression(doc, "+.bad-char", res));
    EXPECT_FALSE(jsonHelper::evaluateJsonExpression(doc, "+.nested.field", res));

    // Missing field
    EXPECT_FALSE(jsonHelper::evaluateJsonExpression(doc, "+.missing", res));

    // Ambiguous duplicate field across multiple root objects
    EXPECT_FALSE(jsonHelper::evaluateJsonExpression(doc, "+.dup", res));

    // Non-numeric types (bool and string)
    EXPECT_FALSE(jsonHelper::evaluateJsonExpression(doc, "+.flag", res));
    EXPECT_FALSE(jsonHelper::evaluateJsonExpression(doc, "+.str", res));

    // Non-finite float value (NaN)
    doc.clear();
    doc["dev1"]["nanVal"] = std::numeric_limits<float>::quiet_NaN();
    EXPECT_FALSE(jsonHelper::evaluateJsonExpression(doc, "+.nanVal", res));
}

// ----------------------------------------------------------------------------
// Legacy overloads (without bool status flag)
// ----------------------------------------------------------------------------

TEST_F(JsonHelperTest, LegacyEvaluateJsonExpressionCoversAllBranches) {
    populateSampleDoc();

    EXPECT_FLOAT_EQ(jsonHelper::evaluateJsonExpression(doc, "10 + 5 * 2"), 20.0f);
    EXPECT_FLOAT_EQ(jsonHelper::evaluateJsonExpression(doc, "(10 - 4) / 2"), 3.0f);
    EXPECT_FLOAT_EQ(jsonHelper::evaluateJsonExpression(doc, "10 / 0"), 10.0f);
    EXPECT_FLOAT_EQ(jsonHelper::evaluateJsonExpression(doc, "power + intVal"), 165.5f);
    EXPECT_FLOAT_EQ(jsonHelper::evaluateJsonExpression(doc, "em:0.voltage + emeters[1].power"), 480.7f);

    // Invalid paths and overflows return 0.0f
    EXPECT_FLOAT_EQ(jsonHelper::evaluateJsonExpression(doc, "missing.path"), 0.0f);
    EXPECT_FLOAT_EQ(jsonHelper::evaluateJsonExpression(doc, "text"), 0.0f);
    EXPECT_FLOAT_EQ(jsonHelper::evaluateJsonExpression(doc, "emeters0].power"), 0.0f);
    EXPECT_FLOAT_EQ(jsonHelper::evaluateJsonExpression(doc, "emeters[abc].power"), 0.0f);
    EXPECT_FLOAT_EQ(jsonHelper::evaluateJsonExpression(doc, "emeters[99999999999999999999].power"), 0.0f);
    EXPECT_FLOAT_EQ(jsonHelper::evaluateJsonExpression(doc, "1e500"), 0.0f);
}

// ----------------------------------------------------------------------------
// Concurrency / Race Condition Safety
// ----------------------------------------------------------------------------

TEST_F(JsonHelperTest, ConcurrentEvaluationsAreThreadSafe) {
    populateSampleDoc();

    constexpr uint32_t kNumThreads = 8u;
    constexpr uint32_t kIterations = 250u;
    std::vector<std::thread> workers;
    workers.reserve(kNumThreads);

    for (uint32_t t = 0u; t < kNumThreads; ++t) {
        workers.emplace_back([this]() {
            for (uint32_t i = 0u; i < kIterations; ++i) {
                float res1 = 0.0f;
                ASSERT_TRUE(jsonHelper::evaluateJsonExpression(doc, "(power + intVal) * 2.0 - emeters[0].power", res1));
                EXPECT_FLOAT_EQ(res1, 231.0f);

                float res2 = 0.0f;
                EXPECT_FALSE(jsonHelper::evaluateJsonExpression(doc, "nonexistent.branch", res2));
            }
        });
    }

    for (auto& worker : workers) {
        worker.join();
    }
}

TEST_F(JsonHelperTest, RemainingEdgeCasesReachFullBranchCoverage) {
    populateSampleDoc();
    float res = 0.0f;

    // 1. Multiplication, subtraction, and trailing whitespace before ')'
    EXPECT_TRUE(jsonHelper::evaluateJsonExpression(doc, "( 10 * 3   ) - 5", res));
    EXPECT_FLOAT_EQ(res, 25.0f);

    // 2. Wildcard "+." skips root objects that do not contain the target field
    doc.clear();
    const char* json = R"({
        "firstWithoutField": { "unrelated": 1 },
        "secondWithField": { "target": 42.5 }
    })";
    ASSERT_EQ(deserializeJson(doc, json), DeserializationError::Ok);
    EXPECT_TRUE(jsonHelper::evaluateJsonExpression(doc, "+.target", res));
    EXPECT_FLOAT_EQ(res, 42.5f);

    // 3. Legacy overload: whitespace before ')' and pure integer lookup
    populateSampleDoc();
    EXPECT_FLOAT_EQ(jsonHelper::evaluateJsonExpression(doc, "( intVal   )"), 42.0f);
    EXPECT_FLOAT_EQ(jsonHelper::evaluateJsonExpression(doc, "intVal"), 42.0f);
}

} // namespace