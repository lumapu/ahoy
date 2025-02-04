//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "PubMqtt.hpp"

PubMqtt::PubMqtt(IApp* app, HmSystem* sys, uint32_t* utcTimestamp, uint32_t* uptime, SubscriptionCb subscriptionCb, ConnectionCb connectionCb)
    : app {app}
    , sys {sys}
    , utcTimestamp {utcTimestamp}
    , uptime {uptime}

    , subscriptionCb {subscriptionCb}
    , connectionCb {connectionCb}

    , client {}
    , config {nullptr}
    , deviceName {}
    , ahoyVersion {}

    , lwtTopic {nullptr}
    , disconnectReason {DisconnectReason::USER_OK}
    , receiveQueue {}
    , rxCnt {0}
    , txCnt {0}
    , val {}
    , topic {}
    , subTopic {}

    , mutex {nullptr}
    , mutexBuffer {}

    , inverterData {app, sys, utcTimestamp, [this](const char *subTopic, const char *payload, bool retained, uint8_t qos) {
        publish(subTopic, payload, retained, true, qos);
    }}
    , discovery {app, sys, [this](const char *subTopic, const char *payload, bool retained, uint8_t qos) {
        publish(subTopic, payload, retained, true, qos);
    }}
{
    mutex = xSemaphoreCreateBinaryStatic(&mutexBuffer);
    xSemaphoreGive(mutex);
}

PubMqtt::~PubMqtt() {
    delete[] this->lwtTopic;
    vSemaphoreDelete(mutex);
}

void PubMqtt::setup(SettingMqtt* config, const char* devName, const char* version, uint8_t communicationInterval) {
    this->config = config;
    this->deviceName = String(devName);
    this->ahoyVersion = String(version);

    this->inverterData.setup(config->json, communicationInterval);

    setLastWill();
    setClientId(devName);

    if((strlen(this->config->user) > 0) && (strlen(this->config->pwd) > 0))
        this->client.setCredentials(this->config->user, this->config->pwd);

    this->client.setServer(this->config->broker, this->config->port);
    this->client.onConnect([this](bool sessionPreset) { onConnect(sessionPreset); });
    this->client.onDisconnect([this](DisconnectReason reason) {
        this->disconnectReason = reason;
    });
    this->client.onMessage([this](const espMqttClientTypes::MessageProperties& properties, const char* topic, const uint8_t* payload, size_t len, size_t index, size_t total) {
        if (len == 0) {
            DPRINT(DBG_DEBUG, String("MQTT-topic: "));
            DPRINT(DBG_DEBUG, String(topic));
            DPRINTLN(DBG_DEBUG, String(" is empty."));
            return;
        }
        xSemaphoreTake(mutex, portMAX_DELAY);
        this->receiveQueue.push(PubMqttMessage(topic, payload, len, index, total));
        xSemaphoreGive(mutex);
    });
}

void PubMqtt::loop() {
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

void PubMqtt::tickerSecond() {
    if(this->client.disconnected()) {
        this->client.connect();
        return; // next try in a second
    }
}

void PubMqtt::tickerMinute() {
    snprintf(this->val.data(), this->val.size(), "%u", (*this->uptime));
    publish("uptime", this->val.data());
    publish("wifi_rssi", String(WiFi.RSSI()).c_str());
    publish("free_heap", String(ESP.getFreeHeap()).c_str());
    snprintf(this->val.data(), this->val.size(), "%.2f", ah::readTemperature());
    publish("cpu_temp", this->val.data());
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

    snprintf(this->subTopic.data(), this->subTopic.size(), "comm_disabled");
    publish(this->subTopic.data(), (((*this->utcTimestamp > (sunset + offsE)) || (*this->utcTimestamp < (sunrise + offsM))) ? "true" : "false"), true);
}

void PubMqtt::tickerComm(bool disabled) {
    publish("comm_disabled", ((disabled) ? "true" : "false"), true);
    publish("comm_dis_ts", String(*this->utcTimestamp).c_str(), true);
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

PubMqtt::DisconnectReason PubMqtt::getDisconnectReason() {
    return this->disconnectReason;
}

void PubMqtt::publish(const char *subTopic, const char *payload, bool retained, bool addTopic, uint8_t qos) {
    xSemaphoreTake(mutex, portMAX_DELAY);
    if(!this->client.connected())
        this->client.connect();

    if(addTopic)
        snprintf(this->topic.data(), this->topic.size(), "%s/%s", this->config->topic, subTopic);
    else
        snprintf(this->topic.data(), this->topic.size(), "%s", subTopic);

    if(!this->config->enableRetain)
        retained = false;

    this->client.publish(this->topic.data(), qos, retained, payload);
    this->txCnt++;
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
    this->discovery.sendConfig(this->deviceName, this->config->topic, this->config->json);
}

void PubMqtt::payloadEventListener(uint8_t cmd, Inverter *iv) {
    if(this->client.connected()) { // prevent overflow if MQTT broker is not reachable
        this->inverterData.payloadEventListener(cmd, iv);
    }
}

void PubMqtt::alarmEvent(Inverter *iv) {
    this->inverterData.alarmEvent(iv);
}

void PubMqtt::onInveterStateChange(Inverter *iv, InverterStatus oldState, InverterStatus newState) {
    if (InverterStatus::WAS_PRODUCING == oldState)
        this->inverterData.wasProducing(iv);

    snprintf(this->subTopic.data(), this->subTopic.size(), "%s/available", iv->name);
    snprintf(this->val.data(), this->val.size(), "%d", (uint8_t)newState);
    publish(this->subTopic.data(), this->val.data(), true);
}

void PubMqtt::setPowerLimitAck(Inverter *iv) {
    snprintf(this->subTopic.data(), this->subTopic.size(), "%s/%s", iv->name, "ack_pwr_limit");
    snprintf(this->val.data(), this->val.size(), "%.1f", iv->powerLimit[0]/10.0);
    publish(this->subTopic.data(), this->val.data(), true, true, QOS_2);
}

void PubMqtt::resetYieldDayStore() {
    this->inverterData.resetYieldDayStore();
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
    char clientId[24]; // number of chars is limited to 23 up to v3.1 of MQTT
    if(strlen(this->config->clientId) > 0)
        snprintf(clientId, 24, "%s", this->config->clientId);
    else {
        snprintf(clientId, 24, "%s-", devName);
        uint8_t pos = strlen(clientId);
        uint8_t i = 9;
        while(pos < 24 && i < 16) {
            clientId[pos++] = WiFi.macAddress().substring(i, i+1).c_str()[0];
            i++;
        }
        clientId[pos] = '\0';
    }
    this->client.setClientId(clientId);
}

void PubMqtt::onConnect(bool sessionPreset) {
    this->disconnectReason = DisconnectReason::USER_OK;

    publish(this->lwtTopic, "connected", true, false);
    publish("version", this->ahoyVersion.c_str(), false);
    publish("device", this->deviceName.c_str(), false);
    publish("ip_addr", this->app->getIp().c_str(), true);
    tickerMinute();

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
    subscribe(subscriptionSetTime);

    if(nullptr != this->connectionCb)
        (this->connectionCb)();
}