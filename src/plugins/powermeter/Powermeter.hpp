//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_POWERMETER)

#ifndef __PLUGIN_POWERMETER_HPP__
#define __PLUGIN_POWERMETER_HPP__

#include <vector>
#include <memory>
#include <functional>

//#include <HTTPClient.h>

//#include "AsyncJson.h"

#include "PowermeterCfg.hpp"

#include "../../config/plugin/powermeter/SettingPowermeter.h"

//#include "utils/DynamicJsonHandler.h"
#include "utils/mqttHelper.h"
//#include "../../config/SettingMqtt.h"
#include "../../publisher/mqtt/PubMqtt.hpp"

#include "../HttpClientHelper.hpp"
#include "../JsonHelper.hpp"

#if defined(PM_TYPE_TIBBER)
#include <string.h>
#include <list>

//#include "utils/DebugPrint.hpp"
#include "plugins/powermeter/lib/sml.h"

typedef struct {
    const unsigned char OBIS[6];
    void (*Fn)(double &);
    float *Arg;
} OBISHandler;
#endif /*#if defined(PM_TYPE_TIBBER)*/


//using namespace mqttHelper;
using namespace jsonHelper;

class Powermeter {
    public: /* types */
        using NewDataCb = std::function<void(void)>;
        static constexpr uint32_t DeferedDeleteTimeout = 10 * 1000; // milliseconds

      public:
        Powermeter(IApp *app, HmSystem *sys, uint32_t *timestamp, HttpClientHelper* httpHelper, NewDataCb newDataCb = nullptr);
        virtual ~Powermeter() = default;

        void setup(SettingPowermeter *cfg, const char mqttTopic[], PubMqtt *mqtt);
        void loop();

        void cleanDeferredCfgDeletes();
        uint8_t getNumberOfCfgs();
        uint8_t getNextId();
        PowermeterCfg* addCfg(std::unique_ptr<PowermeterCfg> cfg);
        bool replaceCfg(std::unique_ptr<PowermeterCfg> newCfg);
        bool removeCfg(PowermeterCfg* cfg);
        PowermeterCfg* findCfgById(uint8_t id);
        void loopThroughCfgs(std::function<bool(PowermeterCfg* cfg)> cb);

        void onMqttConnect();
        bool onMqttMessage(const char* topic, const uint8_t* payload, size_t len);

    private:

    private:
        IApp *app;
        HmSystem *sys;
        uint32_t *timestamp;

        SettingPowermeter *cfg;

        char mqttTopic[SettingMqtt::MqttMaxTopicLength];
        PubMqtt *mqtt;

        bool isInitialized;
        uint32_t previousTsp;

        HttpClientHelper* httpHelper;
        bool newData;
        NewDataCb newDataCb;

    private:
        std::vector<std::unique_ptr<PowermeterCfg>> cfgs;
        std::queue<std::pair<PowermeterCfg*, uint32_t>> deferredCfgDeletes;
        std::map<String, float> sumConsum;
        std::map<String, float> sumDeliver;

};

#endif /*__PLUGIN_POWERMETER_HPP__*/

#endif /*#if defined(PLUGIN_POWERMETER)*/