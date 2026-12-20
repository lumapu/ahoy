//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#include <memory>
#include <utility>
#include <vector>

#include "appInterface.h"
#include "hm/HmInverter.hpp"
#include "hm/HmInverter.cpp"

// Test double for the real IApp interface (appInterface.h). Everything is a no-op except
// setControlRequest(), which records the request like the old IApp mock did.
// Keep the preprocessor guards in sync with appInterface.h, otherwise the class stays abstract.
class TestApp : public IApp {
    public:
        struct Request {
                HmSubControlCmd command;
                uint16_t limitInTenthsOfWatts;
        };
        std::vector<Request> requests;
        bool acceptRequest = true;

        bool setControlRequest(Inverter* iv, uint8_t cmd) override {
            requests.push_back({static_cast<HmSubControlCmd>(cmd), iv->powerLimitSetPoint.first});
            return acceptRequest;
        }

        void registerComponent(Component*, std::function<void()> = nullptr, std::function<void()> = nullptr) override {}
        void unregisterComponent(Component::Type) override {}
#if defined(ENABLE_COMPONENT_TIMER)
        void getComponentTimings(JsonObject) override {}
#endif
        void getTimerList(JsonObject) override {}
        void componentLastWill() override {}
        void getLoadAverages(JsonObject) override {}

        bool saveSettings(bool) override { return true; }
        bool readSettings(const char*) override { return true; }
        bool eraseSettings() override { return true; }
        void getConfiguration(JsonObject) override {}
#if defined(ENABLE_PLUGIN_SYSLOG)
        void getSyslogInfos(JsonObject) override {}
#endif
        bool setConfiguration(JsonObject) override { return true; }
        bool getSavePending() override { return false; }
        bool getShouldReboot() override { return false; }
        void setRebootFlag() override {}
        void setUpdateState() override {}
        void resetRtcMemory() override {}

        void scanNetworks() override {}
        void disableAP(uint8_t) override {}
        bool getAvailNetworks(JsonObject) override { return false; }
        bool isNetworkConnected(std::function<void(String ip)>) override { return true; }
        void setWifiCredentials(JsonObject) override {}
        bool setDtuPassword(const std::string) override { return true; }
        uint32_t getWifiConnectCount() override { return 0; }

        bool getWasInCh12to14(void) const override { return false; }
        String getIp(void) override { return String(); }
        String getMac(void) override { return String(); }
        String getDeviceName() override { return String(); }
        bool isApActive(void) override { return false; }

        std::pair<uint32_t, uint32_t> getSunriseSunSet() const override { return {0, 0}; }
        std::pair<uint32_t, uint32_t> getSunriseSunSetWithOffset() const override { return {0, 0}; }
        void setTimestamp(uint32_t) override {}
        uint32_t getTimezoneOffset() override { return 0; }

        bool getRebootRequestState() override { return false; }

        bool getNrfEnabled() override { return false; }
        bool getCmtEnabled() override { return false; }

        void setInverterFirmwareUpdateActive(bool) override {}
        bool isInverterCommunicationPaused() const override { return false; }

#if defined(ENABLE_MQTT)
        void setMqttDiscoveryFlag() override {}
        bool getMqttIsConnected() override { return false; }
        void getMqttInfos(std::function<void(const bool, const uint8_t, const uint32_t, const uint32_t, const uint32_t,
                                             const uint32_t[])>) const override {}
        void subscribeExtern(const char*, uint8_t) override {}
        void unsubscribeExtern(const char*) override {}
        void getSubscriptionList(JsonObject) override {}
#endif

#if defined(ETHERNET)
        bool isWiredConnection() override { return false; }
#endif

#if defined(ENABLE_PLUGIN_WIREGUARD)
        void getWireGuardInfos(JsonObject) override {}
#endif

        void lock(bool) override {}
        char* unlock(const char*, bool) override { return nullptr; }
        void resetLockTimeout(void) override {}
        bool isProtected(const char*, const char*, bool) const override { return false; }

#if defined(ENABLE_PLUGIN_HISTORY)
        void historyEventListener(uint8_t) override {}
        void getHistoryValues(uint8_t, JsonObject) override {}
    #if defined(ENABLE_PLUGIN_HISTORY_LOAD_DATA)
        void addValueToHistory(uint8_t, uint8_t, uint32_t) override {}
    #endif
#endif
        std::shared_ptr<Radio> getRadioObj(bool) override { return nullptr; }
};
