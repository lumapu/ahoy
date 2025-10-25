//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_POWERMETER) && defined(ENABLE_MQTT)

#ifndef __PLUGIN_POWERMETER_HPP__
#define __PLUGIN_POWERMETER_HPP__

#include <vector>
#include <memory>
#include <functional>
#include <array>

#include "../../core/Component.hpp"

#include "PowermeterCfg.hpp"

#include "../../config/plugin/powermeter/SettingPowermeter.h"

#include "utils/mqttHelper.h"
#include "../../publisher/mqtt/PubMqtt.hpp"

#include "../HttpClientHelper.hpp"
#include "../JsonHelper.hpp"

#if defined(PM_TYPE_TIBBER)
#include <string.h>
#include <list>

#include "plugins/powermeter/lib/sml.h"

typedef struct {
    const unsigned char OBIS[6];
    void (*Fn)(double &);
    float *Arg;
} OBISHandler;
#endif /*#if defined(PM_TYPE_TIBBER)*/

using namespace jsonHelper;

class Powermeter : public Component {
    public: /* types */
        using NewDataCb = std::function<void(void)>;
        static constexpr uint32_t DeferedDeleteTimeout = 10 * 1000; // milliseconds

    private: /* types */
        enum class Phase { Sum, L1, L2, L3 };

    public:
        Powermeter(IApp *app, HmSystem *sys, HttpClientHelper* httpHelper, NewDataCb newDataCb = nullptr);
        virtual ~Powermeter() = default;

        void setup(SettingPowermeter *cfg, const std::string mqttBaseTopic, bool mqttSendDataAsJSON, PubMqtt *mqtt);
        void loop();

        void cleanDeferredCfgDeletes();
        uint8_t getNumberOfCfgs();
        uint8_t getNextId();
        PowermeterCfg* addCfg(std::unique_ptr<PowermeterCfg> cfg);
        bool replaceCfg(std::unique_ptr<PowermeterCfg> newCfg);
        bool removeCfg(PowermeterCfg* cfg);
        PowermeterCfg* findCfgById(uint8_t id);
        void loopThroughCfgs(std::function<bool(PowermeterCfg* cfg)> cb);

        void onNetworkConnectionChanged(bool connected);
        bool onMqttMessage(const std::string& topic, const std::string& payload);
        //bool onMqttMessage(const std::string& topic, const uint8_t* payload, size_t len);

    private:
        #if defined(PM_TYPE_MQTT)
        void handlePowerPayload(const std::string& topic, const std::string& payload, PowermeterCfg* cfg, Phase phase);
        void handleEnergyTopic(const std::string& topic, const std::string& payload, const std::string& jsonPath, std::map<std::string, float>& sumMap, float& value, const std::string& mqttKey, PowermeterCfg* cfg);
        void handleMqttSendData(PowermeterCfg* cfg, const std::string& mqttKey, float value, uint8_t precision);
        #endif /*PM_TYPE_MQTT*/

    private:
        IApp *app;
        HmSystem *sys;

        SettingPowermeter *cfg;

        std::string mqttTopic;
        bool mqttSendData;
        bool mqttSendDataAsJSON;
        PubMqtt *mqtt;

        bool isInitialized;

        uint32_t previousTsp;

        HttpClientHelper* httpHelper;

        bool newData;
        NewDataCb newDataCb;

    private:
        std::vector<std::unique_ptr<PowermeterCfg>> cfgs;
        std::queue<std::pair<PowermeterCfg*, uint32_t>> deferredCfgDeletes;
        std::map<std::string, float> sumConsum;
        std::map<std::string, float> sumDeliver;

        std::array<char, 1000> val;
        std::string txTopic;
        std::string txPayload;

        bool networkConnected;

};

#endif /*__PLUGIN_POWERMETER_HPP__*/

#endif /*#if defined(PLUGIN_POWERMETER)*/