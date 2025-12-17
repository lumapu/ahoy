//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_MQTT)

#include "PubMqttInverterData.hpp"
#include "../../utils/DebugPrint.hpp"
#include "../../utils/Scheduler.hpp"
#include "../../hm/AhoyAlarmParser.hpp"

PubMqttInverter::PubMqttInverter(IApp *app, HmSystem *sys, PublishFunc publish)
    : app {app}
    , sys {sys}
    , sendJson {false}
    , publish {publish}
    , communicationInterval {15}
    , sendTotalTs {0}
    , overflow {false}

    , val {}
    , subTopic {}
    , totalTimestamp {}
{
    this->powerLimitAckQueue = xQueueCreate(10, sizeof(Inverter*));
    this->alarmQueue = xQueueCreate(40, sizeof(Inverter*));
    this->payloadQueue = xQueueCreate(40, sizeof(std::pair<Inverter*, uint8_t>));
    this->stateChangeQueue = xQueueCreate(40, sizeof(std::pair<Inverter*, InverterStatus>));
}

void PubMqttInverter::setup(bool sendJson, uint8_t communicationInterval) {
    this->sendJson = sendJson;
    this->communicationInterval = communicationInterval;
}

void PubMqttInverter::loop() {
    // handle publish asynchronously
    publishPowerLimitAck();
    if(!publishInveterStateChange())
        return;
    if(!publishPayload())
        return;
    if(!publishAlarm())
        return;

    // publish total data only once per communication interval
    if(this->sendTotalTs && (this->sendTotalTs < millis())) {
        if(!publishTotal())
            return;
        this->sendTotalTs = 0;
    }

    // @todo check if this is needed -> more a debug purpose
    if(overflow) {
        this->overflow = false;
        snprintf(this->subTopic.data(), this->subTopic.size(), "mqttQueueOverflow");
        snprintf(this->val.data(), this->val.size(), "true");
        publish(this->subTopic.data(), this->val.data(), false, QOS_0);
    }
}

void PubMqttInverter::onPayloadEvent(uint8_t cmd, Inverter *iv) {
    std::pair<Inverter*, uint8_t> pair(iv, cmd);
    if(pdTRUE != xQueueSendFromISR(payloadQueue, &pair, nullptr))
        this->overflow = true;
}

void PubMqttInverter::alarmEvent(Inverter *iv) {
    if(pdTRUE != xQueueSendFromISR(alarmQueue, &iv, nullptr))
        this->overflow = true;
}

void PubMqttInverter::onInveterStateChange(Inverter *iv, InverterStatus oldState, InverterStatus newState) {
    std::pair<Inverter*, InverterStatus> pair(iv, newState);
    if(pdTRUE != xQueueSendFromISR(stateChangeQueue, &pair, nullptr))
        this->overflow = true;
}

void PubMqttInverter::setPowerLimitAck(Inverter *iv) {
    if(pdTRUE != xQueueSendFromISR(powerLimitAckQueue, &iv, nullptr))
        this->overflow = true;
}

