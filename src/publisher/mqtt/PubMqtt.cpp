//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_MQTT)
#include "PubMqtt.hpp"
#include "../../version.h"
#include "../../utils/Scheduler.hpp"

PubMqtt::PubMqtt(IApp* app, HmSystem* sys, SubscriptionCb subscriptionCb)
    : Component(Type::Mqtt)
    , app {app}
    , sys {sys}

    , subscriptionCb {subscriptionCb}

    , enabled {false}
    , networkConnected {false}

    , client {}
    , clientId {}
    , config {nullptr}
    , deviceName {}
    , lwtTopic {nullptr}
    , lwtPayload {"offline"}

    , disconnectReason {DisconnectReason::USER_OK}

    , rxBuffer {}
    , txBuffer {}

    , rxCnt {0}
    , txCnt {0}
    , notConnectedCnt {0}
    , outdatedCnt {0}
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
    txBufferMutex = xSemaphoreCreateBinaryStatic(&txBufferMutexBuffer);
    xSemaphoreGive(txBufferMutex);

    this->client.onConnect([this](bool sessionPreset) { onConnect(sessionPreset); });
    this->client.onDisconnect([this](DisconnectReason reason) {
        this->disconnectReason = reason;
        Timer.resetTickerByType(Scheduler::Type::MqttMinute);
        if(this->enabled && this->networkConnected)
            this->client.connect();
    });
    this->client.onMessage([this](const espMqttClientTypes::MessageProperties& properties, const char* topic, const uint8_t* payload, size_t len, size_t index, size_t total) {
        std::string payload_str(reinterpret_cast<const char*>(payload), len);
        this->rxBuffer.add(std::move(rxPubMqttMessage(topic, std::move(payload_str), index, total)));
    });
    this->client.onPublish([this](const uint16_t id) {
        this->onPublishEvent(id);
    });
}

PubMqtt::~PubMqtt() {
    vSemaphoreDelete(txBufferMutex);
}

void PubMqtt::setup(const SettingMqtt& config, const std::string devName, uint16_t communicationInterval) {
    this->enabled = false; // interrupt loop calls until setup is done
    if (nullptr != this->config) // disconnect to avoid issues with re-setup
        this->client.disconnect();

    this->config = &config;
    this->deviceName = devName;

    if (!this->config->enabled) {
        Timer.resetTickerByType(Scheduler::Type::MqttMinute);
        return; // MQTT is disabled
    }

    this->inverterData.setup(config.json, communicationInterval);

    if (this->config->broker.empty()) {
        this->enabled = false;
        return;
    }

    setLastWill();
    setClientId();

    if ((this->config->user.length() > 0) && (this->config->pwd.length() > 0))
        this->client.setCredentials(this->config->user.c_str(), this->config->pwd.c_str());

    this->client.setServer(this->config->broker.c_str(), this->config->port);

    this->enabled = true; // enable MQTT after setup is done;

    if(this->networkConnected)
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
            for(auto& [topic, qos, cnt] : this->subscribedTopics) {
                if(topic == rxEntry.topic)
                    cnt++;
            }
            if(nullptr != this->subscriptionCb) {
                (this->subscriptionCb)(rxEntry.topic, rxEntry.payload, rxEntry.index, rxEntry.total);
                this->rxCnt++;
            }
        }
    }

    // handle txMessages asynchronously
    for (auto it = txBuffer.begin(); it != txBuffer.end(); ) {
        if (it->packetId == 0) {
            std::string topicCopy;
            std::string payloadCopy;
            uint8_t qosCopy = QOS_0;
            bool retainCopy = false;
            uint16_t packetId = 0;

            SemaphoreLock lock(txBufferMutex, MutexTimeout);
            if (lock) {
                topicCopy = it->topic;
                payloadCopy = it->payload;
                qosCopy = it->qos;
                retainCopy = it->retain;
            }
            lock.release();

            if(!topicCopy.empty())
                packetId = this->client.publish(topicCopy.c_str(), qosCopy, retainCopy, payloadCopy.c_str());

            if (packetId > 0) {
                this->txCnt++;
                if ((packetId == 1) && (qosCopy == QOS_0)) { // at most once - fire and forget
                    SemaphoreLock lock(txBufferMutex, MutexTimeout);
                    if(lock) {
                        if(it != txBuffer.end() && it->topic == topicCopy)
                            it = txBuffer.erase(it);
                    }
                    continue;
                } else {
                    SemaphoreLock lock(txBufferMutex, MutexTimeout);
                    if(lock)
                        it->packetId = packetId;
                }
            } else {
                if((!this->networkConnected) && (qosCopy == QOS_0)) { // delete all messages in outbox with QoS0 if network not connected
                    SemaphoreLock lock(txBufferMutex, MutexTimeout);
                    if(lock) {
                        if(it != txBuffer.end() && it->topic == topicCopy)
                            it = txBuffer.erase(it);
                    }
                }
                this->notConnectedCnt++;
                break;
            }
        }

        if (it->maxAge < millis() ) {
            it = txBuffer.erase(it);
            this->outdatedCnt++;
            continue;
        }
        ++it;
    }
}

