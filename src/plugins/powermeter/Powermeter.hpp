//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __POWERMETER_HPP__
    #define __POWERMETER_HPP__

    #if defined(ENABLE_PLUGIN_POWERMETER)

        #define ENABLE_PLUGIN_POWERMETER_DIAGNOSTICS

        #include "core/Component.hpp"
        #include "utils/ConfigRegistry.hpp"
        #include "plugins/powermeter/PowermeterCfg.hpp"

        #include "dataManager/DataStore.hpp"

        #include "hm/HmSystem.hpp"
        #include "utils/HttpClient/HttpClientQueue.hpp"

        #include "config/plugins/powermeter/SettingPowermeter.h"
        #if defined(ENABLE_MQTT)
            #include "publisher/mqtt/PubMqtt.hpp"
        #endif /*ENABLE_MQTT*/

class Powermeter : public Component, public ConfigRegistry<PowermeterCfg> {
    public: /* types */
        using NewDataCb                                = std::function<void(void)>;
        static constexpr uint32_t DeferedDeleteTimeout = 10 * 1000; // milliseconds

        static constexpr uint8_t MaxErrorNum = 3;

        using SubscriptionTopic = DataManagement::SubscriptionTopic;
        using DataRegistry      = DataManagement::DataRegistry;

    private:                                           /* types */
        static constexpr uint32_t NoWaitTime  = 0;     // milliseconds
        static constexpr uint32_t MinWaitTime = 1000;  // milliseconds
        static constexpr uint32_t MaxWaitTime = 60000; // milliseconds

        static constexpr uint16_t HttpCodeOk = 200;

        typedef enum { NONE = 0U, INIT = 1U, RUN = 2U } state_t;

        enum class Phase { Sum, L1, L2, L3 };

        // bitmask of data fields to publish in acceptResult()
        static constexpr uint8_t AllFields = 0xFF;
        static constexpr uint8_t fieldBit(Powermeter_DataField f) { return 1U << static_cast<uint8_t>(f); }
        static_assert(static_cast<unsigned>(Powermeter_DataField::EnergyExport) < 8, "updated mask too small");

    public:
        Powermeter(IApp* app, HmSystem* sys, std::shared_ptr<HttpClientQueue> httpQueue, NewDataCb newDataCb = nullptr);
        virtual ~Powermeter() = default;

        #if defined(ENABLE_MQTT)
        void setup(SettingPowermeter* cfg, const std::string mqttBaseTopic, bool mqttSendDataAsJSON, PubMqtt* mqtt);
        #else  /*ENABLE_MQTT*/
        void setup(SettingPowermeter* cfg);
        #endif /*ENABLE_MQTT*/

        uint32_t loop();

        boolean payloadIsJson(const std::string& payload);
        static std::string toHex(const std::string& s, size_t maxBytes = 16);
        boolean payloadIsSml(const std::string& payload);

        void onNetworkConnectionChanged(bool connected);

        #if defined(ENABLE_MQTT)
        bool onMqttMessage(const std::string& topic, const std::string& payload);
        #endif /*ENABLE_MQTT*/

    private:
        bool isConnected();
        bool parseResultJson(PowermeterCfg& pmCfg, JsonDocument& doc);
        bool parseResultSml(PowermeterCfg& pmCfg, const std::string& payload);
        bool parseStringToFloat(const std::string& strIn, float& floatOut);
        bool parsePayloadToFloat(const PowermeterCfg& pmCfg, const std::string& topic, const std::string& payload,
                                 float& out);
        bool parseResultValue(PowermeterCfg& pmCfg, const std::string& topic, const std::string& payload);
        bool parseResult(PowermeterCfg& pmCfg, const std::string& topic, const std::string& payload);

        void acceptResult(PowermeterCfg& pmCfg, uint8_t updated = AllFields);

        #if defined(ENABLE_MQTT)
        void sendData(PowermeterCfg* cfg);
        #endif /*ENABLE_MQTT*/

    private:
        IApp* app;
        HmSystem* sys;

        SettingPowermeter* cfg;

        #if defined(ENABLE_MQTT)
        std::string mqttTopic;
        bool mqttSendDataAsJSON;
        PubMqtt* mqtt;
        #endif /*ENABLE_MQTT*/
        bool isInitialized;

        std::shared_ptr<HttpClientQueue> httpQueue;

        bool newData;
        NewDataCb newDataCb;

    private:
        state_t state;
        state_t oldState;

        std::map<std::string, float> sumConsum;
        std::map<std::string, float> sumDeliver;

        std::array<char, 1000> val;
        std::string txTopic;
        std::string txPayload;

        bool networkConnected;
};

    #endif /*ENABLE_PLUGIN_POWERMETER*/

#endif /*__POWERMETER_HPP__*/
