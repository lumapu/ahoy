#include <gtest/gtest.h>

#include "plugins/JsonHelper.hpp"

#define ENABLE_PLUGIN_POWERMETER
#define ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_HTTP
#define ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_HTTP
#include "plugins/powermeter/Powermeter.cpp"
#include "plugins/powermeter/PowermeterCfg.cpp"
#undef ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_HTTP
#undef ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_HTTP
#undef ENABLE_PLUGIN_POWERMETER

#include "utils/Scheduler.hpp"

TEST(PowermeterJsonTest, ReadsTotalAndPhasePower) {
    JsonDocument payload;
    ASSERT_FALSE(deserializeJson(payload, R"({"total_power":120,"emeters":[{"power":-30}]})"));

    float watts = 0;
    ASSERT_TRUE(jsonHelper::evaluateJsonExpression(payload, "total_power", watts));
    EXPECT_FLOAT_EQ(watts, 120.0f);
    ASSERT_TRUE(jsonHelper::evaluateJsonExpression(payload, "emeters[0].power", watts));
    EXPECT_FLOAT_EQ(watts, -30.0f);
}

TEST(PowermeterJsonTest, DistinguishesZeroFromMissingOrInvalidPower) {
    JsonDocument payload;
    ASSERT_FALSE(deserializeJson(payload, R"({"total_power":0,"invalid_power":"offline"})"));

    float watts = 42.0f;
    ASSERT_TRUE(jsonHelper::evaluateJsonExpression(payload, "total_power", watts));
    EXPECT_FLOAT_EQ(watts, 0.0f);
    EXPECT_FALSE(jsonHelper::evaluateJsonExpression(payload, "missing_power", watts));
    EXPECT_FALSE(jsonHelper::evaluateJsonExpression(payload, "invalid_power", watts));
}

namespace {
class Shelly3EmHttpTest : public ::testing::Test {
    protected:
        static constexpr uint8_t MeterId      = 7;
        static constexpr auto Ttl             = DataManagement::DataRegistry::DefaultTtlPowermeter;
        const unsigned long previousMillis    = mock_millis;
        const uint32_t previousTimestamp      = Timer.getTimestamp();
        std::shared_ptr<HttpClientQueue> http = std::make_shared<HttpClientQueue>();
        SettingPowermeter settings;
        unsigned updates = 0;
        Powermeter meter {nullptr, nullptr, http, [this] { ++updates; }};
        PowermeterCfg* config = meter.addCfg(std::make_unique<PowermeterCfg>(MeterId));

        void SetUp() override {
            Data.clear();
            settings.enabled = true;
            config->enabled  = true;
            config->type     = Powermeter_Type::Shelly_3EM_http;
            config->url      = "http://meter.example/status";
            meter.setup(&settings);
        }

        void TearDown() override {
            Data.clear();
            mock_millis = previousMillis;
            Timer.setTimestamp(previousTimestamp);
            mock_psram_present = false;
            ESP                = {};
        }

        void request(uint32_t timestamp) {
            Timer.setTimestamp(timestamp);
            mock_millis += 10000;
            config->state = Powermeter_State::SEND_REQUEST;
            meter.loop();
        }

        void sample(uint32_t timestamp, const std::string& payload, int status = 200) {
            request(timestamp);
            ASSERT_TRUE(http->respond(status, payload));
        }

        bool read(Powermeter_DataField field, DataManagement::DataPoint& point) const {
            return Data.getData(DataManagement::SubscriptionTopic::makePowermeter(MeterId, field), point);
        }
};
} // namespace

TEST_F(Shelly3EmHttpTest, PublishesOneWattAndRefreshesItsTimestamp) {
    ASSERT_NO_FATAL_FAILURE(sample(1000, R"({"total_power":120})"));
    ASSERT_NO_FATAL_FAILURE(sample(1010, R"({"total_power":1})"));

    DataManagement::DataPoint point;
    ASSERT_TRUE(read(Powermeter_DataField::PowerSum, point));
    EXPECT_FLOAT_EQ(point.value, 1.0f);
    EXPECT_EQ(point.timestamp, 1010U);
}

TEST_F(Shelly3EmHttpTest, MissingPhaseDoesNotRefreshItsTimestamp) {
    ASSERT_NO_FATAL_FAILURE(sample(1000, R"({"total_power":120,"emeters":[{"power":80}]})"));
    ASSERT_NO_FATAL_FAILURE(sample(1000 + Ttl, R"({"total_power":100})"));

    DataManagement::DataPoint point;
    ASSERT_TRUE(read(Powermeter_DataField::PowerL1, point));
    EXPECT_FLOAT_EQ(point.value, 80.0f);
    EXPECT_EQ(point.timestamp, 1000U);
    EXPECT_FALSE(point.isValid(Timer.getTimestamp()));
}

