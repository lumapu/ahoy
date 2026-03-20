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

    , val {}
    , subTopic {}
{

}

void PubMqttInverter::setup(bool sendJson, uint8_t communicationInterval) {
    this->sendJson = sendJson;
    this->communicationInterval = communicationInterval;
}

void PubMqttInverter::loop() {
    // handle publish asynchronously
    if(!publishPayload())
        return;

    if(!publishAlarm())
        return;
}

void PubMqttInverter::onPayloadEvent(uint8_t cmd, Inverter *iv) {
    std::pair<Inverter*, uint8_t> pair(iv, cmd);
    this->payloadQueue.emplace(std::move(pair));
}

void PubMqttInverter::alarmEvent(Inverter *iv) {
    this->alarmQueue.insert(iv);
}

#warning warum gibt es das hier und in PubMqtt?
void PubMqttInverter::setPowerLimitAck(Inverter *iv) {
    snprintf(this->subTopic.data(), this->subTopic.size(), "%s/ack_pwr_limit", iv->name.c_str());
    snprintf(this->val.data(), this->val.size(), "%.1f", iv->powerLimitSetPoint[0]/10.0);
    publish(this->subTopic.data(), this->val.data(), true, QOS_2);
}

bool PubMqttInverter::publishPayload() {
    for (const auto& item : this->payloadQueue) {
        Inverter *iv = item.first;
        uint8_t cmd = item.second;

        if(InverterDevInform_All == cmd) {
            snprintf(this->subTopic.data(), this->subTopic.size(), "%s/firmware", iv->name.c_str());
            snprintf(this->val.data(), this->val.size(), "{\"version\":%d,\"build_year\":\"%d\",\"build_month_day\":%d,\"build_hour_min\":%d,\"bootloader\":%d}",
                static_cast<int>(iv->info.firmwareVersion),
                static_cast<int>(iv->info.firmwareBuild[0]),
                static_cast<int>(iv->info.firmwareBuild[1]),
                static_cast<int>(iv->info.firmwareBuild[2]),
                static_cast<int>(iv->info.bootloaderVersion));
                if(!publish(this->subTopic.data(), this->val.data(), false, QOS_0))
                    return false;

        } else if(InverterDevInform_Simple == cmd) {
            snprintf(this->subTopic.data(), this->subTopic.size(), "%s/hardware", iv->name.c_str());
            snprintf(this->val.data(), this->val.size(), "{\"part\":%d,\"version\":\"%d\",\"grid_profile_code\":%d,\"grid_profile_version\":%d}",
                static_cast<int>(iv->info.partNumber),
                static_cast<int>(iv->info.hardwareVersion),
                static_cast<int>(iv->info.gridProfileCode),
                static_cast<int>(iv->info.gridProfileVersion));
                if(!publish(this->subTopic.data(), this->val.data(), false, QOS_0))
                    return false;
        }

        if(!publishRadioStatistics(iv))
            return false;
    }
    payloadQueue.clear();
    return true;
}

bool PubMqttInverter::publishRadioStatistics(Inverter* iv) {
    snprintf(this->subTopic.data(), this->subTopic.size(), "%s/radio_statistics", iv->name.c_str());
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
    for (const auto& iv : this->alarmQueue) {
        uint32_t localTime = gTimezone.toLocal(Timer.getTimestamp());
        uint32_t lastMidnight = gTimezone.toUTC(localTime - (localTime % 86400));  // last midnight local time

        snprintf(this->subTopic.data(), this->subTopic.size(), "%s/alarm/cnt", iv->name.c_str());
        snprintf(this->val.data(), this->val.size(), "%d", iv->alarmLastProcessedIndex);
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
    this->alarmQueue.clear();
    return true;
}

#endif // ENABLE_MQTT