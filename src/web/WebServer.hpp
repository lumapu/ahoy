//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __WEBSERVER_HPP__
    #define __WEBSERVER_HPP__

    #include <vector>
    #include <algorithm>
    #include <ESPAsyncWebServer.h>

    #include <Update.h>
    #include "web/WebSerial.hpp"
    #include "core/Component.hpp"
    #include "appInterface.h"
    #include "utils/DebugPrint.hpp"
    #include "utils/helper.h"
    #include "config/Settings.h"
    #include "hm/HmSystem.hpp"
    #if defined(ENABLE_IV_FIRMWARE_UPDATE)
        #include "hm/FirmwareUpdate/HmFirmwareUpdateService.hpp"
        #include <esp_ota_ops.h>
        #include <esp_partition.h>
    #endif
    #include "utils/HttpClient/HttpClientQueue.hpp"
    #if defined(ENABLE_PLUGIN_HISTORY)
        #include "plugins/history/History.h"
    #endif /*ENABLE_PLUGIN_HISTORY*/

    #include "dataManager/Subscriber/WebSubscriber.hpp"
    #include "dataManager/Subscriber/DashboardSubscriber.hpp"

const char* const pinArgNames[] = {"pinCs",
                                   "pinCe",
                                   "pinIrq",
                                   "pinSclk",
                                   "pinMosi",
                                   "pinMiso",
                                   "pinLed0",
                                   "pinLed1",
                                   "pinLed2",
                                   "pinLedHighActive",
                                   "pinLedLum",
                                   "pinCmtSclk",
                                   "pinSdio",
                                   "pinCsb",
                                   "pinFcsb",
                                   "pinGpio3"
    #if defined(ETHERNET)
                                   ,
                                   "ethCs",
                                   "ethSclk",
                                   "ethMiso",
                                   "ethMosi",
                                   "ethIrq",
                                   "ethRst"
    #endif
};

class WebServer : public Component {
    private: /* types */
        enum class WebsocketType {
            Console,
            Update,
            Live,
            Dashboard,
            History,
            ZeroExport,
            Powermeter,
            Consumer,
            Battery,
            Forecast,
            Cashflow
        };

    public:
        WebServer(IApp* app, HmSystem* sys, std::shared_ptr<HttpClientQueue> httpQueue);

        void setup(Settings::Config* config
    #if defined(ENABLE_PLUGIN_ZEROEXPORT)
                   ,
                   ZeroExport* ze
    #endif
    #if defined(ENABLE_PLUGIN_POWERMETER)
                   ,
                   Powermeter* pm
    #endif
    #if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
                   ,
                   Consumer* con
    #endif
    #if defined(ENABLE_PLUGIN_BATTERY)
                   ,
                   Battery* bat
    #endif
    #if defined(ENABLE_PLUGIN_FORECAST)
                   ,
                   Forecast* fc
    #endif
    #if defined(ENABLE_PLUGIN_CASHFLOW)
                   ,
                   Cashflow* cf
    #endif
        );

        uint32_t loop();
        void lastWill();

        void debugLogCallback(const DebugPrint::Level& level, const uint64_t& timestamp,
                              const DebugPrint::Function& function, const char* msg);
        void setNetworkState(bool connected);

        AsyncWebServer* getWebSrvPtr(void);

    #if defined(ENABLE_PLUGIN_ZEROEXPORT)
        void payloadEventZeroExport();
    #endif

    #if defined(ENABLE_PLUGIN_POWERMETER)
        void payloadEventPowermeter();
    #endif

    #if defined(ENABLE_PLUGIN_CONSUMER)
        void payloadEventConsumer();
    #endif

    #if defined(ENABLE_PLUGIN_BATTERY)
        void payloadEventBattery();
    #endif

    #if defined(ENABLE_PLUGIN_FORECAST)
        void payloadEventForecast();
    #endif

    #if defined(ENABLE_PLUGIN_CASHFLOW)
        void payloadEventCashflow();
    #endif

    #if defined(ENABLE_PLUGIN_HISTORY)
        void historyEvent(HistoryData::StorageType type);
    #endif