TEST_F(Shelly3EmHttpTest, PublishesOneKilowattHourAndIgnoresIncompleteTotals) {
    ASSERT_NO_FATAL_FAILURE(sample(1000, R"({"emeters":[{"total":200},{"total":300},{"total":500}]})"));
    ASSERT_NO_FATAL_FAILURE(sample(1010, R"({"emeters":[{"total":9999}]})"));

    DataManagement::DataPoint point;
    ASSERT_TRUE(read(Powermeter_DataField::EnergyImport, point));
    EXPECT_FLOAT_EQ(point.value, 1.0f);
    EXPECT_EQ(point.timestamp, 1000U);
}

TEST_F(Shelly3EmHttpTest, PublishesAllPhasesAndBothCompleteEnergyTotals) {
    ASSERT_NO_FATAL_FAILURE(sample(1000, R"({"total_power":0,"emeters":[
        {"power":-80,"total":500,"total_returned":300},
        {"power":30,"total":600,"total_returned":500},
        {"power":50,"total":900,"total_returned":700}]})"));

    DataManagement::DataPoint point;
    ASSERT_TRUE(read(Powermeter_DataField::PowerSum, point));
    EXPECT_FLOAT_EQ(point.value, 0.0f);
    ASSERT_TRUE(read(Powermeter_DataField::PowerL1, point));
    EXPECT_FLOAT_EQ(point.value, -80.0f);
    ASSERT_TRUE(read(Powermeter_DataField::PowerL2, point));
    EXPECT_FLOAT_EQ(point.value, 30.0f);
    ASSERT_TRUE(read(Powermeter_DataField::PowerL3, point));
    EXPECT_FLOAT_EQ(point.value, 50.0f);
    ASSERT_TRUE(read(Powermeter_DataField::EnergyImport, point));
    EXPECT_FLOAT_EQ(point.value, 2.0f);
    ASSERT_TRUE(read(Powermeter_DataField::EnergyExport, point));
    EXPECT_FLOAT_EQ(point.value, 1.5f);
}

TEST_F(Shelly3EmHttpTest, RejectsInvalidJsonAndUnsuccessfulHttpResponses) {
    ASSERT_NO_FATAL_FAILURE(sample(1000, R"({"total_power":120})"));
    ASSERT_NO_FATAL_FAILURE(sample(1001, R"({"total_power":})"));
    ASSERT_NO_FATAL_FAILURE(sample(1002, R"({"total_power":90})", 503));
    ASSERT_NO_FATAL_FAILURE(sample(1003, ""));

    DataManagement::DataPoint point;
    ASSERT_TRUE(read(Powermeter_DataField::PowerSum, point));
    EXPECT_FLOAT_EQ(point.value, 120.0f);
    EXPECT_EQ(point.timestamp, 1000U);
}

TEST_F(Shelly3EmHttpTest, SchedulesRequestsAndRetriesAfterTimeout) {
    settings.debug = true;
    meter.onNetworkConnectionChanged(true);
    config->config["fqdn"] = "meter.example";
    for (unsigned step = 0; step < 4; ++step) {
        mock_millis += 10000;
        meter.loop();
    }
    ASSERT_EQ(config->url, "http://meter.example/status");
    ASSERT_EQ(config->state, Powermeter_State::WAIT_FOR_RESPONSE);

    mock_millis += 10000;
    meter.loop();
    EXPECT_EQ(config->state, Powermeter_State::FAILED);
    EXPECT_FALSE(http->respond(200, R"({"total_power":120})"));

    for (unsigned step = 0; step < 3; ++step) {
        mock_millis += 10000;
        meter.loop();
    }
    ASSERT_EQ(config->state, Powermeter_State::WAIT_FOR_RESPONSE);
    ASSERT_TRUE(http->respond(200, R"({"total_power":120})"));
    EXPECT_EQ(config->state, Powermeter_State::OK);
    EXPECT_EQ(updates, 0U);

    mock_millis += 1000;
    meter.loop();
    EXPECT_EQ(config->state, Powermeter_State::SEND_REQUEST);
    EXPECT_EQ(updates, 1U);

    mock_millis += 1000;
    meter.loop();
    EXPECT_FALSE(http->respond(200, R"({"total_power":120})"));
    EXPECT_EQ(updates, 1U);
}

