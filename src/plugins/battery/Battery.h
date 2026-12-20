//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __BATTERY_HPP__
    #define __BATTERY_HPP__

    #if defined(ENABLE_PLUGIN_BATTERY)

        #include <vector>
        #include <memory>
        #include <functional>

        #include "core/Component.hpp"

        #include "config/SettingMqtt.h"
        #include "config/plugins/battery/SettingBattery.h"

        #include "plugins/battery/Battery_Cfg.h"
        #include "plugins/JsonHelper.hpp"

        #include "utils/ConfigRegistry.hpp"
        #include "utils/HttpClient/HttpClientQueue.hpp"
        #include "utils/mqttHelper.h"

        #include "publisher/mqtt/PubMqtt.hpp"

// #include "utils/store.hpp"

using namespace mqttHelper;

class Battery : public Component, public ConfigRegistry<BatteryCfg> {
    public: /* types */
        using NewDataCb                                = std::function<void(void)>;
        static constexpr uint32_t DeferedDeleteTimeout = 10 * 1000; // milliseconds

    public:
        Battery(IApp* app, HmSystem* sys, std::shared_ptr<HttpClientQueue> httpQueue, NewDataCb newDataCb = nullptr);
        virtual ~Battery() = default;

        #if defined(ENABLE_MQTT)
        void setup(SettingBattery* setting, const std::string mqttTopic, PubMqtt* mqtt);
        #else
        void setup(SettingBattery* setting);
        #endif
        uint32_t loop();

        void onNetworkConnectionChanged(bool connected);

        #if defined(ENABLE_MQTT)
        bool onMqttMessage(const std::string& topic, const std::string& payload);
        #endif

    private:
        IApp* app;
        HmSystem* sys;

        SettingBattery* cfg;

        #if defined(ENABLE_MQTT)
        std::string mqttTopic;
        PubMqtt* mqtt;
        #endif

        bool isInitialized;

        uint32_t nextExec;

        bool newData;
        NewDataCb newDataCb;

        // DynamicJsonHandler log;

        bool networkConnected;
        //        SemaphoreHandle_t mutex;
        //        StaticSemaphore_t mutex_buffer;
};

    #endif /*ENABLE_PLUGIN_BATTERY*/

#endif /*__BATTERY_HPP__*/