        void doUpdateBody(String filename, size_t index, uint8_t* data, size_t len, bool final);
        void doUploadBody(String filename, size_t index, uint8_t* data, size_t len, bool final);

    private:
        bool checkProtection(AsyncWebServerRequest* request);

        void getPage(AsyncWebServerRequest* request, uint16_t mask, const uint8_t* zippedHtml, uint32_t len);

        void onUpdate(AsyncWebServerRequest* request);
    #if defined(ENABLE_IV_FIRMWARE_UPDATE)
        void onInverterFirmwareStatus(AsyncWebServerRequest* request);
        void doInverterFirmwareUpload(AsyncWebServerRequest* request);
        void doInverterFirmwareUploadBody(AsyncWebServerRequest* request, String filename, size_t index, uint8_t* data,
                                          size_t len, bool final);
        void doInverterFirmwarePreflight(AsyncWebServerRequest* request);
        void doInverterFirmwareStart(AsyncWebServerRequest* request);
        void doInverterFirmwareAbort(AsyncWebServerRequest* request);
        void doInverterFirmwareClearRecovery(AsyncWebServerRequest* request);
        bool beginInverterFirmwareUpload(size_t expectedSize);
        void resetInverterFirmwareUpload();
    #endif
        void doUpdate(AsyncWebServerRequest* request);
        void doUpload(AsyncWebServerRequest* request);
        void onIndex(AsyncWebServerRequest* request, bool checkAp = true);
        void onLogin(AsyncWebServerRequest* request);
        void onLogout(AsyncWebServerRequest* request);
        void onColor(AsyncWebServerRequest* request);
        void onCss(AsyncWebServerRequest* request);
        void onApiJs(AsyncWebServerRequest* request);
        void onGridInfoJson(AsyncWebServerRequest* request);
        void onGridProfileStatus(AsyncWebServerRequest* request);
        void doGridProfileStart(AsyncWebServerRequest* request);
        void onZonesJson(AsyncWebServerRequest* request);
        void onFavicon(AsyncWebServerRequest* request);
        void showNotFound(AsyncWebServerRequest* request);
        void onReboot(AsyncWebServerRequest* request);
        void showHtml(AsyncWebServerRequest* request);
        void onSetup(AsyncWebServerRequest* request);
        void onWizard(AsyncWebServerRequest* request);
        void onLive(AsyncWebServerRequest* request);

    #if defined(ENABLE_PLUGIN_HISTORY)
        void onHistory(AsyncWebServerRequest* request);
    #endif

    #if defined(ENABLE_PLUGIN_ZEROEXPORT)
        void onZeroExport(AsyncWebServerRequest* request);
    #endif

    #if defined(ENABLE_PLUGIN_POWERMETER)
        void onPowermeter(AsyncWebServerRequest* request);
    #endif

    #if defined(ENABLE_PLUGIN_CONSUMER)
        void onConsumer(AsyncWebServerRequest* request);
    #endif

    #if defined(ENABLE_PLUGIN_BATTERY)
        void onBattery(AsyncWebServerRequest* request);
    #endif

    #if defined(ENABLE_PLUGIN_FORECAST)
        void onForecast(AsyncWebServerRequest* request);
    #endif

    #if defined(ENABLE_PLUGIN_CASHFLOW)
        void onCashflow(AsyncWebServerRequest* request);
    #endif

        void onAbout(AsyncWebServerRequest* request);
        void onDebug(AsyncWebServerRequest* request);
        void onSerial(AsyncWebServerRequest* request);
        void onSystem(AsyncWebServerRequest* request);

        AsyncWebServerResponse* beginResponse(AsyncWebServerRequest* request, int code, const String& contentType,
                                              const uint8_t* content, size_t len,
                                              AwsTemplateProcessor callback = nullptr);

        void onInverterUpdate(std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data);
        void onDashboardUpdate(std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data);

