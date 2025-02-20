//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "PubMqttInverterData.hpp"
#include "../../utils/DebugPrint.hpp"

PubMqttInverter::PubMqttInverter(IApp *app, HmSystem *sys, uint32_t* utcTimestamp, PublishFunc publish)
    : app {app}
    , sys {sys}
    , utcTimestamp {utcTimestamp}
    , sendJson {false}
    , publish {publish}
    , communicationInterval {15}

    , payloadQueue {}
    , alarmQueue {}
    , yieldTotalStore {0}

    , val {}
    , subTopic {}
    , totalTimestamp {}

    , mutex {nullptr}
    , mutexBuffer {}
{
    mutex = xSemaphoreCreateBinaryStatic(&mutexBuffer);
    xSemaphoreGive(mutex);
}

PubMqttInverter::~PubMqttInverter() {
    vSemaphoreDelete(mutex);
}

void PubMqttInverter::setup(bool sendJson, uint8_t communicationInterval) {
    this->sendJson = sendJson;
    this->communicationInterval = communicationInterval;
}

void PubMqttInverter::loop() {
    // handle publish asynchronously
    publishPayload();
    publishAlarm();
}

void PubMqttInverter::payloadEventListener(uint8_t cmd, Inverter *iv) {
    xSemaphoreTake(mutex, portMAX_DELAY);
    this->payloadQueue.push(std::make_pair(cmd, iv));
    xSemaphoreGive(mutex);
}

void PubMqttInverter::alarmEvent(Inverter *iv) {
    xSemaphoreTake(mutex, portMAX_DELAY);
    this->alarmQueue.push(iv);
    xSemaphoreGive(mutex);
}

void PubMqttInverter::onInveterStateChange(Inverter *iv, InverterStatus oldState, InverterStatus newState) {
    snprintf(this->subTopic.data(), this->subTopic.size(), "%s/available", iv->name);
    snprintf(this->val.data(), this->val.size(), "%d", (uint8_t)newState);
    publish(this->subTopic.data(), this->val.data(), true, QOS_0);

    bool anyAvail = false;
    bool allAvail = true;
    this->sys->loopThroughInverters([this, &anyAvail, &allAvail](Inverter* iv) {
        if(iv->enableCommunication) {
            if((InverterStatus::OFF != iv->status) && (InverterStatus::WAS_ON != iv->status))
                anyAvail = true;
            else
                allAvail = false;
        }
    });

    snprintf(this->subTopic.data(), this->subTopic.size(), "status");
    snprintf(this->val.data(), this->val.size(), "%d", ((allAvail && anyAvail) ? MQTT_STATUS_ONLINE : ((anyAvail) ? MQTT_STATUS_PARTIAL : MQTT_STATUS_OFFLINE)));
    publish(this->subTopic.data(), this->val.data(), true, QOS_0);
}

void PubMqttInverter::setPowerLimitAck(Inverter *iv) {
    snprintf(this->subTopic.data(), this->subTopic.size(), "%s/ack_pwr_limit", iv->name);
    snprintf(this->val.data(), this->val.size(), "%.1f", iv->powerLimit[0]/10.0);
    publish(this->subTopic.data(), this->val.data(), true, QOS_2);
}

void PubMqttInverter::resetYieldDayStore() {
    this->yieldTotalStore = 0;
}

void PubMqttInverter::wasProducing(Inverter *iv) {
    payloadEventListener(RealTimeRunData_Debug, iv);
}

