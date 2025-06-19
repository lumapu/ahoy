//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "PubMqtt.hpp"
#include "../../version.h"
#include "../../utils/Scheduler.hpp"

PubMqtt::PubMqtt(IApp* app, HmSystem* sys, SubscriptionCb subscriptionCb, ConnectionCb connectionCb)
    : Component("MqTT")
    , app {app}
    , sys {sys}

    , subscriptionCb {subscriptionCb}
    , connectionCb {connectionCb}

    , networkConnected {false}

    , client {}
    , clientId {}
    , config {nullptr}
    , deviceName {}

    , lwtTopic {nullptr}
    , disconnectReason {DisconnectReason::USER_OK}
    , receiveQueue {}
    , rxCnt {0}
    , txCnt {0}
    , notConnectedCnt {0}
    , val {}
    , topic {}
    , subTopic {}

    , mutex {nullptr}
    , mutexBuffer {}

    , inverterData {app, sys, [this](const char *subTopic, const char *payload, bool retained, uint8_t qos) {
        publish(subTopic, payload, retained, true, qos);
    }}
    , discovery {app, sys, [this](const char *subTopic, const char *payload, bool retained, uint8_t qos) {
        publish(subTopic, payload, retained, false, qos);
    }}
{
    mutex = xSemaphoreCreateBinaryStatic(&mutexBuffer);
    xSemaphoreGive(mutex);
}

PubMqtt::~PubMqtt() {
    delete[] this->lwtTopic;
    vSemaphoreDelete(mutex);
}

void PubMqtt::setup(SettingMqtt* config, const char* devName, uint8_t communicationInterval) {
    this->config = config;
    this->deviceName = String(devName);
    this->inverterData.setup(config->json, communicationInterval);

    setLastWill();
    setClientId(devName);

    if((strlen(this->config->user) > 0) && (strlen(this->config->pwd) > 0))
        this->client.setCredentials(this->config->user, this->config->pwd);

    this->client.setServer(this->config->broker, this->config->port);
    this->client.onConnect([this](bool sessionPreset) { onConnect(sessionPreset); });
    this->client.onDisconnect([this](DisconnectReason reason) {
        this->disconnectReason = reason;
        this->client.connect();
    });
    this->client.onMessage([this](const espMqttClientTypes::MessageProperties& properties, const char* topic, const uint8_t* payload, size_t len, size_t index, size_t total) {
        if (len == 0) {
            Log.debug(DebugPrint::Function::Mqtt, "MQTT-topic: %s is empty", topic);
            return;
        }
        xSemaphoreTake(mutex, portMAX_DELAY);
        this->receiveQueue.push(PubMqttMessage(topic, payload, len, index, total));
        xSemaphoreGive(mutex);
    });

    this->client.connect();

    Timer.everyMin([this]() {
        snprintf(this->val.data(), this->val.size(), "%u", Timer.getUptime());
        publish("uptime", this->val.data());
        publish("wifi_rssi", String(WiFi.RSSI()).c_str());
        publish("free_heap", String(ESP.getFreeHeap()).c_str());
        snprintf(this->val.data(), this->val.size(), "%.2f", ah::readTemperature());
        publish("cpu_temp", this->val.data());
    }, TimerMinuteName);
}

void PubMqtt::loop() {
    // maybe needed to update library about network changes
    if(!this->client.connected()) {
        if(this->networkConnected && this->config->enabled)
            this->client.connect();
        return;
    }

    // handle subscriptions asynchronously
    std::queue<PubMqttMessage> queue;
    xSemaphoreTake(mutex, portMAX_DELAY);
    queue.swap(this->receiveQueue);
    xSemaphoreGive(mutex);

    while (!queue.empty()) {
        PubMqttMessage *entry = &queue.front();
        if(nullptr != this->subscriptionCb) {
            (this->subscriptionCb)(entry->topic, entry->payload, entry->len, entry->index, entry->total);
            this->rxCnt++;
        }
        queue.pop();
    }

    this->inverterData.loop();
}

void PubMqtt::tickerSun(uint32_t sunrise, uint32_t sunset, int16_t offsM, int16_t offsE, bool isSunrise) {
    publish("sunrise", String(sunrise).c_str(), true);
    publish("sunset", String(sunset).c_str(), true);
    publish("comm_start", String(sunrise + offsM).c_str(), true);
    publish("comm_stop", String(sunset + offsE).c_str(), true);

    this->sys->loopThroughInverters([this](Inverter* iv) {
        snprintf(this->subTopic.data(), this->subTopic.size(), "%s/dis_night_comm", iv->name);
        publish(this->subTopic.data(), ((iv->commEnabled) ? "true" : "false"), true);
    });

    uint32_t timestamp = Timer.getTimestamp();
    snprintf(this->subTopic.data(), this->subTopic.size(), "comm_disabled");
    publish(this->subTopic.data(), (((timestamp > (sunset + offsE)) || (timestamp < (sunrise + offsM))) ? "true" : "false"), true);
}

void PubMqtt::tickerComm(bool disabled) {
    publish("comm_disabled", ((disabled) ? "true" : "false"), true);
    publish("comm_dis_ts", String(Timer.getTimestamp()).c_str(), true);
}

void PubMqtt::tickerMidnight() {
    // set Total YieldDay to zero
    snprintf(this->subTopic.data(), this->subTopic.size(), "total/%s", fields[FLD_YD]);
    snprintf(this->val.data(), this->val.size(), "0");
    publish(this->subTopic.data(), this->val.data(), true);
}

