//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_POWERMETER)

#ifndef __PLUGIN_POWERMETER_HPP__
#define __PLUGIN_POWERMETER_HPP__



#include <vector>
#include <memory>
#include <functional>
#include <array>
#include <map>

#include "../../core/Component.hpp"

#include "PowermeterCfg.hpp"

#include "../../config/plugins/powermeter/SettingPowermeter.h"

#include "../../dataManager/DataStore.hpp"

#include "../../utils/ConfigRegistry.hpp"
#include "../../utils/HttpClient/HttpClientQueue.hpp"
#if defined(ENABLE_MQTT)
    #include "../../utils/mqttHelper.h"
    #include "../../publisher/mqtt/PubMqtt.hpp"
#endif

#include "../JsonHelper.hpp"

#if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER)
#include <string.h>
#include <list>

typedef struct {
    const unsigned char OBIS[6];
    void (*Fn)(double &);
    float *Arg;
} OBISHandler;
#endif /*#if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER)*/



using namespace jsonHelper;



class Powermeter : public Component, public ConfigRegistry<PowermeterCfg> {
    public: /* types */
        using NewDataCb = std::function<void(void)>;
        static constexpr uint32_t DeferedDeleteTimeout = 10 * 1000; // milliseconds

        using SubscriptionTopic = DataManagement::SubscriptionTopic;
        using DataRegistry = DataManagement::DataRegistry;

    private: /* types */
        static constexpr uint8_t noWaitTime = 0; // seconds
        static constexpr uint8_t minWaitTime = 2; // seconds
        static constexpr uint8_t maxWaitTime = 60; // seconds
        static constexpr uint16_t HttpCodeOk = 200;

        typedef enum {
            NONE = 0U,
            INIT = 1U,
            RUN = 2U
        } state_t;

        enum class Phase { Sum, L1, L2, L3 };

    public:
        Powermeter(IApp *app, HmSystem *sys, std::shared_ptr<HttpClientQueue> httpQueue, NewDataCb newDataCb = nullptr);
        virtual ~Powermeter() = default;

        #if defined(ENABLE_MQTT)
            void setup(SettingPowermeter *cfg, const std::string mqttBaseTopic, bool mqttSendDataAsJSON, PubMqtt *mqtt);
        #else
            void setup(SettingPowermeter *cfg);
        #endif
        void loop();
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY)
            void loop_Type_Shelly(PowermeterCfg& cfg, uint8_t cfgId, uint8_t cfgGeneration);
        #endif /* defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHELLY) */
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA)
            void loop_Type_Tasmota(PowermeterCfg& cfg, uint8_t cfgId, uint8_t cfgGeneration);
        #endif /* defined(ENABLE_PLUGIN_POWERMETER_TYPE_TASMOTA) */
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_MQTT)
            void loop_Type_Mqtt(PowermeterCfg& cfg, uint8_t cfgId, uint8_t cfgGeneration);
        #endif /* defined(ENABLE_PLUGIN_POWERMETER_TYPE_MQTT) */
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_HICHI)
            void loop_Type_Hichi(PowermeterCfg& cfg, uint8_t cfgId, uint8_t cfgGeneration);
        #endif /* defined(ENABLE_PLUGIN_POWERMETER_TYPE_HICHI) */
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER)
            void loop_Type_Tibber(PowermeterCfg& cfg, uint8_t cfgId, uint8_t cfgGeneration);
        #endif /* defined(ENABLE_PLUGIN_POWERMETER_TYPE_TIBBER) */
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHRDZM)
            void loop_Type_Shrdzm(PowermeterCfg& cfg, uint8_t cfgId, uint8_t cfgGeneration);
        #endif /* defined(ENABLE_PLUGIN_POWERMETER_TYPE_SHRDZM) */

        void onNetworkConnectionChanged(bool connected);
        #if defined(ENABLE_MQTT)
        bool onMqttMessage(const std::string& topic, const std::string& payload);
        #endif /*ENABLE_MQTT*/

    private:
        #if defined(ENABLE_PLUGIN_POWERMETER_TYPE_MQTT) && defined(ENABLE_MQTT)
        void handlePowerPayload(const std::string& topic, const std::string& payload, PowermeterCfg& cfg, Phase phase);
        void handleEnergyTopic(const std::string& topic, const std::string& payload, const std::string& jsonPath, std::map<std::string, float>& sumMap, float& value, const std::string& mqttKey, PowermeterCfg& cfg);
        void handleMqttSendData(PowermeterCfg& cfg, const std::string& mqttKey, float value, uint8_t precision);
        #endif /*ENABLE_PLUGIN_POWERMETER_TYPE_MQTT*/

        #if defined(ENABLE_MQTT)
        void sendData(PowermeterCfg* cfg);
        #endif /*ENABLE_MQTT*/

    private:
        IApp *app;
        HmSystem *sys;

        SettingPowermeter *cfg;

        #if defined(ENABLE_MQTT)
            std::string mqttTopic;
            bool mqttSendDataAsJSON;
            PubMqtt *mqtt;
        #endif /*ENABLE_MQTT*/
        bool isInitialized;

        uint32_t previousTsp;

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



#endif /* __PLUGIN_POWERMETER_HPP__ */

#endif /* #if defined(ENABLE_PLUGIN_POWERMETER) */