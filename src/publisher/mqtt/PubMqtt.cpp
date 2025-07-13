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

    , connectionCb {connectionCb}
    , subscriptionCb {subscriptionCb}

    , networkConnected {false}

    , client {}
    , clientId {}
    , config {nullptr}
    , deviceName {}

    , lwtTopic {nullptr}
    , disconnectReason {DisconnectReason::USER_OK}

    , rxQueue {}
    , rxMutex {nullptr}
    , rxMutexBuffer {}

    , txQueue {}
    , txMutex {nullptr}
    , txMutexBuffer {}

    , rxCnt {0}
    , txCnt {0}
    , notConnectedCnt {0}
    , val {}
    , topic {}
    , subTopic {}

    , inverterData {app, sys, [this](const char *subTopic, const char *payload, bool retained, uint8_t qos) {
        publish(subTopic, payload, retained, true, qos);
    }}
    , discovery {app, sys, [this](const char *subTopic, const char *payload, bool retained, uint8_t qos) {
        publish(subTopic, payload, retained, false, qos);
    }}
{
    // Initialize the rxMutex for thread-safe access to the rxQueue
    rxMutex = xSemaphoreCreateBinaryStatic(&rxMutexBuffer);
    xSemaphoreGive(rxMutex);

    // Initialize the txMutex for thread-safe access to the txQueue
    txMutex = xSemaphoreCreateBinaryStatic(&txMutexBuffer);
    xSemaphoreGive(txMutex);
}

PubMqtt::~PubMqtt() {
    delete[] this->lwtTopic;
    vSemaphoreDelete(rxMutex);
    vSemaphoreDelete(txMutex);
}

