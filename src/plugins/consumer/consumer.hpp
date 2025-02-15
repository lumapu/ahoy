//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_CONSUMER)

#ifndef __PLUGIN_CONSUMER_HPP__
#define __PLUGIN_CONSUMER_HPP__

#include <vector>
#include <memory>
#include <functional>

#include "consumerCfg.hpp"

#include "../../config/plugin/zeroExport/SettingConsumer.h"
#include "../../config/plugin/zeroExport/SettingConsumerCfg.h"

#include "../../publisher/mqtt/PubMqtt.hpp"

class consumer {
    private: /* types */

    public:
        consumer(IApp *app, HmSystem *sys, uint32_t *timestamp);
        virtual ~consumer() = default;

        void setup(SettingConsumer *cfg, const char mqttTopic[], PubMqtt *mqtt);
        void loop();

        uint8_t getNumberOfCfgs();
        consumerCfg* addCfg(uint8_t id);
        bool removeCfg(consumerCfg* cfg);
        consumerCfg* findCfgById(uint8_t id);
//        void loopThroughCfgs(std::function<bool(consumerCfg* cfg)> cb);
        void loopThroughCfgs(std::function<void(consumerCfg* cfg)> cb);

    private:



    private:
        IApp *app;
        HmSystem *sys;
        uint32_t *timestamp;

        SettingConsumer *cfg;

        bool isInitialized;
        uint32_t previousTsp;



    private:
        std::vector<std::unique_ptr<consumerCfg>> cfgs;
};

#endif /*__PLUGIN_CONSUMER_HPP__*/

#endif /*#if defined(PLUGIN_CONSUMER)*/