void PubMqttInverter::publishPayload() {
    std::queue<std::pair<uint8_t, Inverter*>> queue;
    xSemaphoreTake(mutex, portMAX_DELAY);
    queue.swap(this->payloadQueue);
    xSemaphoreGive(mutex);

    bool sendTotal = false;
    while (!queue.empty()) {
        sendTotal = true;
        uint8_t cmd = queue.front().first;
        Inverter *iv = queue.front().second;

        record_t *rec = iv->getRecordStruct(cmd);
        snprintf(this->subTopic.data(), this->subTopic.size(), "%s/last_success", iv->name);
        snprintf(this->val.data(), this->val.size(), "%d", rec->ts);
        publish(this->subTopic.data(), this->val.data(), true, QOS_0);

        if((iv->info.generation == AhoyLib::Generation::HMS) || (iv->info.generation == AhoyLib::Generation::HMT)) {
            snprintf(this->subTopic.data(), this->subTopic.size(), "%s/rssi", iv->name);
            snprintf(this->val.data(), this->val.size(), "%d", iv->rssi);
            publish(this->subTopic.data(), this->val.data(), false, QOS_0);
        }

        if(InverterDevInform_All == cmd) {
            snprintf(this->subTopic.data(), this->subTopic.size(), "%s/firmware", iv->name);
            snprintf(this->val.data(), this->val.size(), "{\"version\":%d,\"build_year\":\"%d\",\"build_month_day\":%d,\"build_hour_min\":%d,\"bootloader\":%d}",
                static_cast<int>(iv->getChannelFieldValue(CH0, FLD_FW_VERSION, rec)),
                static_cast<int>(iv->getChannelFieldValue(CH0, FLD_FW_BUILD_YEAR, rec)),
                static_cast<int>(iv->getChannelFieldValue(CH0, FLD_FW_BUILD_MONTH_DAY, rec)),
                static_cast<int>(iv->getChannelFieldValue(CH0, FLD_FW_BUILD_HOUR_MINUTE, rec)),
                static_cast<int>(iv->getChannelFieldValue(CH0, FLD_BOOTLOADER_VER, rec)));
        } else if(InverterDevInform_Simple == cmd) {
            snprintf(this->subTopic.data(), this->subTopic.size(), "%s/hardware", iv->name);
            snprintf(this->val.data(), this->val.size(), "{\"part\":%d,\"version\":\"%d\",\"grid_profile_code\":%d,\"grid_profile_version\":%d}",
                static_cast<int>(iv->getChannelFieldValue(CH0, FLD_PART_NUM, rec)),
                static_cast<int>(iv->getChannelFieldValue(CH0, FLD_HW_VERSION, rec)),
                static_cast<int>(iv->getChannelFieldValue(CH0, FLD_GRID_PROFILE_CODE, rec)),
                static_cast<int>(iv->getChannelFieldValue(CH0, FLD_GRID_PROFILE_VERSION, rec)));
        } else {
            DynamicJsonDocument doc(300);

            if(InverterStatus::OFF != iv->getStatus())
                totalTimestamp[iv->getIndex()] = rec->ts;

            for(uint8_t i = 0; i < rec->length; i++) {
                bool retained = false;
                if (RealTimeRunData_Debug == cmd) {
                    if((FLD_YT == rec->assign[i].fieldId) || (FLD_YD == rec->assign[i].fieldId))
                        retained = true;
                }

                if (!this->sendJson) {
                    snprintf(this->subTopic.data(), this->subTopic.size(), "%s/ch%d/%s", iv->name, rec->assign[i].ch, fields[rec->assign[i].fieldId]);
                    snprintf(this->val.data(), this->val.size(), "%g", ah::round3(iv->getValue(i, rec)));
                } else {
                    if (FLD_ACT_ACTIVE_PWR_LIMIT == rec->assign[i].fieldId) {
                        uint8_t qos = (FLD_ACT_ACTIVE_PWR_LIMIT == rec->assign[i].fieldId) ? QOS_2 : QOS_0;
                        snprintf(this->subTopic.data(), this->subTopic.size(), "%s/%s", iv->name, fields[rec->assign[i].fieldId]);
                        snprintf(this->val.data(), this->val.size(), "%g", ah::round3(iv->getValue(i, rec)));
                        publish(this->subTopic.data(), this->val.data(), retained, qos);
                    }

                    doc[fields[rec->assign[i].fieldId]] = ah::round3(iv->getValue(i, rec));

                    bool publishDoc = false;
                    if (i != (rec->length - 1)) { // not last one
                        if (rec->assign[i].ch != rec->assign[i+1].ch)
                            publishDoc = true;
                    } else
                        publishDoc = true;

                    if (publishDoc) {
                        doc[F("ts")] = rec->ts;
                        // if next channel or end->publish
                        serializeJson(doc, this->val.data(), this->val.size());
                        snprintf(this->subTopic.data(), this->subTopic.size(), "%s/ch%d", iv->name, rec->assign[i].ch);
                        publish(this->subTopic.data(), this->val.data(), false, QOS_0);
                        doc.clear();
                    }
                }

                if ((InverterDevInform_All == cmd) || (InverterDevInform_Simple == cmd) || !this->sendJson) {
                    uint8_t qos = (FLD_ACT_ACTIVE_PWR_LIMIT == rec->assign[i].fieldId) ? QOS_2 : QOS_0;
                    if((FLD_EVT != rec->assign[i].fieldId) && (FLD_LAST_ALARM_CODE != rec->assign[i].fieldId))
                        publish(this->subTopic.data(), this->val.data(), retained, qos);
                }
            }
        }

        publishRadioStatistics(iv);

        queue.pop();
    }

    if(sendTotal)
        publishTotal();
}