    #ifdef ENABLE_PROMETHEUS_EP
        // Note
        // Prometheus exposition format is defined here:
        // https://github.com/prometheus/docs/blob/main/content/docs/instrumenting/exposition_formats.md NOTE: Grouping
        // for fields with channels and totals is currently not working
        // TODO: Handle grouping and sorting for independant from channel number
        // NOTE: Check packetsize for MAX_NUM_INVERTERS. Successfully Tested with 4 Inverters (each with 4 channels)
        const char* metricConstPrefix         = "ahoy_solar_";
        const char* metricConstInverterFormat = " {inverter=\"%s\"} %d\n";
        typedef enum {
            metricsStateInverterInfo           = 0,
            metricsStateInverterEnabled        = 1,
            metricsStateInverterAvailable      = 2,
            metricsStateInverterProducing      = 3,
            metricsStateInverterPowerLimitRead = 4,
            metricsStateInverterPowerLimitAck  = 5,
            metricsStateInverterMaxPower       = 6,
            metricsStateInverterRxSuccess      = 7,
            metricsStateInverterRxFail         = 8,
            metricsStateInverterRxFailAnswer   = 9,
            metricsStateInverterFrameCnt       = 10,
            metricsStateInverterTxCnt          = 11,
            metricsStateInverterRetransmits    = 12,
            metricsStateInverterIvRxCnt        = 13,
            metricsStateInverterIvTxCnt        = 14,
            metricsStateInverterDtuRxCnt       = 15,
            metricsStateInverterDtuTxCnt       = 16,
            metricStateRealtimeFieldId         = metricsStateInverterDtuTxCnt +
                1, // ensure that this state follows the last per_inverter state
            metricStateRealtimeInverterId,
            metricsStateAlarmData,
            metricsStateStart,
            metricsStateEnd
        } MetricStep_t;
        MetricStep_t metricsStep = metricsStateInverterInfo;
        typedef struct {
                const char* topic;
                const char* type;
                const char* format;
                const std::function<uint64_t(Inverter<>* iv)> valueFunc;
        } InverterMetric_t;
        InverterMetric_t inverterMetrics[17] = {
            {"info", "gauge", " {name=\"%s\",serial=\"%12llx\"} 1\n",
             [](Inverter<>* iv) -> uint64_t { return iv->config->serial.u64; }},
            {"is_enabled", "gauge", metricConstInverterFormat,
             [](Inverter<>* iv) -> uint64_t { return iv->config->enabled; }},
            {"is_available", "gauge", metricConstInverterFormat,
             [](Inverter<>* iv) -> uint64_t { return iv->isAvailable(); }},
            {"is_producing", "gauge", metricConstInverterFormat,
             [](Inverter<>* iv) -> uint64_t { return iv->isProducing(); }},
            {"power_limit_read", "gauge", metricConstInverterFormat,
             [](Inverter<>* iv) -> uint64_t { return iv->actPowerLimit; }},
            {"power_limit_ack", "gauge", metricConstInverterFormat,
             [](Inverter<>* iv) -> uint64_t { return (iv->powerLimitAck) ? 1 : 0; }},
            {"max_power", "gauge", metricConstInverterFormat,
             [](Inverter<>* iv) -> uint64_t { return iv->getMaxPower(); }},
            {"radio_rx_success", "counter", metricConstInverterFormat,
             [](Inverter<>* iv) -> uint64_t { return iv->radioStatistics.rxSuccess; }},
            {"radio_rx_fail", "counter", metricConstInverterFormat,
             [](Inverter<>* iv) -> uint64_t { return iv->radioStatistics.rxFail; }},
            {"radio_rx_fail_answer", "counter", metricConstInverterFormat,
             [](Inverter<>* iv) -> uint64_t { return iv->radioStatistics.rxFailNoAnswer; }},
            {"radio_frame_cnt", "counter", metricConstInverterFormat,
             [](Inverter<>* iv) -> uint64_t { return iv->radioStatistics.frmCnt; }},
            {"radio_tx_cnt", "counter", metricConstInverterFormat,
             [](Inverter<>* iv) -> uint64_t { return iv->radioStatistics.txCnt; }},
            {"radio_retransmits", "counter", metricConstInverterFormat,
             [](Inverter<>* iv) -> uint64_t { return iv->radioStatistics.retransmits; }},
            {"radio_iv_loss_cnt", "counter", metricConstInverterFormat,
             [](Inverter<>* iv) -> uint64_t { return iv->radioStatistics.ivLoss; }},
            {"radio_iv_sent_cnt", "counter", metricConstInverterFormat,
             [](Inverter<>* iv) -> uint64_t { return iv->radioStatistics.ivSent; }},
            {"radio_dtu_loss_cnt", "counter", metricConstInverterFormat,
             [](Inverter<>* iv) -> uint64_t { return iv->radioStatistics.dtuLoss; }},
            { "radio_dtu_sent_cnt",
              "counter",
              metricConstInverterFormat,
              [](Inverter<>* iv) -> uint64_t { return iv->radioStatistics.dtuSent; } }};