void PubMqtt::tickerSun(uint32_t sunrise, uint32_t sunset, int16_t offsM, int16_t offsE, bool isSunrise) {
    if(!this->enabled)
        return;

    snprintf(this->val.data(), this->val.size(), "%u", sunrise);
    publish("sunrise", this->val.data(), true);

    snprintf(this->val.data(), this->val.size(), "%u", sunset);
    publish("sunset", this->val.data(), true);

    snprintf(this->val.data(), this->val.size(), "%u", sunrise + offsM);
    publish("comm_start", this->val.data(), true);

    snprintf(this->val.data(), this->val.size(), "%u", sunset + offsE);
    publish("comm_stop", this->val.data(), true);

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

    snprintf(this->val.data(), this->val.size(), "%u", Timer.getTimestamp());
    publish("comm_dis_ts", this->val.data(), true);
}

void PubMqtt::tickMidnightReset() {
    if(!this->enabled)
        return;

    // set Total YieldDay to zero
    snprintf(this->subTopic.data(), this->subTopic.size(), "total/%s", fields[FLD_YD]);
    snprintf(this->val.data(), this->val.size(), "0");
    publish(this->subTopic.data(), this->val.data(), true);
}

bool PubMqtt::isConnected() const {
    return this->client.connected();
}

void PubMqtt::getInfos(std::function<void(bool connected, uint8_t reason, const uint32_t rx, const uint32_t tx, const uint32_t notConnected, const uint32_t outdated)> cb) const {
    cb(this->client.connected(), static_cast<uint8_t>(this->disconnectReason), this->rxCnt, this->txCnt, this->notConnectedCnt, this->outdatedCnt);
}

void PubMqtt::publish(const char *subTopic, const char *payload, bool retained, bool addTopic, uint8_t qos) {
    if(!this->enabled)
        return;

    if((!this->config->enableRetain) && (this->config->topic != this->lwtTopic))
        retained = false;  // ggf. Retain abschalten global

    std::string fullTopic;
    if (addTopic)
        fullTopic = std::string(this->config->topic) + "/" + subTopic;
    else
        fullTopic = subTopic;
    std::string payloadStr(payload);
    txPubMqttMessage msg(std::move(fullTopic), payloadStr, 0, 1, qos, retained, 0, millis() + MaxAgePublishMessageMs);

    SemaphoreLock lock(txBufferMutex, MutexTimeout);
    if(lock)
        txBuffer.push_back(std::move(msg));
    lock.release();

    Log.debug(DebugPrint::Function::Mqtt, "publish: topic: %s", fullTopic.c_str());
}

void PubMqtt::onPublishEvent(const uint16_t packetId) {
    Log.debug(DebugPrint::Function::Mqtt, "onPublishEvent: packetId: %u", packetId);
    if (packetId == 0) return;

    SemaphoreLock lock(txBufferMutex, MutexTimeout);
    if(lock) {
        for (auto it = txBuffer.begin(); it != txBuffer.end(); ) {
            if (it->packetId == packetId) {
                Log.debug(DebugPrint::Function::Mqtt, "onPublishEvent: packetId: %u = %s", packetId, it->topic);
                it = txBuffer.erase(it);
                break;
            } else {
                ++it;
            }
        }
    }
}

void PubMqtt::subscribe(const std::string& subTopic, uint8_t qos) {
    std::string topic = this->config->topic + "/" + subTopic;
    if(!doesSubscriptionExist(topic, qos))
        this->subscribedTopics.emplace_back(std::make_tuple(topic, qos, 0));

    if(!this->client.connected())
        return;

    this->client.subscribe(topic.c_str(), qos);
}