void PubMqttInverter::publishTotal() {
    uint8_t num = 0;
    this->sys->loopThroughInverters([&num](Inverter* iv) {
        if(iv->status == InverterStatus::PRODUCING) {
            if(iv->enableCommunication)
                num++;
        }
    });

    // number of entries matches
    if(this->totalTimestamp.size() == num) {
        // check if timestamps are not too old
        bool dataValid = true;
        for(auto&& el : this->totalTimestamp) {
            if((el.second + this->communicationInterval) < *this->utcTimestamp) {
                dataValid = false;
                break;
            }
        }

        if(dataValid) {
            float total[5] = {0, 0, 0, 0, this->app->getTotalMaxPower().second};
            uint8_t fld[5] = {FLD_PAC, FLD_YT, FLD_YD, FLD_PDC, FLD_MP};
            for(auto&& el : this->totalTimestamp) {
                Inverter* iv = this->sys->findInverterById(el.first);
                if(nullptr != iv) {
                    record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
                    for(uint8_t i = 0; i < 4; i++) { // 4 is intentionally here!
                        total[i] += iv->getChannelFieldValue(CH0, fld[i], rec);
                    }
                }

                if (this->sendJson)
                    snprintf(this->val.data(), this->val.size(), "{");

                for(uint8_t i = 0; i < 5; i++) {
                    if (!this->sendJson) {
                        snprintf(this->subTopic.data(), this->subTopic.size(), "total/%s", fields[fld[i]]);
                        snprintf(this->val.data(), this->val.size(), "%g", ah::round3(total[i]));
                        publish(this->subTopic.data(), this->val.data(), ((FLD_YD == fld[i]) || (FLD_YT == fld[i])), QOS_0);
                    } else {
                        snprintf(this->subTopic.data(), this->subTopic.size(), "\"%s\":%g", fields[fld[i]], ah::round3(total[i]));
                        strcat(this->val.data(), this->subTopic.data());
                        if (i < 4)
                            strcat(this->val.data(), ",");
                        else
                            strcat(this->val.data(), "}");
                    }
                }

                if (this->sendJson)
                    publish("total", this->val.data(), true, QOS_0);

            }
        }
    } else if(this->totalTimestamp.size() > num)
        totalTimestamp.clear();
}

void PubMqttInverter::publishRadioStatistics(Inverter* iv) {
    snprintf(this->subTopic.data(), this->subTopic.size(), "%s/radio_stat", iv->name);
    snprintf(this->val.data(), this->val.size(), "{\"tx\":%d,\"success\":%d,\"fail\":%d,\"no_answer\":%d,\"retransmits\":%d,\"lossIvRx\":%d,\"lossIvTx\":%d,\"lossDtuRx\":%d,\"lossDtuTx\":%d}",
        iv->radioStatistics.txCnt,
        iv->radioStatistics.rxSuccess,
        iv->radioStatistics.rxFail,
        iv->radioStatistics.rxFailNoAnswer,
        iv->radioStatistics.retransmits,
        iv->radioStatistics.ivLoss,
        iv->radioStatistics.ivSent,
        iv->radioStatistics.dtuLoss,
        iv->radioStatistics.dtuSent);
    publish(this->subTopic.data(), this->val.data(), false, QOS_0);
}

void PubMqttInverter::publishAlarm() {
    std::queue<Inverter*> queue;
    xSemaphoreTake(mutex, portMAX_DELAY);
    queue.swap(this->alarmQueue);
    xSemaphoreGive(mutex);

    while (!queue.empty()) {
        Inverter* iv = queue.front();

        uint32_t localTime = gTimezone.toLocal(*this->utcTimestamp);
        uint32_t lastMidnight = gTimezone.toUTC(localTime - (localTime % 86400));  // last midnight local time

        snprintf(this->subTopic.data(), this->subTopic.size(), "%s/alarm/cnt", iv->name);
        snprintf(this->val.data(), this->val.size(), "%d", iv->alarmCnt);
        publish(this->subTopic.data(), this->val.data(), false, QOS_0);

        for(uint8_t j = 0; j < 10; j++) {
            if(0 != iv->lastAlarm[j].code) {
                snprintf(this->subTopic.data(), this->subTopic.size(), "%s/alarm/%d", iv->name, j);
                snprintf(this->val.data(), this->val.size(), "{\"code\":%d,\"str\":\"%s\",\"start\":%d,\"end\":%d}",
                    iv->lastAlarm[j].code,
                    iv->getAlarmStr(iv->lastAlarm[j].code).c_str(),
                    iv->lastAlarm[j].start + lastMidnight,
                    iv->lastAlarm[j].end + lastMidnight);
                publish(this->subTopic.data(), this->val.data(), false, QOS_0);
                yield();
            }
        }

        queue.pop();
    }
}
