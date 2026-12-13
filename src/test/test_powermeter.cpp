#include <gtest/gtest.h>

#include "plugins/JsonHelper.hpp"

#ifndef ENABLE_PLUGIN_POWERMETER
    #define ENABLE_PLUGIN_POWERMETER
#endif
#define ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_HTTP
#define ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_HTTP
#define ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_AHOYSCRIPT_HTTP
#define ENABLE_PLUGIN_POWERMETER_TYPE_ECOTRACKER_HTTP
#define ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_HTTP
#define ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TAS_HTTP
#define ENABLE_PLUGIN_POWERMETER_TYPE_SHRDZM_HTTP
#define ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TC_HTTP
#include "plugins/powermeter/Powermeter.cpp"
#include "plugins/powermeter/PowermeterCfg.cpp"
#undef ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TC_HTTP
#undef ENABLE_PLUGIN_POWERMETER_TYPE_SHRDZM_HTTP
#undef ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_OTTELO_TAS_HTTP
#undef ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA_HTTP
#undef ENABLE_PLUGIN_POWERMETER_TYPE_ECOTRACKER_HTTP
#undef ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_AHOYSCRIPT_HTTP
#undef ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_PRO_3EM_HTTP
#undef ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY_3EM_HTTP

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
            meter.onNetworkConnectionChanged(true);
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
    settings.debug         = true;
    config->refresh        = 15; // verhindert, dass der 10s-Step schon in der Schleife den Timeout auslöst
    config->config["fqdn"] = "meter.example";
    for (unsigned step = 0; step < 3; ++step) { // 3 Schritte: NONE -> INIT -> SEND_REQUEST -> WAIT_FOR_RESPONSE
        mock_millis += 10000;
        meter.loop();
    }
    ASSERT_EQ(config->url, "http://meter.example/status");
    ASSERT_EQ(config->state, Powermeter_State::WAIT_FOR_RESPONSE);

    mock_millis += 15000; // Timeout (15s) abwarten -> FAILED
    meter.loop();
    EXPECT_EQ(config->state, Powermeter_State::FAILED);
    EXPECT_FALSE(http->respond(200, R"({"total_power":120})"));

    // Retry-Zyklus: FAILED -> ERROR (nach 15s) -> SEND_REQUEST (nach 1s) -> WAIT_FOR_RESPONSE
    mock_millis += 15000;
    meter.loop(); // FAILED -> ERROR (nextExec = 1000)
    mock_millis += 1000;
    meter.loop(); // ERROR -> SEND_REQUEST (nextExec = 0)
    mock_millis += 1000;
    meter.loop(); // SEND_REQUEST -> WAIT_FOR_RESPONSE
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

// --- Ergänzungen für Shelly Pro 3EM ---

TEST_F(ShellyPro3EmHttpTest, BuildsCorrectRpcUrlInInit) {
    config->config["fqdn"] = "shelly-pro.local";
    config->state          = Powermeter_State::INIT;
    config->nextExec       = 0;

    meter.loop();

    EXPECT_EQ(config->url, "http://shelly-pro.local/rpc/Shelly.GetStatus?id=0");
    EXPECT_EQ(config->state, Powermeter_State::SEND_REQUEST);
}

