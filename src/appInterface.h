//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __APP_INTERFACE_HPP__
    #define __APP_INTERFACE_HPP__

    #include "defines.h"

    #include <ESPAsyncWebServer.h>
    #include <functional>
    #include <ArduinoJson.h>

    #include "core/ComponentControl.hpp"

// abstract interface to App. Make members of App accessible from child class
// like web or API without forward declaration
class Radio;    // forward declaration
class Inverter; // forward declaration

class IApp {
    public:
        virtual ~IApp() {}
        virtual void registerComponent(Component* comp, std::function<void()> setupCb = nullptr,
                                       std::function<void()> lastWillCb = nullptr) = 0;
        virtual void unregisterComponent(Component::Type type)                     = 0;
    #if defined(ENABLE_COMPONENT_TIMER)
        virtual void getComponentTimings(JsonObject obj) = 0;
    #endif
        virtual void getTimerList(JsonObject obj)    = 0;
        virtual void componentLastWill()             = 0;
        virtual void getLoadAverages(JsonObject obj) = 0;

        virtual bool saveSettings(bool reboot)        = 0;
        virtual bool readSettings(const char* path)   = 0;
        virtual bool eraseSettings()                  = 0;
        virtual void getConfiguration(JsonObject obj) = 0;
    #if defined(ENABLE_PLUGIN_SYSLOG)
        virtual void getSyslogInfos(JsonObject obj) = 0;
    #endif
        virtual bool setConfiguration(JsonObject obj) = 0;
        virtual bool getSavePending()                 = 0;
        virtual bool getShouldReboot()                = 0;
        virtual void setRebootFlag()                  = 0;
        virtual void setUpdateState()                 = 0;
        virtual void resetRtcMemory()                 = 0;

        virtual void scanNetworks()                                        = 0;
        virtual void disableAP(uint8_t delaySeconds)                       = 0;
        virtual bool getAvailNetworks(JsonObject obj)                      = 0;
        virtual bool isNetworkConnected(std::function<void(String ip)> cb) = 0;
        virtual void setWifiCredentials(JsonObject obj)                    = 0;
        virtual bool setDtuPassword(const std::string pwd)                 = 0;
        virtual uint32_t getWifiConnectCount()                             = 0;

        virtual bool getWasInCh12to14(void) const = 0;
        virtual String getIp(void)                = 0;
        virtual String getMac(void)               = 0;
        virtual String getDeviceName()            = 0;
        virtual bool isApActive(void)             = 0;

        // virtual uint32_t getSunrise() = 0;
        // virtual uint32_t getSunset() = 0;
        virtual std::pair<uint32_t, uint32_t> getSunriseSunSet() const           = 0;
        virtual std::pair<uint32_t, uint32_t> getSunriseSunSetWithOffset() const = 0;
        virtual void setTimestamp(uint32_t newTime)                              = 0;
        virtual uint32_t getTimezoneOffset()                                     = 0;

        virtual bool setControlRequest(Inverter* iv, uint8_t cmd) = 0;

        virtual bool getRebootRequestState() = 0;

        virtual bool getNrfEnabled() = 0;
        virtual bool getCmtEnabled() = 0;

        virtual void setInverterFirmwareUpdateActive(bool active) = 0;
        virtual bool isInverterCommunicationPaused() const        = 0;

    #if defined(ENABLE_MQTT)
        virtual void setMqttDiscoveryFlag() = 0;
        virtual bool getMqttIsConnected()   = 0;
        virtual void getMqttInfos(
            std::function<void(const bool connected, const uint8_t reason, const uint32_t rx, const uint32_t tx,
                               const uint32_t notConnected, const uint32_t publishDuration[])>
                cb) const = 0;

        virtual void subscribeExtern(const char* subTopic, uint8_t qos) = 0;
        virtual void unsubscribeExtern(const char* subTopic)            = 0;
        virtual void getSubscriptionList(JsonObject obj)                = 0;
    #endif

    #if defined(ETHERNET)
        virtual bool isWiredConnection() = 0;
    #endif

    #if defined(ENABLE_PLUGIN_WIREGUARD)
        virtual void getWireGuardInfos(JsonObject obj) = 0;
    #endif

        virtual void lock(bool fromWeb)                                                            = 0;
        virtual char* unlock(const char* clientIp, bool loginFromWeb)                              = 0;
        virtual void resetLockTimeout(void)                                                        = 0;
        virtual bool isProtected(const char* clientIp, const char* token, bool askedFromWeb) const = 0;

    #if defined(ENABLE_PLUGIN_HISTORY)
        virtual void historyEventListener(uint8_t type)             = 0;
        virtual void getHistoryValues(uint8_t type, JsonObject obj) = 0;
        #if defined(ENABLE_PLUGIN_HISTORY_LOAD_DATA)
        virtual void addValueToHistory(uint8_t historyType, uint8_t valueType, uint32_t value) = 0;
        #endif
    #endif
        virtual std::shared_ptr<Radio> getRadioObj(bool nrf) = 0;
};

#endif /*__APP_INTERFACE_HPP__*/