        void showMetrics(AsyncWebServerRequest* request) {
            DPRINTLN(DBG_VERBOSE, F("web::showMetrics"));
            metricsStep                      = metricsStateStart;
            AsyncWebServerResponse* response = request->beginChunkedResponse(
                F("text/plain"), [this](uint8_t* buffer, size_t maxLen, size_t filledLength) -> size_t {
                    Inverter<>* iv;
                    record_t<>* rec;
                    String promUnit, promType;
                    String metrics;
                    char type[60], topic[100], val[25];
                    size_t len = 0;
                    int alarmChannelId;

                    // Perform grouping on metrics according to format specification
                    // Each step must return at least one character. Otherwise the processing of AsyncWebServerResponse
                    // stops. So several "Info:" blocks are used to keep the transmission going
                    switch (metricsStep) {
                        case metricsStateStart: // System Info  : fit to one packet
                            snprintf(type, sizeof(type), "# TYPE %sinfo gauge\n", metricConstPrefix);
                            snprintf(topic, sizeof(topic), "%sinfo{version=\"%s\",image=\"\",devicename=\"%s\"} 1\n",
                                     metricConstPrefix, mApp->getVersion(), mConfig->sys.deviceName);
                            metrics = String(type) + String(topic);

                            snprintf(type, sizeof(type), "# TYPE %sfreeheap gauge\n", metricConstPrefix);
                            snprintf(topic, sizeof(topic), "%sfreeheap{devicename=\"%s\"} %u\n", metricConstPrefix,
                                     mConfig->sys.deviceName, ESP.getFreeHeap());
                            metrics += String(type) + String(topic);

                            snprintf(type, sizeof(type), "# TYPE %suptime counter\n", metricConstPrefix);
                            snprintf(topic, sizeof(topic), "%suptime{devicename=\"%s\"} %u\n", metricConstPrefix,
                                     mConfig->sys.deviceName, mApp->getUptime());
                            metrics += String(type) + String(topic);

                            snprintf(type, sizeof(type), "# TYPE %swifi_rssi_db gauge\n", metricConstPrefix);
                            snprintf(topic, sizeof(topic), "%swifi_rssi_db{devicename=\"%s\"} %d\n", metricConstPrefix,
                                     mConfig->sys.deviceName, WiFi.RSSI());
                            metrics += String(type) + String(topic);

                            len = snprintf(reinterpret_cast<char*>(buffer), maxLen, "%s", metrics.c_str());
                            // Next is Inverter information
                            metricsStep = metricsStateInverterInfo;
                            break;

                        // Information about all inverters configured : each metric for all inverters must fit to one
                        // network packet
                        case metricsStateInverterInfo:
                        case metricsStateInverterEnabled:
                        case metricsStateInverterAvailable:
                        case metricsStateInverterProducing:
                        case metricsStateInverterPowerLimitRead:
                        case metricsStateInverterPowerLimitAck:
                        case metricsStateInverterMaxPower:
                        case metricsStateInverterRxSuccess:
                        case metricsStateInverterRxFail:
                        case metricsStateInverterRxFailAnswer:
                        case metricsStateInverterFrameCnt:
                        case metricsStateInverterTxCnt:
                        case metricsStateInverterRetransmits:
                        case metricsStateInverterIvRxCnt:
                        case metricsStateInverterIvTxCnt:
                        case metricsStateInverterDtuRxCnt:
                        case metricsStateInverterDtuTxCnt:
                            metrics = "# TYPE ahoy_solar_inverter_" + String(inverterMetrics[metricsStep].topic) + " " +
                                      String(inverterMetrics[metricsStep].type) + "\n";
                            metrics +=
                                inverterMetric(topic, sizeof(topic),
                                               (String("ahoy_solar_inverter_") + inverterMetrics[metricsStep].topic +
                                                inverterMetrics[metricsStep].format)
                                                   .c_str(),
                                               inverterMetrics[metricsStep].valueFunc);
                            len = snprintf(reinterpret_cast<char*>(buffer), maxLen, "%s", metrics.c_str());
                            // ugly hack to increment the enum
                            metricsStep = static_cast<MetricStep_t>(static_cast<int>(metricsStep) + 1);
                            // Prepare  Realtime Field loop, which may be startet next
                            metricsFieldId = FLD_UDC;
                            break;

                        case metricStateRealtimeFieldId: // Iterate over all defined fields
                            if (metricsFieldId < FLD_LAST_ALARM_CODE) {
                                metrics        = "# Info: processing realtime field #" + String(metricsFieldId) + "\n";
                                metricDeclared = false;
                                metricTotalDeclard = false;

                                metricsInverterId = 0;
                                metricsStep       = metricStateRealtimeInverterId;
                            } else {
                                metrics     = "# Info: all realtime fields processed\n";
                                metricsStep = metricsStateAlarmData;
                            }
                            len = snprintf(reinterpret_cast<char*>(buffer), maxLen, "%s", metrics.c_str());
                            break;

                        case metricStateRealtimeInverterId: // Iterate over all inverters for this field
                            metrics = "";
                            if (metricsInverterId < mSys->getNumInverters()) {
                                // process all channels of this inverter
                                iv = mSys->getInverterByPos(metricsInverterId);
                                if (NULL != iv) {
                                    rec = iv->getRecordStruct(RealTimeRunData_Debug);
                                    for (int metricsChannelId = 0; metricsChannelId < rec->length; metricsChannelId++) {
                                        uint8_t channel = rec->assign[metricsChannelId].ch;

                                        // Try inverter channel (channel 0) or any channel with maxPwr > 0
                                        if (0 == channel || 0 != iv->config->chMaxPwr[channel - 1]) {
                                            if (metricsFieldId == iv->getByteAssign(metricsChannelId, rec)->fieldId) {
                                                // This is the correct field to report
                                                std::tie(promUnit, promType) =
                                                    convertToPromUnits(iv->getUnit(metricsChannelId, rec));
                                                // Declare metric only once
                                                if (channel != 0 && !metricDeclared) {
                                                    snprintf(type, sizeof(type), "# TYPE %s%s%s %s\n",
                                                             metricConstPrefix, iv->getFieldName(metricsChannelId, rec),
                                                             promUnit.c_str(), promType.c_str());
                                                    metrics += type;
                                                    metricDeclared = true;
                                                }
                                                // report value
                                                if (0 == channel) {
                                                    // Report a _total value if also channel values were reported.
                                                    // Otherwise report without _total
                                                    char total[7] = {0};
                                                    if (metricDeclared) {
                                                        // A declaration and value for channels have been delivered. So
                                                        // declare and deliver a _total metric
                                                        snprintf(total, sizeof(total), "_total");
                                                    }
                                                    if (!metricTotalDeclard) {
                                                        snprintf(type, sizeof(type), "# TYPE %s%s%s%s %s\n",
                                                                 metricConstPrefix,
                                                                 iv->getFieldName(metricsChannelId, rec),
                                                                 promUnit.c_str(), total, promType.c_str());
                                                        metrics += type;
                                                        metricTotalDeclard = true;
                                                    }
                                                    snprintf(topic, sizeof(topic), "%s%s%s%s{inverter=\"%s\"}",
                                                             metricConstPrefix, iv->getFieldName(metricsChannelId, rec),
                                                             promUnit.c_str(), total, iv->config->name);
                                                } else {
                                                    // Report (non zero) channel value
                                                    // Use a fallback channel name (ch0, ch1, ...)if non is given by
                                                    // user
                                                    char chName[MAX_NAME_LENGTH];
                                                    if (iv->config->chName[channel - 1][0] != 0) {
                                                        strncpy(chName, iv->config->chName[channel - 1],
                                                                sizeof(chName));
                                                    } else {
                                                        snprintf(chName, sizeof(chName), "ch%1d", channel);
                                                    }
                                                    snprintf(topic, sizeof(topic),
                                                             "%s%s%s{inverter=\"%s\",channel=\"%s\"}",
                                                             metricConstPrefix, iv->getFieldName(metricsChannelId, rec),
                                                             promUnit.c_str(), iv->config->name, chName);
                                                }
                                                snprintf(val, sizeof(val), " %.3f\n",
                                                         iv->getValue(metricsChannelId, rec));
                                                metrics += topic;
                                                metrics += val;
                                            }
                                        }
                                    }
                                    if (metrics.length() < 1) {
                                        metrics = "# Info: Field #" + String(metricsFieldId) + " (" +
                                                  fields[metricsFieldId] + ") not available for inverter #" +
                                                  String(metricsInverterId) + ". Skipping remaining inverters\n";
                                        metricsFieldId++; // Process next field Id
                                        metricsStep = metricStateRealtimeFieldId;
                                    }
                                } else {
                                    metrics = "# Info: No data for field #" + String(metricsFieldId) + " (" +
                                              fields[metricsFieldId] + ") of inverter #" + String(metricsInverterId) +
                                              ". Skipping remaining inverters\n";
                                    metricsFieldId++; // Process next field Id
                                    metricsStep = metricStateRealtimeFieldId;
                                }
                                // Stay in this state and try next inverter
                                metricsInverterId++;
                            } else {
                                metrics =
                                    "# Info: All inverters for field #" + String(metricsFieldId) + " processed.\n";
                                metricsFieldId++; // Process next field Id
                                metricsStep = metricStateRealtimeFieldId;
                            }
                            len = snprintf(reinterpret_cast<char*>(buffer), maxLen, "%s", metrics.c_str());
                            break;

                        case metricsStateAlarmData: // Alarm Info loop : fit to one packet
                            // Perform grouping on metrics according to Prometheus exposition format specification
                            snprintf(type, sizeof(type), "# TYPE %s%s gauge\n", metricConstPrefix,
                                     fields[FLD_LAST_ALARM_CODE]);
                            metrics = type;

                            for (metricsInverterId = 0; metricsInverterId < mSys->getNumInverters();
                                 metricsInverterId++) {
                                iv = mSys->getInverterByPos(metricsInverterId);
                                if (NULL != iv) {
                                    rec = iv->getRecordStruct(AlarmData);
                                    // simple hack : there is only one channel with alarm data
                                    // TODO: find the right one channel with the alarm id
                                    alarmChannelId = 0;
                                    if (alarmChannelId < rec->length) {
                                        std::tie(promUnit, promType) =
                                            convertToPromUnits(iv->getUnit(alarmChannelId, rec));
                                        snprintf(topic, sizeof(topic), "%s%s%s{inverter=\"%s\"}", metricConstPrefix,
                                                 iv->getFieldName(alarmChannelId, rec), promUnit.c_str(),
                                                 iv->config->name);
                                        snprintf(val, sizeof(val), " %.3f\n", iv->getValue(alarmChannelId, rec));
                                        metrics += topic;
                                        metrics += val;
                                    }
                                }
                            }
                            len         = snprintf(reinterpret_cast<char*>(buffer), maxLen, "%s", metrics.c_str());
                            metricsStep = metricsStateEnd;
                            break;

                        default: // end of transmission
                            DBGPRINT("E: Prometheus: Bad metricsStep=");
                            DBGPRINTLN(String(metricsStep));
                        case metricsStateEnd:
                            len = 0;
                            break;
                    } // switch
                    return len;
                });
            request->send(response);
        }