TEST_F(ShellyPro3EmHttpTest, PublishesAllPhasesAndEnergyTotals) {
    ASSERT_NO_FATAL_FAILURE(sample(1000, R"({
        "em:0": {
            "total_act_power": 150.5,
            "a_act_power": 50.0,
            "b_act_power": -20.5,
            "c_act_power": 121.0
        },
        "emdata:0": {
            "total_act": 4500,
            "total_act_ret": 1250
        }
    })"));

    DataManagement::DataPoint point;
    ASSERT_TRUE(read(Powermeter_DataField::PowerSum, point));
    EXPECT_FLOAT_EQ(point.value, 150.5f);
    ASSERT_TRUE(read(Powermeter_DataField::PowerL1, point));
    EXPECT_FLOAT_EQ(point.value, 50.0f);
    ASSERT_TRUE(read(Powermeter_DataField::PowerL2, point));
    EXPECT_FLOAT_EQ(point.value, -20.5f);
    ASSERT_TRUE(read(Powermeter_DataField::PowerL3, point));
    EXPECT_FLOAT_EQ(point.value, 121.0f);
    ASSERT_TRUE(read(Powermeter_DataField::EnergyImport, point));
    EXPECT_FLOAT_EQ(point.value, 4.5f);
    ASSERT_TRUE(read(Powermeter_DataField::EnergyExport, point));
    EXPECT_FLOAT_EQ(point.value, 1.25f);
}

// --- Netzwerk-, Queue- & Lifecycle-Tests ---

TEST_F(Shelly3EmHttpTest, HandlesNetworkDisconnectDuringSendRequest) {
    meter.onNetworkConnectionChanged(false);

    // Fall 1: (Tsp - startTsp) < refresh * 1000 -> direkter Wechsel in FAILED
    config->startTsp  = mock_millis;
    config->refresh   = 10;
    config->state     = Powermeter_State::SEND_REQUEST;
    config->nextState = Powermeter_State::SEND_REQUEST;
    config->nextExec  = 0;

    meter.loop();
    EXPECT_EQ(config->state, Powermeter_State::FAILED);
    EXPECT_EQ(config->nextExec, 0U);

    // Fall 2: (Tsp - startTsp) >= refresh * 1000 -> bleibt in SEND_REQUEST mit MinWaitTime (1000ms)
    mock_millis += 15000;
    config->state     = Powermeter_State::SEND_REQUEST;
    config->nextState = Powermeter_State::SEND_REQUEST;
    config->nextExec  = 0;

    meter.loop();
    EXPECT_EQ(config->state, Powermeter_State::SEND_REQUEST);
    EXPECT_EQ(config->nextExec, 1000U);
}

TEST_F(Shelly3EmHttpTest, SkipsExecutionWhenDisabled) {
    // Einzelne Config deaktiviert
    config->enabled  = false;
    config->state    = Powermeter_State::NONE;
    config->nextExec = 0;

    meter.loop();
    EXPECT_EQ(config->state, Powermeter_State::NONE);

    // Komplettes Plugin deaktiviert
    config->enabled  = true;
    settings.enabled = false;
    EXPECT_EQ(meter.loop(), 10000U);
    EXPECT_EQ(config->state, Powermeter_State::NONE);
}

TEST_F(Shelly3EmHttpTest, RemovesConfigAfterDeferredDeleteTimeout) {
    ASSERT_NE(meter.findCfgById(MeterId), nullptr);

    ASSERT_TRUE(meter.removeCfg(config));
    // Vor Ablauf von DeferedDeleteTimeout (10s) passiert noch nichts
    mock_millis += Powermeter::DeferedDeleteTimeout - 1;
    meter.loop();

    // Nach Ablauf von 10s wird die Config endgültig entfernt
    mock_millis += 2;
    meter.loop();
    EXPECT_EQ(meter.findCfgById(MeterId), nullptr);
}

// --- Tests für weitere HTTP-Powermeter-Typen ---

class EcotrackerHttpTest : public Shelly3EmHttpTest {
    protected:
        void SetUp() override {
            Shelly3EmHttpTest::SetUp();
            config->type = Powermeter_Type::Ecotracker_http;
        }
};