bool PubMqttInverter::publishPayload() {
    std::pair<Inverter*, uint8_t> pair;
    if (xQueueReceive(this->payloadQueue, &pair, 0)) {
        if(this->sendTotalTs == 0) {
            this->sendTotalTs = millis();
            this->sendTotalTs += (this->communicationInterval * 1000);
        }
        uint8_t cmd = pair.second;
        Inverter *iv = pair.first;

        record_t *rec = iv->getRecordStruct(cmd);
        snprintf(this->subTopic.data(), this->subTopic.size(), "%s/last_success", iv->name.c_str());
        snprintf(this->val.data(), this->val.size(), "%d", rec->ts);
        if(!publish(this->subTopic.data(), this->val.data(), true, QOS_0))
            return false;

        if((iv->info.generation == AhoyLib::Generation::HMS) || (iv->info.generation == AhoyLib::Generation::HMT)) {
            snprintf(this->subTopic.data(), this->subTopic.size(), "%s/rssi", iv->name.c_str());
            snprintf(this->val.data(), this->val.size(), "%d", iv->getRssi());
            if(!publish(this->subTopic.data(), this->val.data(), false, QOS_0))
                return false;
        }

        if(InverterDevInform_All == cmd) {
            snprintf(this->subTopic.data(), this->subTopic.size(), "%s/firmware", iv->name.c_str());
            snprintf(this->val.data(), this->val.size(), "{\"version\":%d,\"build_year\":\"%d\",\"build_month_day\":%d,\"build_hour_min\":%d,\"bootloader\":%d}",
                static_cast<int>(iv->getChannelFieldValue(CH0, FLD_FW_VERSION, rec)),
                static_cast<int>(iv->getChannelFieldValue(CH0, FLD_FW_BUILD_YEAR, rec)),
                static_cast<int>(iv->getChannelFieldValue(CH0, FLD_FW_BUILD_MONTH_DAY, rec)),
                static_cast<int>(iv->getChannelFieldValue(CH0, FLD_FW_BUILD_HOUR_MINUTE, rec)),
                static_cast<int>(iv->getChannelFieldValue(CH0, FLD_BOOTLOADER_VER, rec)));
        } else if(InverterDevInform_Simple == cmd) {
            snprintf(this->subTopic.data(), this->subTopic.size(), "%s/hardware", iv->name.c_str());
            snprintf(this->val.data(), this->val.size(), "{\"part\":%d,\"version\":\"%d\",\"grid_profile_code\":%d,\"grid_profile_version\":%d}",
                static_cast<int>(iv->getChannelFieldValue(CH0, FLD_PART_NUM, rec)),
                static_cast<int>(iv->getChannelFieldValue(CH0, FLD_HW_VERSION, rec)),
                static_cast<int>(iv->getChannelFieldValue(CH0, FLD_GRID_PROFILE_CODE, rec)),
                static_cast<int>(iv->getChannelFieldValue(CH0, FLD_GRID_PROFILE_VERSION, rec)));
        } else {
#warning("getMaxAllocHeap used here, ensure sufficient memory is available!")
            DynamicJsonDocument doc(300);

            if(InverterStatus::OFF != iv->getStatus())
                totalTimestamp[iv->getIndex()] = rec->ts;

            for(uint8_t i = 0; i < rec->length; i++) {
                bool retained = false;
                if (RealTimeRunData_Debug == cmd) {
                    if((FLD_YT == rec->assign[i].fieldId) || (FLD_YD == rec->assign[i].fieldId))
                        retained = true;
                }

                if (this->sendJson) {
                    if (FLD_ACT_ACTIVE_PWR_LIMIT == rec->assign[i].fieldId) {
                        uint8_t qos = (FLD_ACT_ACTIVE_PWR_LIMIT == rec->assign[i].fieldId) ? QOS_2 : QOS_0;
                        snprintf(this->subTopic.data(), this->subTopic.size(), "%s/%s", iv->name.c_str(), fields[rec->assign[i].fieldId]);
                        snprintf(this->val.data(), this->val.size(), "%g", ah::round3(iv->getValue(i, rec)));
                        if(!publish(this->subTopic.data(), this->val.data(), retained, qos))
                            return false;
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
                        snprintf(this->subTopic.data(), this->subTopic.size(), "%s/ch%d", iv->name.c_str(), rec->assign[i].ch);
                        if(!publish(this->subTopic.data(), this->val.data(), false, QOS_0))
                            return false;
                        doc.clear();
                    }
                }

                if ((InverterDevInform_All == cmd) || (InverterDevInform_Simple == cmd) || !this->sendJson) {
                    snprintf(this->subTopic.data(), this->subTopic.size(), "%s/ch%d/%s", iv->name.c_str(), rec->assign[i].ch, fields[rec->assign[i].fieldId]);
                    snprintf(this->val.data(), this->val.size(), "%g", ah::round3(iv->getValue(i, rec)));
                    uint8_t qos = (FLD_ACT_ACTIVE_PWR_LIMIT == rec->assign[i].fieldId) ? QOS_2 : QOS_0;
                    if((FLD_EVT != rec->assign[i].fieldId) && (FLD_LAST_ALARM_CODE != rec->assign[i].fieldId))
                        if(!publish(this->subTopic.data(), this->val.data(), retained, qos))
                            return false;
                }
            }
        }

        if(!publishRadioStatistics(iv))
            return false;
    }
    return true;
}

bool PubMqttInverter::publishTotal() {
    float total[6] = {0, 0, 0, 0, this->sys->getTotalMaxPower().second, 0};
    uint8_t fld[6] = {FLD_PAC, FLD_YT, FLD_YD, FLD_PDC, FLD_MP, FLD_NUM_ONLINE};
    for(auto&& el : this->totalTimestamp) {
        Inverter* iv = this->sys->findInverterById(el.first);
        if(nullptr != iv) {
            record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
            for(uint8_t i = 0; i < 4; i++) { // 4 is intentionally here!
                total[i] += iv->getChannelFieldValue(CH0, fld[i], rec);
            }
        }
    }

    uint8_t cnt = 0;
    for(auto&& el : this->totalTimestamp) {
        if((el.second + (this->communicationInterval * 2)) > Timer.getTimestamp()) {
            cnt++;
        }
    }

    if (this->sendJson)
        snprintf(this->val.data(), this->val.size(), "{");

    for(uint8_t i = 0; i < 6; i++) {
        if (!this->sendJson) {
            snprintf(this->subTopic.data(), this->subTopic.size(), "total/%s", fields[fld[i]]);
            snprintf(this->val.data(), this->val.size(), "%g", ah::round3(total[i]));
            if(!publish(this->subTopic.data(), this->val.data(), ((FLD_YD == fld[i]) || (FLD_YT == fld[i])), QOS_0))
                return false;
        } else {
            snprintf(this->subTopic.data(), this->subTopic.size(), "\"%s\":%g", fields[fld[i]], ah::round3(total[i]));
            strcat(this->val.data(), this->subTopic.data());
            if (i < 5)
                strcat(this->val.data(), ",");
            else
                strcat(this->val.data(), "}");
        }
    }

    if (this->sendJson) {
        if(!publish("total", this->val.data(), true, QOS_0))
            return false;
    }

    return true;
}