TEST_F(Shelly3EmHttpTest, IgnoresResponseAfterConfigurationReplacement) {
    request(1000);
    auto replacement     = std::make_unique<PowermeterCfg>(MeterId);
    replacement->enabled = true;
    replacement->type    = Powermeter_Type::Shelly_3EM_http;
    ASSERT_TRUE(meter.replaceCfg(std::move(replacement)));
    config = meter.findCfgById(MeterId);

    ASSERT_TRUE(http->respond(200, R"({"total_power":120})"));
    DataManagement::DataPoint point;
    EXPECT_FALSE(read(Powermeter_DataField::PowerSum, point));

    ASSERT_NO_FATAL_FAILURE(sample(1010, R"({"total_power":100})"));
    ASSERT_TRUE(read(Powermeter_DataField::PowerSum, point));
    EXPECT_FLOAT_EQ(point.value, 100.0f);
}

TEST_F(Shelly3EmHttpTest, PublishesWithPsramAndPreservesPreviousDataOnLowMemory) {
    settings.debug     = true;
    mock_psram_present = true;
    ESP.freePsram      = 4096;
    ASSERT_NO_FATAL_FAILURE(sample(1000, R"({"total_power":120})"));

    ESP.freePsram = 0;
    ASSERT_NO_FATAL_FAILURE(sample(1001, R"({"total_power":90})"));
    mock_psram_present = false;
    ESP.maxAllocHeap   = 0;
    ASSERT_NO_FATAL_FAILURE(sample(1002, R"({"total_power":80})"));

    DataManagement::DataPoint point;
    ASSERT_TRUE(read(Powermeter_DataField::PowerSum, point));
    EXPECT_FLOAT_EQ(point.value, 120.0f);
    EXPECT_EQ(point.timestamp, 1000U);
}

class ShellyPro3EmHttpTest : public Shelly3EmHttpTest {
    protected:
        void SetUp() override {
            Shelly3EmHttpTest::SetUp();
            config->type = Powermeter_Type::Shelly_Pro_3EM_http;
        }
};

TEST_F(ShellyPro3EmHttpTest, PublishesOneWattAndRefreshesItsTimestamp) {
    ASSERT_NO_FATAL_FAILURE(sample(1000, R"({"em:0":{"total_act_power":120}})"));
    ASSERT_NO_FATAL_FAILURE(sample(1010, R"({"em:0":{"total_act_power":1}})"));

    DataManagement::DataPoint point;
    ASSERT_TRUE(read(Powermeter_DataField::PowerSum, point));
    EXPECT_FLOAT_EQ(point.value, 1.0f);
    EXPECT_EQ(point.timestamp, 1010U);
}

TEST_F(ShellyPro3EmHttpTest, MissingPhaseDoesNotRefreshItsTimestamp) {
    ASSERT_NO_FATAL_FAILURE(sample(1000, R"({"em:0":{"total_act_power":120,"a_act_power":80}})"));
    ASSERT_NO_FATAL_FAILURE(sample(1000 + Ttl, R"({"em:0":{"total_act_power":100}})"));

    DataManagement::DataPoint point;
    ASSERT_TRUE(read(Powermeter_DataField::PowerL1, point));
    EXPECT_FLOAT_EQ(point.value, 80.0f);
    EXPECT_EQ(point.timestamp, 1000U);
    EXPECT_FALSE(point.isValid(Timer.getTimestamp()));
}

TEST_F(Shelly3EmHttpTest, IgnoresResponseFromStaleHttpRequestId) {
    // Send initial HTTP request and capture its request ID
    request(1000);
    const uint32_t staleRequestId = config->httpRequestId;
    ASSERT_NE(staleRequestId, 0U);

    // Trigger a newer request before the first one finishes
    request(1005);
    ASSERT_NE(config->httpRequestId, 0U);
    ASSERT_NE(config->httpRequestId, staleRequestId);

    // Late response for the stale request (FIFO) must be ignored
    ASSERT_TRUE(http->respond(200, R"({"total_power":120})"));
    DataManagement::DataPoint point;
    EXPECT_FALSE(read(Powermeter_DataField::PowerSum, point));
    EXPECT_NE(config->httpRequestId, 0U);

    // Response for the active request must be accepted
    ASSERT_TRUE(http->respond(200, R"({"total_power":100})"));
    ASSERT_TRUE(read(Powermeter_DataField::PowerSum, point));
    EXPECT_FLOAT_EQ(point.value, 100.0f);
    EXPECT_EQ(point.timestamp, 1005U);
    EXPECT_EQ(config->httpRequestId, 0U);
}
