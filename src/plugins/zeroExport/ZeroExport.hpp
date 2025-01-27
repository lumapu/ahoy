//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_ZEROEXPORT)

#ifndef __ZEROEXPORT__
#define __ZEROEXPORT__

#include <HTTPClient.h>
#include <string.h>

#include "AsyncJson.h"
#include "powermeter.h"
#include "utils/DynamicJsonHandler.h"
#include "utils/mqttHelper.h"
#include "../../config/plugin/zeroExport/SettingZeroExport.h"
#include "../../config/SettingMqtt.h"
#include "../../publisher/PubMqtt.h"

using namespace mqttHelper;

class ZeroExport {
    private: /* types */
        constexpr static uint8_t GroupWrLimitMinDiff = 2;
        constexpr static uint8_t MaxQueueEntries = 64;

        typedef struct {
            uint8_t group;
            uint8_t inv;
            uint8_t id;
        } zeroExportQueue_t;

    public:
        ZeroExport(IApp *app, HmSystem *sys, uint32_t *timestamp);
        virtual ~ZeroExport() = default;

        void setup(SettingZeroExport *cfg, const char mqttTopic[], PubMqtt *mqtt);
        void loop();

        void tickSecond();
        void tickMidnight();

        void eventAckSetLimit(Inverter *iv);
        void eventAckSetPower(Inverter *iv);
        void eventAckSetReboot(Inverter *iv);
        void eventNewDataAvailable(Inverter *iv);

        void onMqttConnect();
        bool onMqttMessage(const char* topic, const uint8_t* payload, size_t len);

    private:
        bool putQueue(zeroExportQueue_t item);
        bool getQueue(zeroExportQueue_t *value);

        void mqttSubscribe(String gr, String payload);
        void mqttPublish(String gr, String payload, bool retain = false);
        bool onMqttMessageBattery(const char* topic, const uint8_t* payload, size_t len);
        bool onMqttMessageZeroExport(const char* topic, const uint8_t* payload, size_t len);

        void sendLog();
        void clearLog();

    private:
        IApp *app;
        HmSystem *sys;
        uint32_t *timestamp;
        SettingZeroExport *cfg;

        bool isInitialized;


        static const size_t max_size = 5000;

        char mqttTopic[SettingMqtt::MqttMaxTopicLength];


        zeroExportQueue_t mQueue[MaxQueueEntries];
        uint8_t mQueueIdxWrite = 0;
        uint8_t mQueueIdxRead = 0;

        unsigned long mLastRun = 0;

        powermeterx mPowermeter;

        PubMqtt *mMqtt = nullptr;
        bool mIsSubscribed = false;

        DynamicJsonHandler _log;
};

#endif /*__ZEROEXPORT__*/

#endif /* #if defined(PLUGIN_ZEROEXPORT) */