void PubMqtt::subscribeExtern(const std::string& subTopic, uint8_t qos) {
    if(!doesSubscriptionExist(subTopic, qos))
        this->subscribedTopics.emplace_back(std::make_tuple(subTopic, qos, 0));

    if(!this->client.connected())
        return;

    this->client.subscribe(subTopic.c_str(), qos);
}

void PubMqtt::unsubscribeExtern(const std::string subTopic) {
    if(!this->client.connected())
        return;

    this->client.unsubscribe(subTopic.c_str());  // add as many topics as you like
    for(auto it = this->subscribedTopics.begin(); it != this->subscribedTopics.end(); ) {
        if(std::get<0>(*it) == subTopic)
            it = this->subscribedTopics.erase(it);
        else
            ++it;
    }
}

void PubMqtt::sendDiscoveryConfig() {
    if(!this->enabled)
        return;

    this->discovery.sendConfig(this->deviceName, this->config->topic, this->config->json);
}

void PubMqtt::getSubscriptionList(JsonObject obj) {
    JsonArray arr = obj.createNestedArray("subscription");
    for(const auto& [topic, qos, cnt] : this->subscribedTopics) {
        JsonObject sub = arr.createNestedObject();
        sub["topic"] = topic.c_str();
        sub["qos"] = qos;
        sub["cnt"] = cnt;
    }
}

void PubMqtt::onNetworkConnectionChanged(bool connected) {
    this->networkConnected = connected;
    if(connected && this->enabled)
        this->client.connect();
    else {
        Timer.resetTickerByType(Scheduler::Type::MqttMinute);
        this->client.disconnect();
    }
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
    if(nullptr != this->lwtTopic)
        delete[] this->lwtTopic;
    this->lwtTopic = new char[this->config->topic.length() + 8];
    sprintf(this->lwtTopic, "%s/status", this->config->topic.c_str());
    this->client.setWill(this->lwtTopic, QOS_1, true, lwtPayload);
}

void PubMqtt::setClientId() {
    if(this->config->clientId.length() > 0)
        snprintf(this->clientId, 24, "%s", this->config->clientId.c_str());
    else {
        String mac = WiFi.macAddress();
        mac.replace(":", "");

        uint8_t devLen = static_cast<uint8_t>(this->deviceName.length());
        snprintf(this->clientId, 24, "%s-%s", this->deviceName.c_str(), mac.substring(0, std::min(23-devLen, 11)).c_str());
    }
    this->client.setClientId(this->clientId);
}

void PubMqtt::onConnect(bool sessionPreset) {
    this->disconnectReason = DisconnectReason::USER_OK;

    publish(this->lwtTopic, "online", true, false, QOS_1);
    publish("version", VERSION_STRING, false);
    publish("device", this->deviceName.c_str(), false);
    publish("ip_addr", this->app->getIp().c_str(), true);

    snprintf(this->val.data(), this->val.size(), "ctrl/#");
    subscribe(this->val.data(), QOS_2);
    subscribe(SubscriptionSetTime);

    Timer.everyMin([this]() {
        snprintf(this->val.data(), this->val.size(), "%u", Timer.getUptime());
        publish("uptime", this->val.data());

        snprintf(this->val.data(), this->val.size(), "%d", WiFi.RSSI());
        publish("wifi_rssi", this->val.data());

        snprintf(this->val.data(), this->val.size(), "%u", ESP.getFreeHeap());
        publish("free_heap", this->val.data());

        snprintf(this->val.data(), this->val.size(), "%.2f", ah::readTemperature());
        publish("cpu_temp", this->val.data());
    }, Scheduler::Type::MqttMinute);

    for(const auto& [topic, qos, cnt] : this->subscribedTopics) {
        this->client.subscribe(topic.c_str(), qos);
        Log.info("subscribe topic: %s", topic.c_str());
    }
}

bool PubMqtt::doesSubscriptionExist(const std::string& topic, uint8_t qos) {
    return std::find_if(subscribedTopics.begin(), subscribedTopics.end(),
        [&](const auto& entry) {
            return std::get<0>(entry) == topic && std::get<1>(entry) == qos;
        }) != subscribedTopics.end();
}

#endif // ENABLE_MQTT
