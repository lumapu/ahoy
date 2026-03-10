//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_ZEROEXPORT) && defined(ENABLE_MQTT)

#ifndef __ZEROEXPORT__
#define __ZEROEXPORT__

#include <vector>
#include <memory>
#include <functional>

#include <HTTPClient.h>

#include "AsyncJson.h"

#include "../../core/Component.hpp"

#include "ZeroExportGroup.hpp"

#include "../../utils/ConfigRegistry.hpp"
#include "../../utils/mqttHelper.h"
#include "utils/DynamicJsonHandler.h"
#include "../../config/plugin/zeroExport/SettingZeroExport.h"
#include "../powermeter/Powermeter.hpp"
#include "../powermeter/PowermeterCfg.hpp"
#include "../battery/Battery.hpp"
#include "../battery/BatteryCfg.hpp"

#include "../../config/SettingMqtt.h"
#include "../../publisher/mqtt/PubMqtt.hpp"

#include "../../dataManager/Subscriber/ZeroExportSubscriber.hpp"

using namespace mqttHelper;

class ZeroExport : public Component, public ConfigRegistry<ZeroExportGroup> {
    private: /* types */
        constexpr static uint8_t GroupWrLimitMinDiff = 2;
        constexpr static uint8_t MaxQueueEntries = 64;

        using PowermeterField = DataManagement::SubscriptionTopic::PowermeterField;

        struct ExportQueue {
            uint8_t group;
            uint8_t inv;
            uint8_t id;
        };

    public:
        ZeroExport(IApp *app, HmSystem *sys);
        virtual ~ZeroExport() = default;

        void setup(SettingZeroExport *cfg, Powermeter *pm, Battery *bat, const std::string mqttTopic, PubMqtt *mqtt);
        void loop();

        void tickSecond();
        void tickMidnight();

        void eventAckSetLimit(Inverter *iv);
        void eventAckSetPower(Inverter *iv);
        void eventAckSetReboot(Inverter *iv);

        bool onMqttMessage(const std::string& topic, const std::string& payload);
        bool onMqttMessage(const char* topic, const uint8_t* payload, size_t len);

        DynamicJsonHandler* getLog();

    private:
        void eventNewDataAvailable(uint8_t index, DataManagement::DataPoint point);
        void eventPowermeterUpdate(const uint8_t index, const DataManagement::SubscriptionTopic::PowermeterField field, const DataManagement::DataPoint& point);

        bool putQueue(ExportQueue item);
        bool getQueue(ExportQueue *value);
        uint8_t getQueueItems();

        void mqttSubscribe(String gr, String payload);
        void mqttPublish(String gr, String payload, bool retain = false);
        //bool onMqttMessageBattery(const char* topic, const uint8_t* payload, size_t len);
        bool onMqttMessageZeroExport(const std::string& topic, const std::string& payload);
        bool onMqttMessageZeroExport(const std::string& topic, const std::string& payload, size_t len);

        void sendLog();
        void clearLog();

    private:
        IApp *app;
        HmSystem *sys;

        SettingZeroExport *cfg;
        DataManagement::ZeroExportSubscriber subscriber;

        std::string mqttTopic;
        PubMqtt *mqtt;

        bool isInitialized;

        uint32_t lastRun;

        ExportQueue queue[MaxQueueEntries];
        uint8_t queueIdxWrite;
        uint8_t queueIdxRead;

        Powermeter* pm;
        Battery* bat;

        DynamicJsonHandler _log;

    private:
        std::vector<std::unique_ptr<ZeroExportGroup>> groups;
        SemaphoreHandle_t mutex;
        StaticSemaphore_t mutex_buffer;

};

#endif /*__ZEROEXPORT__*/

#endif /* #if defined(ENABLE_PLUGIN_ZEROEXPORT) */
