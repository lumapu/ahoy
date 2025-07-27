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

    , enabled {false}
    , networkConnected {false}

    , client {}
    , clientId {}
    , config {nullptr}
    , deviceName {}

    , lwtTopic {nullptr}
    , disconnectReason {DisconnectReason::USER_OK}

    , rxBuffer {}
    , txBuffer {}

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
    this->client.onConnect([this](bool sessionPreset) { onConnect(sessionPreset); });
    this->client.onDisconnect([this](DisconnectReason reason) {
        this->disconnectReason = reason;
        if(this->enabled)
            this->client.connect();
    });
    this->client.onMessage([this](const espMqttClientTypes::MessageProperties& properties, const char* topic, const uint8_t* payload, size_t len, size_t index, size_t total) {
        std::string payload_str(reinterpret_cast<const char*>(payload), len);
        this->rxBuffer.add(std::move(rxPubMqttMessage(topic, std::move(payload_str), index, total)));
    });
}

PubMqtt::~PubMqtt() {
    delete[] this->lwtTopic;
}

void PubMqtt::setup(const SettingMqtt& config, const std::string devName, uint16_t communicationInterval) {
    this->enabled = false; // interrupt loop calls until setup is done
    if(nullptr != this->config) // disconnect to avoid issues with re-setup
        this->client.disconnect();

    this->config = &config;
    this->deviceName = devName;

    if (!this->config->enabled) {
        Timer.resetTickerByName(TimerMinuteName);
        return; // MQTT is disabled
    }

    this->inverterData.setup(config.json, communicationInterval);

    if(this->config->broker.empty()) {
        this->enabled = false;
        return;
    }

    setLastWill();
    setClientId();

    if((this->config->user.length() > 0) && (this->config->pwd.length() > 0))
        this->client.setCredentials(this->config->user.c_str(), this->config->pwd.c_str());

    this->client.setServer(this->config->broker.c_str(), this->config->port);

    Timer.everyMin([this]() {
        snprintf(this->val.data(), this->val.size(), "%u", Timer.getUptime());
        publish("uptime", this->val.data());
        publish("wifi_rssi", String(WiFi.RSSI()).c_str());
        publish("free_heap", String(ESP.getFreeHeap()).c_str());
        snprintf(this->val.data(), this->val.size(), "%.2f", ah::readTemperature());
        publish("cpu_temp", this->val.data());
    }, TimerMinuteName);

    this->enabled = true; // enable MQTT after setup is done;
    this->client.connect();
}

void PubMqtt::loop() {
    if (!this->enabled)
        return;

    // stage inverter data
    this->inverterData.loop();

    // handle rxMessages (subscriptions) asynchronously
    auto [rxBuf, rxLostCnt] = this->rxBuffer.consume();
    if(!rxBuf.empty()) {
        for(const auto& rxEntry : rxBuf) {
            if(nullptr != this->subscriptionCb) {
                (this->subscriptionCb)(rxEntry.topic, rxEntry.payload, rxEntry.index, rxEntry.total);
                this->rxCnt++;
            }
        }
    }

    // handle txMessages asynchronously
    auto [txBuf, txLostCnt] = this->txBuffer.consume();
    if(!txBuf.empty()) {
        for(const auto& txEntry : txBuf) {
            if (!this->networkConnected || !this->enabled) {
                this->notConnectedCnt++;
                continue;
            }

            if (this->client.connected()) {
                this->client.publish(txEntry.topic.c_str(), txEntry.qos, txEntry.retain, txEntry.payload.c_str());
                this->txCnt++;
            } else
                this->notConnectedCnt++;
        }
    }
}

void PubMqtt::tickerSun(uint32_t sunrise, uint32_t sunset, int16_t offsM, int16_t offsE, bool isSunrise) {
    if(!this->enabled)
        return;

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
    if(!this->enabled)
        return;

    publish("comm_disabled", ((disabled) ? "true" : "false"), true);
    publish("comm_dis_ts", String(Timer.getTimestamp()).c_str(), true);
}

void PubMqtt::tickerMidnight() {
    if(!this->enabled)
        return;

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

void PubMqtt::publish(const char *subTopic, const char *payload, bool retained, bool addTopic, uint8_t qos, uint8_t priority) {
    if(!this->enabled)
        return;

    if (priority > 2) priority = 2; // Begrenzen auf 0–2

    if(!this->config->enableRetain && this->config->topic.compare(this->lwtTopic) != 0)
        retained = false;  // ggf. Retain abschalten global

    std::string fullTopic;
    if (addTopic)
        fullTopic = std::string(this->config->topic) + "/" + subTopic;
    else
        fullTopic = subTopic;

    txPubMqttMessage msg(std::move(fullTopic), payload, 0, 1, qos, retained);

    txBuffer.add(std::move(msg));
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
    if(!this->enabled)
        return;

    this->discovery.sendConfig(this->deviceName, this->config->topic, this->config->json);
}

void PubMqtt::onNetworkConnectionChanged(bool connected) {
    this->networkConnected = connected;
    if(connected & this->enabled)
        this->client.connect();
    else
        this->client.disconnect();
}

void PubMqtt::onPayloadEvent(uint8_t cmd, Inverter *iv) {
    if(this->client.connected() && this->enabled) { // prevent overflow if MQTT broker is not reachable
        this->inverterData.onPayloadEvent(cmd, iv);
    }
}

void PubMqtt::alarmEvent(Inverter *iv) {
    if(this->config->enabled)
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