TEST_F(EcotrackerHttpTest, BuildsUrlAndParsesJsonPayload) {
    config->config["fqdn"] = "ecotracker.local";
    config->state          = Powermeter_State::INIT;
    config->nextExec       = 0;
    meter.loop();
    EXPECT_EQ(config->url, "http://ecotracker.local/v1/json");

    ASSERT_NO_FATAL_FAILURE(sample(1000, R"({
        "power": 340,
        "powerPhase1": 100,
        "powerPhase2": 110,
        "powerPhase3": 130,
        "energyCounterIn": 12500,
        "energyCounterOut": 3400
    })"));

    DataManagement::DataPoint point;
    ASSERT_TRUE(read(Powermeter_DataField::PowerSum, point));
    EXPECT_FLOAT_EQ(point.value, 340.0f);
    ASSERT_TRUE(read(Powermeter_DataField::PowerL1, point));
    EXPECT_FLOAT_EQ(point.value, 100.0f);
    ASSERT_TRUE(read(Powermeter_DataField::PowerL2, point));
    EXPECT_FLOAT_EQ(point.value, 110.0f);
    ASSERT_TRUE(read(Powermeter_DataField::PowerL3, point));
    EXPECT_FLOAT_EQ(point.value, 130.0f);
    ASSERT_TRUE(read(Powermeter_DataField::EnergyImport, point));
    EXPECT_FLOAT_EQ(point.value, 12.5f);
    ASSERT_TRUE(read(Powermeter_DataField::EnergyExport, point));
    EXPECT_FLOAT_EQ(point.value, 3.4f);
}

class TasmotaHttpTest : public Shelly3EmHttpTest {
    protected:
        void SetUp() override {
            Shelly3EmHttpTest::SetUp();
            config->type = Powermeter_Type::Tasmota_http;
        }
};

TEST_F(TasmotaHttpTest, BuildsUrlAndParsesStatusSnsPayload) {
    config->config["fqdn"] = "tasmota.local";
    config->state          = Powermeter_State::INIT;
    config->nextExec       = 0;
    meter.loop();
    EXPECT_EQ(config->url, "http://tasmota.local/cm?cmnd=status%2010");

    ASSERT_NO_FATAL_FAILURE(sample(1000, R"({
        "StatusSNS": {
            "ENERGY": {
                "Total": 543.21,
                "Supply": 12.34,
                "Power": -250
            }
        }
    })"));

    DataManagement::DataPoint point;
    ASSERT_TRUE(read(Powermeter_DataField::PowerSum, point));
    EXPECT_FLOAT_EQ(point.value, -250.0f);
    ASSERT_TRUE(read(Powermeter_DataField::EnergyImport, point));
    EXPECT_FLOAT_EQ(point.value, 543.21f);
    ASSERT_TRUE(read(Powermeter_DataField::EnergyExport, point));
    EXPECT_FLOAT_EQ(point.value, 12.34f);
}

TEST_F(Shelly3EmHttpTest, DetectsValidAndInvalidSmlPayloads) {
    const std::string validSml("\x1B\x1B\x1B\x1B\x01\x01\x01\x01\x76\x05", 10);
    const std::string wrongHeader("\x1B\x1B\x1B\x1B\x01\x01\x01\x02\x76", 9);
    const std::string tooShort("\x1B\x1B\x1B\x1B\x01\x01\x01", 7);

    EXPECT_TRUE(meter.payloadIsSml(validSml));
    EXPECT_FALSE(meter.payloadIsSml(wrongHeader));
    EXPECT_FALSE(meter.payloadIsSml(tooShort));
    EXPECT_FALSE(meter.payloadIsSml(""));
}

TEST(PowermeterHelperTest, FormatsPayloadBytesAsHex) {
    const std::string bytes("\x1B\x01\xAB\xFF", 4);
    EXPECT_EQ(Powermeter::toHex(bytes, 16), "1B 01 AB FF ");
    EXPECT_EQ(Powermeter::toHex(bytes, 2), "1B 01 ");
}

// --- HTTP-Callback Edge-Cases (Cancelled & Stale Requests) ---

TEST_F(Shelly3EmHttpTest, HandlesCancelledHttpRequest) {
    request(1000);
    ASSERT_EQ(config->state, Powermeter_State::WAIT_FOR_RESPONSE);

    ASSERT_TRUE(http->respond(static_cast<int>(HttpClientQueue::Result::Cancelled), ""));
    EXPECT_EQ(config->nextState, Powermeter_State::FAILED);
    EXPECT_EQ(config->nextExec, 0U);
}