        // Traverse all inverters and collect the metric via valueFunc
        String inverterMetric(char* buffer, size_t len, const char* format,
                              std::function<uint64_t(Inverter<>* iv)> valueFunc) {
            String metric = "";
            for (int id = 0; id < mSys->getNumInverters(); id++) {
                Inverter<>* iv = mSys->getInverterByPos(id);
                if (NULL != iv) {
                    snprintf(buffer, len, format, iv->config->name, valueFunc(iv));
                    metric += String(buffer);
                }
            }
            return metric;
        }

        std::pair<String, String> convertToPromUnits(String shortUnit) {
            if (shortUnit == "A")
                return {"_ampere", "gauge"};
            if (shortUnit == "V")
                return {"_volt", "gauge"};
            if (shortUnit == "%")
                return {"_ratio", "gauge"};
            if (shortUnit == "W")
                return {"_watt", "gauge"};
            if (shortUnit == "Wh")
                return {"_wattHours", "counter"};
            if (shortUnit == "kWh")
                return {"_kilowattHours", "counter"};
            if (shortUnit == "°C")
                return {"_celsius", "gauge"};
            if (shortUnit == "var")
                return {"_var", "gauge"};
            if (shortUnit == "Hz")
                return {"_hertz", "gauge"};
            return {"", "gauge"};
        }