bool PubMqtt::isConnected() {
    return this->client.connected();
}

uint32_t PubMqtt::getRxCnt(void) {
    return this->rxCnt;
}

uint32_t PubMqtt::getTxCnt(void) {
    return this->txCnt;
}

uint32_t PubMqtt::getNotConnectedCnt(void) {
    return this->notConnectedCnt;
}

PubMqtt::DisconnectReason PubMqtt::getDisconnectReason() {
    return this->disconnectReason;
}

void PubMqtt::publish(const char *subTopic, const char *payload, bool retained, bool addTopic, uint8_t qos) {
    if(!this->networkConnected || !this->config->enabled)
        return;

    xSemaphoreTake(mutex, portMAX_DELAY);

    /*if(!this->client.connected())
        this->client.connect();*/

    if(this->client.connected()) {
        if(addTopic)
            snprintf(this->topic.data(), this->topic.size(), "%s/%s", this->config->topic, subTopic);
        else
            snprintf(this->topic.data(), this->topic.size(), "%s", subTopic);

        if(this->config->enableRetain)
            retained = false;

        this->client.publish(this->topic.data(), qos, retained, payload);
        this->txCnt++;
    } else
        this->notConnectedCnt++;

    xSemaphoreGive(mutex);
    yield();
}

void PubMqtt::subscribe(const char *subTopic, uint8_t qos) {
    char topic[SettingMqtt::MqttMaxTopicLength + 20];
    snprintf(topic, (SettingMqtt::MqttMaxTopicLength + 20), "%s/%s", this->config->topic, subTopic);
    this->client.subscribe(topic, qos);
}

void PubMqtt::subscribeExtern(const char *subTopic, uint8_t qos) {
    char topic[SettingMqtt::MqttMaxTopicLength + 20];
    snprintf(topic, (SettingMqtt::MqttMaxTopicLength + 20), "%s", subTopic);
    this->client.subscribe(topic, qos);
}

void PubMqtt::unsubscribeExtern(const char *subTopic) {
    this->client.unsubscribe(subTopic);  // add as many topics as you like
}

void PubMqtt::sendDiscoveryConfig() {
    if(this->config->broker[0] != '\0') // broker configured
        this->discovery.sendConfig(this->deviceName, this->config->topic, this->config->json);
}

void PubMqtt::onNetworkConnectionChanged(bool connected) {
    this->networkConnected = connected;
    if(connected)
        this->client.connect();
    else
        this->client.disconnect();
}

void PubMqtt::onPayloadEvent(uint8_t cmd, Inverter *iv) {
    if(this->client.connected() && this->config->enabled) { // prevent overflow if MQTT broker is not reachable
        this->inverterData.onPayloadEvent(cmd, iv);
    }
}

void PubMqtt::alarmEvent(Inverter *iv) {
    this->inverterData.alarmEvent(iv);
}

void PubMqtt::onInveterStateChange(Inverter *iv, InverterStatus oldState, InverterStatus newState) {
    this->inverterData.onInveterStateChange(iv, oldState, newState);
}

void PubMqtt::setPowerLimitAck(Inverter *iv) {
    snprintf(this->subTopic.data(), this->subTopic.size(), "%s/%s", iv->name, "ack_pwr_limit");
    snprintf(this->val.data(), this->val.size(), "%.1f", iv->powerLimit[0]/10.0);
    publish(this->subTopic.data(), this->val.data(), true, true, QOS_2);
}

void PubMqtt::setLastWill() {
    size_t len = strlen(this->config->topic) + 6;
    if(nullptr != this->lwtTopic)
        delete[] this->lwtTopic;
    this->lwtTopic = new char[len];
    snprintf(this->lwtTopic, len, "%s/mqtt", this->config->topic);
    this->client.setWill(this->lwtTopic, QOS_0, true, "not connected");
}

void PubMqtt::setClientId(const char* devName) {
    if(strlen(this->config->clientId) > 0)
        snprintf(this->clientId, 24, "%s", this->config->clientId);
    else {
        snprintf(this->clientId, 24, "%s-", devName);
        uint8_t pos = strlen(this->clientId);
        uint8_t i = 9;
        while(pos < 24 && i < 16) {
            clientId[pos++] = WiFi.macAddress().substring(i, i+1).c_str()[0];
            i++;
        }
        this->clientId[pos] = '\0';
    }
    this->client.setClientId(this->clientId);
}

void PubMqtt::onConnect(bool sessionPreset) {
    this->disconnectReason = DisconnectReason::USER_OK;

    publish(this->lwtTopic, "connected", true, false);
    publish("version", VERSION_STRING, false);
    publish("device", this->deviceName.c_str(), false);
    publish("ip_addr", this->app->getIp().c_str(), true);

    snprintf(this->val.data(), this->val.size(), "ctrl/restart_ahoy");
    subscribe(this->val.data());

    for(uint8_t i = 0; i < this->sys->getNumInverters(); i++) {
        snprintf(this->val.data(), this->val.size(), "ctrl/limit/%d", i);
        subscribe(this->val.data(), QOS_2);
        snprintf(this->val.data(), this->val.size(), "ctrl/restart/%d", i);
        subscribe(this->val.data());
        snprintf(this->val.data(), this->val.size(), "ctrl/power/%d", i);
        subscribe(this->val.data());
    }
    snprintf(this->val.data(), this->val.size(), "ctrl/#");
    subscribe(this->val.data(), QOS_2);
    subscribe(SubscriptionSetTime);

    if(nullptr != this->connectionCb)
        (this->connectionCb)();
}