bool PubMqttInverter::publishRadioStatistics(Inverter* iv) {
    snprintf(this->subTopic.data(), this->subTopic.size(), "%s/radio_stat", iv->name.c_str());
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
    return publish(this->subTopic.data(), this->val.data(), false, QOS_0);
}

bool PubMqttInverter::publishAlarm() {
    Inverter* iv = nullptr;

    if (xQueueReceive(this->alarmQueue, &iv, 0)) {
        uint32_t localTime = gTimezone.toLocal(Timer.getTimestamp());
        uint32_t lastMidnight = gTimezone.toUTC(localTime - (localTime % 86400));  // last midnight local time

        snprintf(this->subTopic.data(), this->subTopic.size(), "%s/alarm/cnt", iv->name.c_str());
        snprintf(this->val.data(), this->val.size(), "%d", iv->alarmCnt);
        if(!publish(this->subTopic.data(), this->val.data(), false, QOS_0))
            return false;

        for(uint8_t j = 0; j < 10; j++) {
            if(0 != iv->lastAlarm[j].code) {
                snprintf(this->subTopic.data(), this->subTopic.size(), "%s/alarm/%d", iv->name.c_str(), j);
                snprintf(this->val.data(), this->val.size(), "{\"code\":%d,\"str\":\"%s\",\"start\":%d,\"end\":%d}",
                    iv->lastAlarm[j].code,
                    AhoyAlarmParser::getAlarmStr(iv->lastAlarm[j].code).c_str(),
                    iv->lastAlarm[j].start + lastMidnight,
                    iv->lastAlarm[j].end + lastMidnight);
                if(!publish(this->subTopic.data(), this->val.data(), false, QOS_0))
                    return false;
                yield();
            }
        }
    }
    return true;
}

bool PubMqttInverter::publishInveterStateChange() {
    std::pair<Inverter*, InverterStatus> pair;
    bool checkAll = false;
    if (xQueueReceive(this->stateChangeQueue, &pair, 0)) {
        Inverter* iv = pair.first;
        snprintf(this->subTopic.data(), this->subTopic.size(), "%s/available", iv->name.c_str());
        snprintf(this->val.data(), this->val.size(), "%d", (uint8_t)pair.second);
        if(!publish(this->subTopic.data(), this->val.data(), true, QOS_0))
            return false;

        checkAll = true;
    }

    if(checkAll) {
        bool anyAvail = false;
        bool allAvail = true;
        this->sys->loopThroughInverters([this, &anyAvail, &allAvail](Inverter* iv) {
            if(iv->enable) {
                if((InverterStatus::OFF != iv->getStatus()) && (InverterStatus::WAS_ON != iv->getStatus()))
                    anyAvail = true;
                else
                    allAvail = false;
            }
        });

        snprintf(this->subTopic.data(), this->subTopic.size(), "inverter");
        snprintf(this->val.data(), this->val.size(), "%d", ((allAvail && anyAvail) ? MQTT_STATUS_ONLINE : ((anyAvail) ? MQTT_STATUS_PARTIAL : MQTT_STATUS_OFFLINE)));
        if(!publish(this->subTopic.data(), this->val.data(), true, QOS_0))
            return false;
    }

    return true;
}

void PubMqttInverter::publishPowerLimitAck() {
    Inverter* iv = nullptr;

    if (pdTRUE == xQueueReceive(this->powerLimitAckQueue, &iv, 0)) {
        snprintf(this->subTopic.data(), this->subTopic.size(), "%s/ack_pwr_limit", iv->name.c_str());
        snprintf(this->val.data(), this->val.size(), "%.1f", iv->powerLimit[0]/10.0);
        publish(this->subTopic.data(), this->val.data(), true, QOS_2);
    }
}

#endif // ENABLE_MQTT