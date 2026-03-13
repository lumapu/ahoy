#include <gtest/gtest.h>
#include "../src/publisher/mqtt/PubMqtt.hpp"

class PubMqttTest : public ::testing::Test {
    protected:
        void SetUp() override {
            // Initialisierungen hier
        }

        void TearDown() override {
            // Aufräumen hier
        }
};

TEST_F(PubMqttTest, ClientIdWithLongDeviceName) {
    MockMacAddressProvider macProvider;
    PubMqtt pubMqtt(nullptr, macProvider, nullptr, [](const std::string&, const std::string&, size_t, size_t) {}, []() {});

    SettingMqtt config;
    config.enabled = true;
    config.broker = "192.168.1.1";
    pubMqtt.setup(config, "VeryLongDeviceName", 60); // set long device name to exceed buffer size while client-id is built

    // Überprüfe, ob clientId korrekt terminiert ist
    const char* clientId = pubMqtt.getClientId();
    ASSERT_LE(strlen(clientId), 23);  // 23 Zeichen + Null-Terminierung
    EXPECT_EQ(clientId[23], '\0');    // Sicherstellen, dass kein Overflow
}