void PubMqtt::setup(SettingMqtt* config, const std::string devName, uint16_t communicationInterval) {
    this->config = config;
    this->deviceName = devName;
    this->inverterData.setup(config->json, communicationInterval);

    if (!this->config->enabled)
        return; // MQTT is disabled

    setLastWill();
    setClientId();

    if((this->config->user.length() > 0) && (this->config->pwd.length() > 0))
        this->client.setCredentials(this->config->user.c_str(), this->config->pwd.c_str());

    if(!this->config->broker.empty()) {
        this->client.setServer(this->config->broker.c_str(), this->config->port);
        this->client.onConnect([this](bool sessionPreset) { onConnect(sessionPreset); });
        this->client.onDisconnect([this](DisconnectReason reason) {
        this->disconnectReason = reason;
        this->client.connect();
    });
    this->client.onMessage([this](const espMqttClientTypes::MessageProperties& properties, const char* topic, const uint8_t* payload, size_t len, size_t index, size_t total) {
        std::string payload_str(reinterpret_cast<const char*>(payload), len);
        xSemaphoreTake(rxMutex, portMAX_DELAY);
        this->rxQueue.push_back(rxPubMqttMessage(topic, std::move(payload_str), index, total));
        xSemaphoreGive(rxMutex);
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
}

void PubMqtt::loop() {
    if (!this->config->enabled) {
        return;
    }

    // handle rxMessages (subscriptions) asynchronously
    std::deque<rxPubMqttMessage> rxQ;
    xSemaphoreTake(rxMutex, portMAX_DELAY);
    if (!this->rxQueue.empty()) {
        rxQ.swap(this->rxQueue);
    }
    xSemaphoreGive(rxMutex);

    // process rxMessages
    while (!rxQ.empty()) {
        const rxPubMqttMessage &rxEntry = rxQ.front();

        if(nullptr != this->subscriptionCb) {
            (this->subscriptionCb)(rxEntry.topic, rxEntry.payload, rxEntry.index, rxEntry.total);
            this->rxCnt++;
        }

        rxQ.pop_front();
    }

    // handle txMessages asynchronously
    std::deque<txPubMqttMessage> txQ;

    xSemaphoreTake(txMutex, portMAX_DELAY);
    txQ.swap(this->txQueue);  // lokale Kopie, minimiert Blockzeit
    xSemaphoreGive(txMutex);

    // process txMessages
    while (!txQ.empty()) {
        txPubMqttMessage& txEntry = txQ.front();

        if (!this->networkConnected || !this->config->enabled) {
            this->notConnectedCnt++;
            txQ.pop_front();
            continue;
        }

        if (this->client.connected()) {
            this->client.publish(txEntry.topic.c_str(), txEntry.qos, txEntry.retain, txEntry.payload.c_str());
            this->txCnt++;
        } else {
            this->notConnectedCnt++;
        }

        txQ.pop_front();
    }

    // send inverter data
    this->inverterData.loop();
}

void PubMqtt::tickerSun(uint32_t sunrise, uint32_t sunset, int16_t offsM, int16_t offsE, bool isSunrise) {
    publish("sunrise", String(sunrise).c_str(), true);
    publish("sunset", String(sunset).c_str(), true);
    publish("comm_start", String(sunrise + offsM).c_str(), true);
    publish("comm_stop", String(sunset + offsE).c_str(), true);

    this->sys->loopThroughInverters([this](Inverter* iv) {
        snprintf(this->subTopic.data(), this->subTopic.size(), "%s/dis_night_comm", iv->name.c_str());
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

/**
 * @brief Publishes a message to an MQTT topic with specified priority and options.
 *
 * This function creates a PubMqttMessage and inserts it into the send queue based on the given priority:
 * - Priority 2 (High): Inserts at the front of the queue.
 * - Priority 1 (Middle): Inserts in the middle of the queue.
 * - Priority 0 (Low, default): Inserts at the back of the queue.
 *
 * The function is thread-safe and uses a mutex to protect access to the send queue.
 *
 * @param subTopic   The sub-topic to publish to (relative to the base topic).
 * @param payload    The message payload as a null-terminated string.
 * @param retained   If true, the message will be retained by the broker.
 * @param addTopic   If true, the base topic will be prepended to subTopic.
 * @param qos        Quality of Service level (0, 1, or 2).
 * @param priority   Message priority (0 = low, 1 = middle, 2 = high). Values above 2 are clamped to 2.
 */
void PubMqtt::publish(const char *subTopic, const char *payload, bool retained, bool addTopic, uint8_t qos, uint8_t priority) {
    if (priority > 2) priority = 2; // Begrenzen auf 0–2

    if(!this->config->enableRetain && this->config->topic.compare(this->lwtTopic) != 0)
        retained = false;  // ggf. Retain abschalten globa

    std::string fullTopic;
    if (addTopic)
        fullTopic = std::string(this->config->topic) + "/" + subTopic;
    else
        fullTopic = subTopic;

    txPubMqttMessage msg(std::move(fullTopic), payload, 0, 1, qos, retained);

    xSemaphoreTake(txMutex, portMAX_DELAY);

    switch (priority) {
        case 2: // High
            txQueue.push_front(std::move(msg));
            break;
        case 1: { // Middle
            auto mid = txQueue.begin() + txQueue.size() / 2;
            txQueue.insert(mid, std::move(msg));
            break;
        }
        case 0: // Low
        default:
            txQueue.push_back(std::move(msg));
            break;
    }

    xSemaphoreGive(txMutex);
}

void PubMqtt::subscribe(const std::string subTopic, uint8_t qos) {
    std::string topic = this->config->topic + "/" + subTopic;
    this->client.subscribe(topic.c_str(), qos);
}

void PubMqtt::subscribeExtern(const std::string subTopic, uint8_t qos) {
    this->client.subscribe(subTopic.c_str(), qos);
}

void PubMqtt::unsubscribeExtern(const std::string subTopic) {
    this->client.unsubscribe(subTopic.c_str());  // add as many topics as you like
}

void PubMqtt::sendDiscoveryConfig() {
    if(!this->config->broker.empty()) // broker configured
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
    snprintf(this->subTopic.data(), this->subTopic.size(), "%s/%s", iv->name.c_str(), "ack_pwr_limit");
    snprintf(this->val.data(), this->val.size(), "%.1f", iv->powerLimit[0]/10.0);
    publish(this->subTopic.data(), this->val.data(), true, true, QOS_2);
}

void PubMqtt::setLastWill() {
    size_t len = this->config->topic.length() + 6;
    if(nullptr != this->lwtTopic)
        delete[] this->lwtTopic;
    this->lwtTopic = new char[len];
    snprintf(this->lwtTopic, len, "%s/mqtt", this->config->topic.c_str());
    this->client.setWill(this->lwtTopic, QOS_0, true, "not connected");
}

void PubMqtt::setClientId() {
    if(this->config->clientId.length() > 0)
        snprintf(this->clientId, 24, "%s", this->config->clientId.c_str());
    else {
        snprintf(this->clientId, 24, "%s-", this->deviceName.c_str());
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

    // snprintf(this->val.data(), this->val.size(), "ctrl/restart_ahoy");
    // subscribe(this->val.data());

    // for(uint8_t i = 0; i < this->sys->getNumInverters(); i++) {
    //     snprintf(this->val.data(), this->val.size(), "ctrl/limit/%d", i);
    //     subscribe(this->val.data(), QOS_2);
    //     snprintf(this->val.data(), this->val.size(), "ctrl/restart/%d", i);
    //     subscribe(this->val.data());
    //     snprintf(this->val.data(), this->val.size(), "ctrl/power/%d", i);
    //     subscribe(this->val.data());
    // }
    snprintf(this->val.data(), this->val.size(), "ctrl/#");
    subscribe(this->val.data(), QOS_2);
    subscribe(SubscriptionSetTime);

    if(nullptr != this->connectionCb)
        (this->connectionCb)();
}
