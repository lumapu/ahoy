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

//#include "utils/DynamicJsonHandler.h"
//#include "utils/mqttHelper.h"
#include "../../config/plugin/zeroExport/SettingPowermeter.h"
#include "../../config/plugin/zeroExport/SettingPowermeterCfg.h"
//#include "../../config/SettingMqtt.h"
#include "../../publisher/mqtt/PubMqtt.hpp"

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
//        void loopThroughCfgs(std::function<bool(powermeterCfg* cfg)> cb);
        void loopThroughCfgs(std::function<void(powermeterCfg* cfg)> cb);



    private:



    private:
        IApp *app;
        HmSystem *sys;
        uint32_t *timestamp;

        SettingPowermeter *cfg;

        bool isInitialized;
        uint32_t previousTsp;



    private:
        std::vector<std::unique_ptr<powermeterCfg>> cfgs;

};

#endif /*__PLUGIN_POWERMETER_HPP__*/

#endif /* #if defined(PLUGIN_POWERMETER) */