TEST_F(Shelly3EmHttpTest, IgnoresStaleHttpResponseWhenNewRequestIsActive) {
    request(1000);
    ASSERT_EQ(config->state, Powermeter_State::WAIT_FOR_RESPONSE);
    ASSERT_GT(config->httpRequestId, 0U);

    // Simuliere, dass inzwischen ein neuer Request mit neuer ID aktiv ist
    config->httpRequestId += 1;

    ASSERT_TRUE(http->respond(200, R"({"total_power":999})"));

    DataManagement::DataPoint point;
    EXPECT_FALSE(read(Powermeter_DataField::PowerSum, point));
    EXPECT_EQ(config->nextState, Powermeter_State::FAILED);
}

// --- Weitere HTTP-Parser (SHRDZM & Tasmota Ottelo TC) ---

class ShrdzmHttpTest : public Shelly3EmHttpTest {
    protected:
        void SetUp() override {
            Shelly3EmHttpTest::SetUp();
            config->type = Powermeter_Type::Shrdzm_http;
        }
};

TEST_F(ShrdzmHttpTest, BuildsUrlWithCredentials) {
    config->config["fqdn"] = "shrdzm.local";
    config->config["user"] = "admin";
    config->config["pass"] = "secret";
    config->state          = Powermeter_State::INIT;
    config->nextExec       = 0;

    meter.loop();
    EXPECT_EQ(config->url, "http://shrdzm.local/getLastData?user=admin&password=secret");
    EXPECT_EQ(config->state, Powermeter_State::SEND_REQUEST);
}

class TasmotaOtteloTcHttpTest : public Shelly3EmHttpTest {
    protected:
        void SetUp() override {
            Shelly3EmHttpTest::SetUp();
            config->type = Powermeter_Type::Tasmota_Ottelo_Tc_http;
        }
};

TEST_F(TasmotaOtteloTcHttpTest, BuildsUrlAndParsesSmlKeys) {
    config->config["fqdn"] = "ottelo.local";
    config->state          = Powermeter_State::INIT;
    config->nextExec       = 0;

    meter.loop();
    EXPECT_EQ(config->url, "http://ottelo.local/pwr");

    ASSERT_NO_FATAL_FAILURE(sample(1000, R"({
        "sml1": 510.0,
        "sml2": 100.5,
        "sml3": 25.2,
        "sml4": 170.0,
        "sml5": 170.0,
        "sml6": 170.0
    })"));

    DataManagement::DataPoint point;
    ASSERT_TRUE(read(Powermeter_DataField::PowerSum, point));
    EXPECT_FLOAT_EQ(point.value, 510.0f);
    ASSERT_TRUE(read(Powermeter_DataField::EnergyImport, point));
    EXPECT_FLOAT_EQ(point.value, 100.5f);
    ASSERT_TRUE(read(Powermeter_DataField::EnergyExport, point));
    EXPECT_FLOAT_EQ(point.value, 25.2f);
    ASSERT_TRUE(read(Powermeter_DataField::PowerL1, point));
    EXPECT_FLOAT_EQ(point.value, 170.0f);
    ASSERT_TRUE(read(Powermeter_DataField::PowerL2, point));
    EXPECT_FLOAT_EQ(point.value, 170.0f);
    ASSERT_TRUE(read(Powermeter_DataField::PowerL3, point));
    EXPECT_FLOAT_EQ(point.value, 170.0f);
}

// --- Shelly Pro 3EM Ahoy-Script HTTP ---

class ShellyPro3EmAhoyScriptHttpTest : public Shelly3EmHttpTest {
    protected:
        void SetUp() override {
            Shelly3EmHttpTest::SetUp();
            config->type = Powermeter_Type::Shelly_Pro_3EM_ahoyscript_http;
        }
};

