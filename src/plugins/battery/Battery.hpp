//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_BATTERY)

#ifndef __BATTERY__
#define __BATTERY__

#include <vector>
#include <memory>
#include <functional>

#include "../../core/Component.hpp"

#include "BatteryCfg.hpp"
#include "../../utils/ConfigRegistry.hpp"
#include "../../utils/HttpClient/HttpClientQueue.hpp"
#include "../../utils/mqttHelper.h"

//#include "utils/store.hpp"

#include "../../config/plugin/battery/SettingBattery.h"

#include "../../config/SettingMqtt.h"
#include "../../publisher/mqtt/PubMqtt.hpp"

#include "../JsonHelper.hpp"

using namespace mqttHelper;

class Battery : public Component, public ConfigRegistry<BatteryCfg> {
    public: /* types */
        using NewDataCb = std::function<void(void)>;
        static constexpr uint32_t DeferedDeleteTimeout = 10 * 1000; // milliseconds

    public:
        Battery(IApp *app, HmSystem *sys, HttpClientQueue* httpQueue, NewDataCb newDataCb = nullptr);
        virtual ~Battery() = default;

        #if defined(ENABLE_MQTT)
            void setup(SettingBattery *cfg, const std::string mqttTopic, PubMqtt *mqtt);
        #else
            void setup(SettingBattery *cfg);
        #endif
        void loop();

        void onNetworkConnectionChanged(bool connected);

        #if defined(ENABLE_MQTT)
            bool onMqttMessage(const std::string& topic, const std::string& payload);
        #endif

    private:
        IApp *app;
        HmSystem *sys;

        SettingBattery *cfg;

        #if defined(ENABLE_MQTT)
            std::string mqttTopic;
            PubMqtt *mqtt;
        #endif

        bool isInitialized;

        uint32_t previousTsp;

        bool newData;
        NewDataCb newDataCb;

        DynamicJsonHandler log;

        bool networkConnected;
//        SemaphoreHandle_t mutex;
//        StaticSemaphore_t mutex_buffer;
};

#endif /*__BATTERY__*/

#endif /* #if defined(ENABLE_PLUGIN_BATTERY) */