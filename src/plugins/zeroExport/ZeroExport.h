//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __ZEROEXPORT_HPP__
#define __ZEROEXPORT_HPP__

#if defined(ENABLE_PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)

#include <vector>
#include <memory>
#include <functional>

#include "core/Component.hpp"

#include "plugins/zeroExport/ZeroExport_Type.h"
#include "plugins/zeroExport/ZeroExport_Cfg.h"

#include "utils/ConfigRegistry.hpp"
#include "utils/mqttHelper.h"
#include "utils/DynamicJsonHandler.h"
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

    public:
        ZeroExport(IApp *app, HmSystem *sys);
        virtual ~ZeroExport() = default;

        void setup(SettingZeroExport *cfg, Powermeter *pm, Battery *bat, const std::string mqttTopic, PubMqtt *mqtt);
        uint32_t loop();

        void tickMidnight();

        void eventAckSetLimit(Inverter *iv);
        void eventAckSetPower(Inverter *iv);
        void eventAckSetReboot(Inverter *iv);

        bool onMqttMessage(const std::string& topic, const std::string& payload);

    private:
        void tickSecond();

        void eventInverterDataUpdate(const uint8_t index, const AhoyLib::InverterField field, const DataManagement::DataPoint point);
        void eventPowermeterDataUpdate(const uint8_t index, const Powermeter_DataField field, const DataManagement::DataPoint& point);
        void eventBatteryDataUpdate(const uint8_t index, const Battery_DataField field, const DataManagement::DataPoint& point);

        void mqttSubscribe(String gr, String payload);
        void mqttPublish(String gr, String payload, bool retain = false);
        bool onMqttMessageZeroExport(const std::string& topic, const std::string& payload);

    private:
        IApp *app;
        HmSystem *sys;

        SettingZeroExport *cfg;
        DataManagement::ZeroExportSubscriber subscriber;

        std::string mqttTopic;
        PubMqtt *mqtt;

        bool isInitialized;
        uint32_t lastRun;
        uint8_t idTimerSecond;

        // Battery* bat;

        DynamicJsonHandler _log;

    private:
        std::vector<std::unique_ptr<ZeroExport_Cfg>> groups;

};

#endif /*ENABLE_PLUGIN_ZEROEXPORT*/

#endif /*__ZEROEXPORT_HPP__*/
