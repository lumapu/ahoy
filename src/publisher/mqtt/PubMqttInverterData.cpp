//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "PubMqttInverterData.hpp"


#warning send alarm data missing

PubMqttInverter::PubMqttInverter(PublishFunc publish)
    : publish {publish}

    , payloadQueue {}
    , alarmQueue {}
    , yieldTotalStore {0}

    , val {}
    , subTopic {}

    , mutex {nullptr}
    , mutexBuffer {}
{
    mutex = xSemaphoreCreateBinaryStatic(&mutexBuffer);
    xSemaphoreGive(mutex);
}

PubMqttInverter::~PubMqttInverter() {
    vSemaphoreDelete(mutex);
}

void PubMqttInverter::loop() {
    // handle publish asynchronously
    publishPayload();
    publishAlarm();
}

void PubMqttInverter::payloadEventListener(uint8_t cmd, Inverter *iv) {
    xSemaphoreTake(mutex, portMAX_DELAY);
    this->payloadQueue.push(std::make_tuple(cmd, iv));
    xSemaphoreGive(mutex);
}

void PubMqttInverter::alarmEvent(Inverter *iv) {
    xSemaphoreTake(mutex, portMAX_DELAY);
    this->alarmQueue.push(iv);
    xSemaphoreGive(mutex);
}

void PubMqttInverter::onInveterStateChange(Inverter *iv, InverterStatus oldState, InverterStatus newState) {

}

void PubMqttInverter::setPowerLimitAck(Inverter *iv) {
    snprintf(this->subTopic.data(), this->subTopic.size(), "%s/%s", iv->name, "ack_pwr_limit");
    snprintf(this->val.data(), this->val.size(), "%.1f", iv->powerLimit[0]/10.0);
    publish(this->subTopic.data(), this->val.data(), true, QOS_2);
}

void PubMqttInverter::resetYieldDayStore() {
    this->yieldTotalStore = 0;
}

void PubMqttInverter::wasProducing(Inverter *iv) {

}

void PubMqttInverter::publishPayload() {
    std::queue<std::tuple<uint8_t, Inverter*>> queue;
    xSemaphoreTake(mutex, portMAX_DELAY);
    queue.swap(this->payloadQueue);
    xSemaphoreGive(mutex);

    while (!queue.empty()) {
        std::tuple<uint8_t, Inverter*> *entry = &queue.front();
        #warning publish payloaddata here
        //publish("test", "blah", true, QOS_0);
        queue.pop();
    }
}

void PubMqttInverter::publishAlarm() {
    std::queue<Inverter*> queue;
    xSemaphoreTake(mutex, portMAX_DELAY);
    queue.swap(this->alarmQueue);
    xSemaphoreGive(mutex);

    while (!queue.empty()) {
        Inverter** entry = &queue.front();
        #warning publish payloaddata here
        //publish("test", "blah", true, QOS_0);
        queue.pop();
    }
}