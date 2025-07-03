//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_BATTERY)

#ifndef __BATTERY__
#define __BATTERY__

#include <vector>
#include <memory>
#include <functional>

#include "../../core/Component.hpp"

#include "BatteryCfg.hpp"

//#include "utils/store.hpp"

#include "utils/mqttHelper.h"
#include "../../config/plugin/battery/SettingBattery.h"

#include "../../config/SettingMqtt.h"
#include "../../publisher/mqtt/PubMqtt.hpp"

#include "../HttpClientHelper.hpp"
#include "../JsonHelper.hpp"

using namespace mqttHelper;

class Battery : public Component {
    public: /* types */
        using NewDataCb = std::function<void(void)>;
        static constexpr uint32_t DeferedDeleteTimeout = 10 * 1000; // milliseconds

    public:
        Battery(IApp *app, HmSystem *sys, HttpClientHelper* httpHelper, NewDataCb newDataCb = nullptr);
        virtual ~Battery() = default;

        void setup(SettingBattery *cfg, const std::string mqttTopic, PubMqtt *mqtt);
        void loop();

        void cleanDeferredCfgDeletes();
        uint8_t getNumberOfCfgs();
        BatteryCfg* addCfg(uint8_t id);
        bool removeCfg(BatteryCfg* cfg);
        BatteryCfg* findCfgById(uint8_t id);
        void loopThroughCfgs(std::function<bool(BatteryCfg* cfg)> cb);

        void onMqttConnect();
        bool onMqttMessage(const std::string& topic, const std::string& payload);
        bool onMqttMessage(const char* topic, const uint8_t* payload, size_t len);

    private:
        IApp *app;
        HmSystem *sys;

        SettingBattery *cfg;

        std::string mqttTopic;
        PubMqtt *mqtt;

        bool isInitialized;

        uint32_t previousTsp;

        bool newData;
        NewDataCb newDataCb;

        DynamicJsonHandler log;

        std::vector<std::unique_ptr<BatteryCfg>> cfgs;
        std::queue<std::pair<BatteryCfg*, uint32_t>> deferredCfgDeletes;
//        SemaphoreHandle_t mutex;
//        StaticSemaphore_t mutex_buffer;
};

#endif /*__BATTERY__*/

#endif /* #if defined(PLUGIN_BATTERY) */