TEST_F(ShellyPro3EmAhoyScriptHttpTest, BuildsUrlWithScriptIdAndParsesJson) {
    config->config["fqdn"]      = "shelly-pro.local";
    config->config["script_id"] = 2; // absichtlich als Zahl testen (cfgStr Konvertierung)
    config->state               = Powermeter_State::INIT;
    config->nextExec            = 0;

    meter.loop();
    EXPECT_EQ(config->url, "http://shelly-pro.local/script/2/ahoy");

    ASSERT_NO_FATAL_FAILURE(sample(1000, R"({
        "total_act_power": 310.5,
        "a_act_power": 100.0,
        "b_act_power": 105.0,
        "c_act_power": 105.5,
        "consumed_energy": 12.34,
        "returned_energy": 5.67
    })"));

    DataManagement::DataPoint point;
    ASSERT_TRUE(read(Powermeter_DataField::PowerSum, point));
    EXPECT_FLOAT_EQ(point.value, 310.5f);
    ASSERT_TRUE(read(Powermeter_DataField::PowerL1, point));
    EXPECT_FLOAT_EQ(point.value, 100.0f);
    ASSERT_TRUE(read(Powermeter_DataField::PowerL2, point));
    EXPECT_FLOAT_EQ(point.value, 105.0f);
    ASSERT_TRUE(read(Powermeter_DataField::PowerL3, point));
    EXPECT_FLOAT_EQ(point.value, 105.5f);
    ASSERT_TRUE(read(Powermeter_DataField::EnergyImport, point));
    EXPECT_FLOAT_EQ(point.value, 12.34f);
    ASSERT_TRUE(read(Powermeter_DataField::EnergyExport, point));
    EXPECT_FLOAT_EQ(point.value, 5.67f);
}

// --- Tasmota Ottelo TAS HTTP ---

class TasmotaOtteloTasHttpTest : public Shelly3EmHttpTest {
    protected:
        void SetUp() override {
            Shelly3EmHttpTest::SetUp();
            config->type = Powermeter_Type::Tasmota_Ottelo_Tas_http;
        }
};

TEST_F(TasmotaOtteloTasHttpTest, BuildsUrlAndParsesSmlKeys) {
    config->config["fqdn"] = "ottelo-tas.local";
    config->state          = Powermeter_State::INIT;
    config->nextExec       = 0;

    meter.loop();
    EXPECT_EQ(config->url, "http://ottelo-tas.local/cm?cmnd=script?sml[1];sml[2];sml[3];sml[4];sml[5];sml[6]");

    ASSERT_NO_FATAL_FAILURE(sample(1000, R"({
        "script": {
            "sml[1]": 450.0,
            "sml[2]": 88.5,
            "sml[3]": 12.3,
            "sml[4]": 150.0,
            "sml[5]": 140.0,
            "sml[6]": 160.0
        }
    })"));

    DataManagement::DataPoint point;
    ASSERT_TRUE(read(Powermeter_DataField::PowerSum, point));
    EXPECT_FLOAT_EQ(point.value, 450.0f);
    ASSERT_TRUE(read(Powermeter_DataField::EnergyImport, point));
    EXPECT_FLOAT_EQ(point.value, 88.5f);
    ASSERT_TRUE(read(Powermeter_DataField::EnergyExport, point));
    EXPECT_FLOAT_EQ(point.value, 12.3f);
    ASSERT_TRUE(read(Powermeter_DataField::PowerL1, point));
    EXPECT_FLOAT_EQ(point.value, 150.0f);
    ASSERT_TRUE(read(Powermeter_DataField::PowerL2, point));
    EXPECT_FLOAT_EQ(point.value, 140.0f);
    ASSERT_TRUE(read(Powermeter_DataField::PowerL3, point));
    EXPECT_FLOAT_EQ(point.value, 160.0f);
}