    private:
        int metricsInverterId  = 0;
        uint8_t metricsFieldId = 0;
        bool metricDeclared = false, metricTotalDeclard = false;
    #endif

    private:
        IApp* mApp;
        HmSystem* mSys;
        std::shared_ptr<HttpClientQueue> httpQueue;
        AsyncWebServer mWeb;
        AsyncWebSocket ws;
        std::vector<std::pair<WebsocketType, uint32_t>> webSocket;

        bool networkConnected;
    #if defined(FEATURE_WEBSERIAL)
        WebSerial webSerial;
    #endif

        bool mUploadFail;
        File mUploadFp;
        size_t otaDiff;

    #if defined(ENABLE_IV_FIRMWARE_UPDATE)
        AhoyLib::HmFirmware::Service mInverterFirmwareService;
        const esp_partition_t* mInverterFirmwareUploadPartition;
        uint8_t* mInverterFirmwareUploadPsram;
        esp_ota_handle_t mInverterFirmwareUploadHandle;
        bool mInverterFirmwareUploadHandleActive;
        bool mInverterFirmwareUploadStarted;
        size_t mInverterFirmwareUploadCapacity;
        bool mInverterFirmwareUploadFail;
        String mInverterFirmwareUploadError;
        size_t mInverterFirmwareUploadBytes;
        String mInverterFirmwareUploadName;
    #endif

