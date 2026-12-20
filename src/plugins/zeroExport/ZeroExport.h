//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __ZEROEXPORT_HPP__
    #define __ZEROEXPORT_HPP__

    #if defined(ENABLE_PLUGIN_ZEROEXPORT)

        #define ENABLE_PLUGIN_ZEROEXPORT_DIAGNOSTICS

        #include <vector>
        #include <memory>
        #include <functional>
        #include <charconv>
        #include <optional>
        #include <string_view>

        #include "core/Component.hpp"

        #include "plugins/zeroExport/ZeroExport_Type.h"
        #include "plugins/zeroExport/ZeroExport_Cfg.h"

        #include "utils/ConfigRegistry.hpp"
        #include "utils/mqttHelper.h"
        // #include "utils/DynamicJsonHandler.h"
        #include "config/plugins/zeroExport/SettingZeroExport.h"
        #include "plugins/powermeter/Powermeter_Type.h"
        // #include "plugins/battery/Battery.hpp"
        // #include "plugins/battery/BatteryCfg.hpp"
        #include "plugins/battery/Battery_Type.h"

        #include "config/SettingMqtt.h"
        #include "publisher/mqtt/PubMqtt.hpp"

        #include "dataManager/Subscriber/ZeroExportSubscriber.hpp"

using namespace mqttHelper;

class ZeroExport : public Component, public ConfigRegistry<ZeroExport_Cfg> {
    private: /* types */
        constexpr static uint8_t GroupWrLimitMinDiff = 2;
        constexpr static uint32_t Max_eSum           = 100000;

    public:
        ZeroExport(IApp* app, HmSystem* sys);
        virtual ~ZeroExport() = default;

        #if defined(ENABLE_MQTT)
        void setup(SettingZeroExport* cfg, const std::string mqttTopic, PubMqtt* mqtt);
        #endif /*ENABLE_MQTT*/
        void setup(SettingZeroExport* cfg);
        uint32_t loop();

        void setup_cfg(ZeroExport_Cfg& zeCfg);
        void eventAckSetLimit(Inverter* iv);
        void eventAckSetPower(Inverter* iv);
        void eventAckSetReboot(Inverter* iv);

        #if defined(ENABLE_MQTT)
        bool onMqttMessage(const std::string& topic, const std::string& payload);
        #endif /*ENABLE_MQTT*/

    private:
        void tickSecond();

        void eventInverterDataUpdate(const uint8_t index, const AhoyLib::InverterCategory category,
                                     const AhoyLib::InverterField field, const DataManagement::DataPoint point);
        void eventPowermeterDataUpdate(const uint8_t index, const Powermeter_DataField field,
                                       const DataManagement::DataPoint& point);
        #if defined(ENABLE_PLUGIN_BATTERY)
        void eventBatteryDataUpdate(const uint8_t index, const Battery_DataField field,
                                    const DataManagement::DataPoint& point);
        #endif /*ENABLE_PLUGIN_BATTERY*/

        void mqttSubscribe(String gr, String payload);
        void mqttPublish(String gr, String payload, bool retain = false);
        #if defined(ENABLE_MQTT)
        bool onMqttMessageZeroExport(const std::string& topic, const std::string& payload);
        #endif /*ENABLE_MQTT*/
        #if defined(ENABLE_MQTT)
        std::optional<uint8_t> parseTopicIndex(std::string_view token);
        #endif /*ENABLE_MQTT*/

    private:
        IApp* app;
        HmSystem* sys;

        SettingZeroExport* cfg;
        DataManagement::ZeroExportSubscriber subscriber;

        #if defined(ENABLE_MQTT)
        std::string mqttTopic;
        PubMqtt* mqtt;
        #endif /*ENABLE_MQTT*/

        bool isInitialized;

        uint32_t nextExec;
        uint8_t idTimerSecond;

        // Battery* bat;

        // DynamicJsonHandler _log;

    private:
        std::vector<std::unique_ptr<ZeroExport_Cfg>> cfgs;
};

    #endif /*ENABLE_PLUGIN_ZEROEXPORT*/

#endif /*__ZEROEXPORT_HPP__*/
