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

#include "powermeterCfg.hpp"

#include "../../config/plugin/powermeter/SettingPowermeter.h"

//#include "utils/DynamicJsonHandler.h"
//#include "utils/mqttHelper.h"
//#include "../../config/SettingMqtt.h"
#include "../../publisher/mqtt/PubMqtt.hpp"

#include "../HttpClientHelper.hpp"

//using namespace mqttHelper;

class powermeter {
    private: /* types */

    public:
        powermeter(IApp *app, HmSystem *sys, uint32_t *timestamp);
        virtual ~powermeter() = default;

        void setup(SettingPowermeter *cfg, const char mqttTopic[], PubMqtt *mqtt);
        void loop();

        uint8_t getNumberOfCfgs();
        powermeterCfg* addCfg(uint8_t id);
        bool removeCfg(powermeterCfg* cfg);
        powermeterCfg* findCfgById(uint8_t id);
        void loopThroughCfgs(std::function<bool(powermeterCfg* cfg)> cb);

        float parseJson(DynamicJsonDocument& jsonDoc, const char* jsonPath);

    private:

    private:
        IApp *app;
        HmSystem *sys;
        uint32_t *timestamp;

        SettingPowermeter *cfg;

        bool isInitialized;
        uint32_t previousTsp;

        HttpClientHelper httpHelper;

    private:
        std::vector<std::unique_ptr<powermeterCfg>> cfgs;

};

#endif /*__PLUGIN_POWERMETER_HPP__*/

#endif /*#if defined(PLUGIN_POWERMETER)*/