        DataManagement::WebSubscriber liveSubscriber;
        DataManagement::DashboardSubscriber dashboardSubscriber;

    #if defined(ENABLE_PLUGIN_ZEROEXPORT)
        ZeroExport* ze;
    #endif
    #if defined(ENABLE_PLUGIN_POWERMETER)
        Powermeter* pm;
    #endif
    #if defined(ENABLE_PLUGIN_CONSUMER) && defined(ENABLE_MQTT)
        Consumer* con;
    #endif
    #if defined(ENABLE_PLUGIN_BATTERY)
        Battery* bat;
    #endif
    #if defined(ENABLE_PLUGIN_FORECAST)
        Forecast* fc;
    #endif
    #if defined(ENABLE_PLUGIN_CASHFLOW)
        Cashflow* cf;
    #endif

        Settings::Config* mConfig = nullptr;

        JsonDocument wsJson;
        uint32_t wsLastCleanup;
    #if defined(ESP32)
        SemaphoreHandle_t wsMutex;
        StaticSemaphore_t wsMutexBuffer;
    #else
        bool wsMutex;
    #endif

    private:
        /*constexpr static uint8_t acList[] = {FLD_UAC, FLD_IAC, FLD_PAC, FLD_F, FLD_PF, FLD_T, FLD_YT,
            FLD_YD, FLD_PDC, FLD_EFF, FLD_Q, FLD_MP, FLD_MT};
        constexpr static uint8_t acListHmt[] = {FLD_UAC_1N, FLD_IAC_1, FLD_PAC, FLD_F, FLD_PF, FLD_T,
            FLD_YT, FLD_YD, FLD_PDC, FLD_EFF, FLD_Q, FLD_MP, FLD_MT};
        constexpr static uint8_t dcList[] = {FLD_UDC, FLD_IDC, FLD_PDC, FLD_YD, FLD_YT, FLD_IRR, FLD_MP};*/
};

#endif /*__WEBSERVER_HPP__*/
