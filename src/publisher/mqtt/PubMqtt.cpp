//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_MQTT)

    #include "publisher/mqtt/PubMqtt.hpp"
    #include "version.h"
    #include "utils/Scheduler.hpp"
    #include "utils/mqttHelper.h"
    #if defined(ENABLE_COMPONENT_TIMER)
        #include <esp_timer.h>
    #endif /*ENABLE_COMPONENT_TIMER*/

    #include "hm/common/InverterDataFields.hpp"
    #include "hm/common/ParserHelper.hpp"

PubMqtt::PubMqtt(IApp* app, HmSystem* sys, SubscriptionCb subscriptionCb)
    : Component(Type::Mqtt)
    , app {app}
    , sys {sys}
    , idTimerMinute {Scheduler::InvalidTimerId}

    , subscriptionCb {subscriptionCb}
    , dataSubscriber {[this](std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data) {
        onDataUpdate(std::move(data));
    }}

    , enabled {false}
    , networkConnected {false}
    , lastReconnectAttempt {0}
    , reconnectRequested {true}

    , client {}
    , clientId {}
    , config {nullptr}
    , deviceName {}
    , lwtTopic {nullptr}
    , lwtPayload {"offline"}

    , disconnectReason {DisconnectReason::USER_OK}

    , rxBuffer {}
    , txQueue {}
    , txQueueMutex {xSemaphoreCreateMutex()}
    , txQueueNextPublish {0}
    , txPending {false}
    , rxPending {false}
    , connectPending {false}
    , disconnectPending {false}

    , rxCnt {0}
    , txCnt {0}
    , notConnectedCnt {0}
    , val {}
    , topic {}
    , subTopic {}
    , publishDelay {0, 0, 0}

    , inverterData {app, sys,
                    [this](const char* subTopic, const char* payload, bool retained, uint8_t qos) {
                        return publish(subTopic, payload, retained, true, qos);
                    }}
    , discovery {app, sys,
                 [this](const char* subTopic, const char* payload, bool retained, uint8_t qos) {
                     return publish(subTopic, payload, retained, false, qos);
                 }}
    , ownTopics {}
    , lastBootPending {true} //
{
    this->client.onConnect([this](bool sessionPreset) {
        // espMqttClientAsync callbacks run from the AsyncTCP context.
        // Do not execute Ahoy/Data/Scheduler work there; defer it to loop().
        (void)sessionPreset;
        this->connectPending.store(true, std::memory_order_release);
    });
    this->client.onDisconnect([this](DisconnectReason reason) {
        this->connectPending.store(false, std::memory_order_release);
        this->disconnectReason = reason;
        this->disconnectPending.store(true, std::memory_order_release);
    });
    this->client.onMessage([this](const espMqttClientTypes::MessageProperties& properties, const char* topic,
                                  const uint8_t* payload, size_t len, size_t index, size_t total) {
        std::string payload_str(reinterpret_cast<const char*>(payload), len);
        this->rxBuffer.add(std::move(rxPubMqttMessage(topic, std::move(payload_str), index, total)));
        this->rxPending.store(true, std::memory_order_release);
    });
}

PubMqtt::~PubMqtt() {
    if (nullptr != this->txQueueMutex) {
        vSemaphoreDelete(this->txQueueMutex);
        this->txQueueMutex = nullptr;
    }
}

void PubMqtt::setup(const SettingMqtt& config, const std::string devName, uint16_t communicationInterval) {
    this->enabled = false;         // interrupt loop calls until setup is done
    if (nullptr != this->config) { // disconnect to avoid issues with re-setup
        this->client.disconnect();
        removeOwnSubscriptions();
    }

    this->config     = &config;
    this->deviceName = devName;

    if (!this->config->enabled) {
        Timer.cancelTimer(this->idTimerMinute);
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

    this->reconnectRequested.store(true, std::memory_order_release);
}

uint32_t PubMqtt::loop() {
    if (!this->enabled)
        return 0;

    const uint32_t reconnectNow = millis();
    if (this->networkConnected && !this->client.connected()) {
        const bool requested = this->reconnectRequested.exchange(false, std::memory_order_acq_rel);
        if (requested || static_cast<uint32_t>(reconnectNow - this->lastReconnectAttempt) >= ReconnectIntervalMs) {
            this->lastReconnectAttempt = reconnectNow;
            this->notConnectedCnt++;
            this->client.connect();
        }
    }

    if (this->disconnectPending.exchange(false, std::memory_order_acq_rel)) {
        Timer.cancelTimer(this->idTimerMinute);
        Data.unsubscribe(&this->dataSubscriber);
        clearTxQueue();
    }

    if (this->connectPending.exchange(false, std::memory_order_acq_rel))
        onConnect(false);

    // stage inverter data
    this->inverterData.loop();

    const uint32_t now = millis();

    if (this->txPending.load(std::memory_order_acquire) && static_cast<int32_t>(now - this->txQueueNextPublish) >= 0)
        processTxQueue();

    // The MQTT callback signals RX work after adding it to the SwapBuffer.
    // exchange(false) also makes a message arriving during processing schedule
    // another consume pass instead of being lost.
    if (this->rxPending.exchange(false, std::memory_order_acq_rel)) {
        auto [rxBuf, rxLostCnt, rxOverflowCnt] = this->rxBuffer.consume();
        if (!rxBuf.empty()) {
            for (const auto& rxEntry : rxBuf) {
                for (auto& [topic, qos, cnt] : this->subscribedTopics) {
                    // if(topic == rxEntry.topic)
                    if (mqttHelper::matchTopic(topic, rxEntry.topic))
                        cnt++;
                }
                if (nullptr != this->subscriptionCb) {
                    (this->subscriptionCb)(rxEntry.topic, rxEntry.payload, rxEntry.index, rxEntry.total);
                    this->rxCnt++;
                }
            }
        }

        if (rxLostCnt || rxOverflowCnt)
            Log.warn(DebugPrint::Function::Mqtt, "rx buffer loss (%d mutex, %d overflow)", rxLostCnt, rxOverflowCnt);
    }

    return 0;
}

void PubMqtt::enqueueDataPublish(std::string&& topic, const char* payload, bool retained, bool addTopic, uint8_t qos) {
    if (nullptr == this->txQueueMutex || pdTRUE != xSemaphoreTake(this->txQueueMutex, pdMS_TO_TICKS(MutexTimeout))) {
        Log.warn(DebugPrint::Function::Mqtt, "tx queue mutex timeout while enqueueing");
        return;
    }

    // Measurement topics represent state. If the same topic is already
    // waiting, only the newest value is relevant.
    auto existing =
        std::find_if(this->txQueue.begin(), this->txQueue.end(), [&topic, addTopic](const TxQueueEntry& entry) {
            return (entry.addTopic == addTopic) && (entry.topic == topic);
        });

    if (existing != this->txQueue.end()) {
        existing->payload  = payload;
        existing->retained = retained;
        existing->qos      = qos;
    } else {
        if (this->txQueue.size() >= TxQueueMaxSize) {
            // Drop the oldest state update
            this->txQueue.pop_front();
        }

        this->txQueue.push_back({std::move(topic), payload, retained, addTopic, qos});
    }

    this->txPending.store(true, std::memory_order_release);
    xSemaphoreGive(this->txQueueMutex);
}

void PubMqtt::processTxQueue() {
    if (!this->enabled || !this->client.connected())
        return;

    const uint32_t now = millis();
    if (static_cast<int32_t>(now - this->txQueueNextPublish) < 0)
        return;

    if (nullptr == this->txQueueMutex || pdTRUE != xSemaphoreTake(this->txQueueMutex, pdMS_TO_TICKS(MutexTimeout))) {
        Log.warn(DebugPrint::Function::Mqtt, "tx queue mutex timeout while publishing");
        return;
    }

    if (this->txQueue.empty()) {
        this->txPending.store(false, std::memory_order_release);
        xSemaphoreGive(this->txQueueMutex);
        return;
    }

    TxQueueEntry entry = std::move(this->txQueue.front());
    this->txQueue.pop_front();
    this->txPending.store(!this->txQueue.empty(), std::memory_order_release);
    xSemaphoreGive(this->txQueueMutex);

    // Do not hold the queue mutex while calling into the MQTT client.
    // A failed/very slow QoS0 publish is not put back. A newer value for the
    // same topic will normally arrive and replace it, avoiding queue buildup.
    publish(entry.topic.c_str(), entry.payload.c_str(), entry.retained, entry.addTopic, entry.qos);
    this->txQueueNextPublish = millis() + TxQueuePublishPauseMs;
}

void PubMqtt::clearTxQueue() {
    if (nullptr == this->txQueueMutex || pdTRUE != xSemaphoreTake(this->txQueueMutex, pdMS_TO_TICKS(MutexTimeout))) {
        Log.warn(DebugPrint::Function::Mqtt, "tx queue mutex timeout while clearing");
        return;
    }

    this->txQueue.clear();
    this->txQueueNextPublish = 0;
    this->txPending.store(false, std::memory_order_release);
    xSemaphoreGive(this->txQueueMutex);
}

void PubMqtt::tickerSun(uint32_t sunrise, uint32_t sunset, int16_t offsM, int16_t offsE, bool isSunrise) {
    if (!this->enabled)
        return;

    #warning FIXME these messages appear on second trigger of the sun events, the first one is prior the mqtt connect!

    if (!publishMetric("sunrise", sunrise, true))
        return;
    if (!publishMetric("sunset", sunset, true))
        return;
    if (!publishMetric("comm_start", sunrise + offsM, true))
        return;
    if (!publishMetric("comm_stop", sunset + offsE, true))
        return;

    this->sys->loopThroughInverters([this](Inverter* iv) {
        snprintf(this->subTopic.data(), this->subTopic.size(), "%s/dis_night_comm", iv->name.c_str());
        publish(this->subTopic.data(), ((iv->commEnabled) ? "true" : "false"), true);
    });

    uint32_t timestamp = Timer.getTimestamp();
    publishWithDevName("comm_disabled",
                       (((timestamp > (sunset + offsE)) || (timestamp < (sunrise + offsM))) ? "true" : "false"), true);
}

void PubMqtt::tickerComm(bool disabled) {
    if (!this->enabled)
        return;

    snprintf(this->subTopic.data(), this->subTopic.size(), "%s/comm_disabled", deviceName.c_str());
    publish(this->subTopic.data(), ((disabled) ? "true" : "false"), true);

    snprintf(this->subTopic.data(), this->subTopic.size(), "%s/comm_dis_ts", deviceName.c_str());
    snprintf(this->val.data(), this->val.size(), "%u", Timer.getTimestamp());
    publish(this->subTopic.data(), this->val.data(), true);
}

bool PubMqtt::isConnected() const { return this->client.connected(); }

void PubMqtt::getInfos(std::function<void(bool connected, uint8_t reason, const uint32_t rx, const uint32_t tx,
                                          const uint32_t notConnected, const uint32_t publishDelay[])>
                           cb) const {
    cb(this->client.connected(), static_cast<uint8_t>(this->disconnectReason), this->rxCnt, this->txCnt,
       this->notConnectedCnt, this->publishDelay);
}

bool PubMqtt::publish(const char* subTopic, const char* payload, bool retained, bool addTopic, uint8_t qos) {
    // Do not hand messages to AsyncTCP while the broker is unavailable.
    if (!this->enabled || !this->client.connected())
        return false;

    std::string sTopic = subTopic;
    SettingBase::cleanMqttTopic(sTopic);

    if (!this->config->enableRetain && addTopic)
        retained = false;

    std::string fullTopic;
    if (addTopic)
        fullTopic = this->config->topic + "/" + sTopic;
    else
        fullTopic = sTopic;

    uint32_t time           = millis();
    const uint16_t packetId = this->client.publish(fullTopic.c_str(), qos, retained, payload);
    time                    = millis() - time;

    // espMqttClientAsync returns 0 if the publish could not be queued.
    if (packetId == 0)
        return false;

    if (time < 100)
        this->publishDelay[0]++;
    else if (time < 500)
        this->publishDelay[1]++;
    else
        this->publishDelay[2]++;
    this->txCnt++;

    if (time > 500)
        return (qos == QOS_0) ? false : true; // return false only for QoS0 if publish took too long

    return true;
}

bool PubMqtt::publishMetric(const char* suffix, uint32_t value, bool retained) {
    snprintf(this->val.data(), this->val.size(), "%u", value);
    snprintf(this->subTopic.data(), this->subTopic.size(), "%s/%s", this->deviceName.c_str(), suffix);
    return publish(this->subTopic.data(), this->val.data(), retained);
}

bool PubMqtt::publishWithDevName(const char* suffix, const char* payload, bool retained) {
    snprintf(this->subTopic.data(), this->subTopic.size(), "%s/%s", this->deviceName.c_str(), suffix);
    return publish(this->subTopic.data(), payload, retained);
}

bool PubMqtt::publishStaticWithDevName(const char* suffix, const char* payload) {
    // full topic + addTopic=false: bypasses the enableRetain override in publish()
    const std::string topic = this->config->topic + "/" + this->deviceName + "/" + suffix;
    return publish(topic.c_str(), payload, true, false);
}

void PubMqtt::subscribe(const std::string& subTopic, uint8_t qos) {
    std::string topic = this->config->topic + "/" + subTopic;
    if (!doesSubscriptionExist(topic, qos))
        this->subscribedTopics.emplace_back(std::make_tuple(topic, qos, 0));
    if (std::find(this->ownTopics.begin(), this->ownTopics.end(), topic) == this->ownTopics.end())
        this->ownTopics.push_back(topic);
    if (!this->client.connected())
        return;

    this->client.subscribe(topic.c_str(), qos);
}

void PubMqtt::subscribeExtern(const std::string& subTopic, uint8_t qos) {
    if (!doesSubscriptionExist(subTopic, qos))
        this->subscribedTopics.emplace_back(std::make_tuple(subTopic, qos, 0));

    if (!this->client.connected())
        return;

    this->client.subscribe(subTopic.c_str(), qos);
}

void PubMqtt::unsubscribeExtern(const std::string subTopic) {
    for (auto it = this->subscribedTopics.begin(); it != this->subscribedTopics.end();) {
        if (std::get<0>(*it) == subTopic)
            it = this->subscribedTopics.erase(it);
        else
            ++it;
    }

    if (this->client.connected())
        this->client.unsubscribe(subTopic.c_str());
}

void PubMqtt::removeOwnSubscriptions() {
    for (const auto& own : this->ownTopics) {
        this->subscribedTopics.erase(std::remove_if(this->subscribedTopics.begin(), this->subscribedTopics.end(),
                                                    [&own](const auto& entry) { return std::get<0>(entry) == own; }),
                                     this->subscribedTopics.end());
    }
    this->ownTopics.clear();
}

void PubMqtt::unsubscribeAll() {
    for (auto t : this->subscribedTopics) {
        this->client.unsubscribe(std::get<0>(t).c_str());
    }
    this->subscribedTopics.clear();
    this->ownTopics.clear();
}

bool PubMqtt::sendDiscoveryConfig() {
    if (!this->enabled)
        return false;
    if (!this->client.connected())
        return false;
    this->dataSubscriber.getAllData(
        [this](std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data) {
            this->discovery.sendConfig(this->deviceName, this->config->topic, data);
        });
    return true;
}

void PubMqtt::getSubscriptionList(JsonObject obj) {
    JsonArray arr = obj["subscription"].to<JsonArray>();
    for (const auto& [topic, qos, cnt] : this->subscribedTopics) {
        JsonObject sub = arr.add<JsonObject>();
        sub["topic"]   = topic.c_str();
        sub["qos"]     = qos;
        sub["cnt"]     = cnt;
    }
}

void PubMqtt::onNetworkConnectionChanged(bool connected) {
    this->networkConnected = connected;
    if (connected) {
        this->reconnectRequested.store(true, std::memory_order_release);
    } else {
        this->reconnectRequested.store(false, std::memory_order_release);
        Timer.cancelTimer(this->idTimerMinute);
        this->client.disconnect(true);
    }
}
void PubMqtt::setPowerLimitAck(Inverter* iv) {
    snprintf(this->subTopic.data(), this->subTopic.size(), "%s/%s", iv->name.c_str(), "ack_pwr_limit");
    snprintf(this->val.data(), this->val.size(), "%.1f", iv->powerLimitSetPoint.first / 10.0);
    publish(this->subTopic.data(), this->val.data(), true, true, QOS_2);
}

void PubMqtt::setLastWill() {
    if (nullptr != this->lwtTopic)
        delete[] this->lwtTopic;
    this->lwtTopic = new char[this->config->topic.length() + deviceName.length() + 10];
    sprintf(this->lwtTopic, "%s/%s/status", this->config->topic.c_str(), deviceName.c_str());
    this->client.setWill(this->lwtTopic, QOS_1, true, lwtPayload);
}

void PubMqtt::setClientId() {
    if (this->config->clientId.length() > 0)
        snprintf(this->clientId, 24, "%s", this->config->clientId.c_str());
    else {
        String mac = WiFi.macAddress();
        mac.replace(":", "");

        uint8_t devLen = static_cast<uint8_t>(this->deviceName.length());
        snprintf(this->clientId, 24, "%s-%s", this->deviceName.c_str(),
                 mac.substring(0, std::min(23 - devLen, 11)).c_str());
    }
    this->client.setClientId(this->clientId);
}

void PubMqtt::onConnect(bool sessionPreset) {
    this->disconnectReason = DisconnectReason::USER_OK;

    Data.subscribe(&this->dataSubscriber);

    publish(this->lwtTopic, "online", true, false, QOS_1);

    publishStaticWithDevName("version", VERSION_STRING);
    publishStaticWithDevName("ip_addr", this->app->getIp().c_str());

    const char* connectionType = (this->app->isWiredConnection()) ? "wired" : "wifi";
    publishStaticWithDevName("connection_type", connectionType);

    this->lastBootPending = true;
    publishLastBoot();

    this->sys->loopThroughInverters([this](Inverter* iv) {
        JsonDocument doc;
        JsonObject obj = doc.to<JsonObject>();

        obj["serial"]              = String(iv->info.serial.u64, HEX);
        obj["night_communication"] = !iv->disableNightCommunication;
        obj["restart_midnight"]    = iv->restartAtMidnight;

        JsonArray module = obj["modules"].to<JsonArray>();
        for (uint8_t i = 0; i < iv->info.numCh; i++) {
            JsonObject sub    = module.add<JsonObject>();
            sub["name"]       = iv->channelName[i].c_str();
            sub["max_power"]  = (uint16_t)iv->channelMaxPower[i];
            sub["yield_corr"] = (float)iv->yieldTotalCorrection[i];
        }

        serializeJson(obj, this->val.data(), this->val.size());
        snprintf(this->subTopic.data(), this->subTopic.size(), "%s/info", iv->name.c_str());
        publish(this->subTopic.data(), this->val.data());
    });

    Timer.cancelTimer(this->idTimerMinute);
    this->idTimerMinute = Timer.everyMin(
        [this]() {
            publishWithDevName("wifi_rssi", String(WiFi.RSSI()).c_str());

            JsonDocument doc;
            JsonObject obj             = doc.to<JsonObject>();
            JsonObject heap            = obj["heap"].to<JsonObject>();
            heap["free"]               = ESP.getFreeHeap();
            heap["free_min"]           = ESP.getMinFreeHeap();
            heap["free_max_blocksize"] = ESP.getMaxAllocHeap();

    #if defined(CONFIG_IDF_TARGET_ESP32S3)
            JsonObject psram            = obj["psram"].to<JsonObject>();
            psram["free"]               = ESP.getFreePsram();
            psram["free_min"]           = ESP.getMinFreePsram();
            psram["free_max_blocksize"] = ESP.getMaxAllocPsram();
    #endif

            serializeJson(obj, this->val.data(), this->val.size());
            publishWithDevName("memory", this->val.data());

            snprintf(this->val.data(), this->val.size(), "%.1f", ah::readTemperature());
            publishWithDevName("cpu_temp", this->val.data());

            // last_boot could not be sent on connect (e.g. NTP not synced yet)
            if (this->lastBootPending)
                publishLastBoot();
        },
        "Mqtt Minute");

    for (const auto& [topic, qos, cnt] : this->subscribedTopics) {
        this->client.subscribe(topic.c_str(), qos);
        Log.info(DebugPrint::Function::Mqtt, "subscribe topic: %s", topic.c_str());
    }

    this->dataSubscriber.getAllData();
}

void PubMqtt::publishLastBoot() {
    const uint32_t timestamp = Timer.getTimestamp();
    const uint32_t uptime    = Timer.getUptime();

    // only publish with a valid (NTP synced) time, otherwise retry every minute
    if ((timestamp <= PlausibleTimestamp) || (timestamp <= uptime))
        return;

    snprintf(this->val.data(), this->val.size(), "%u", timestamp - uptime);
    const std::string topic = this->config->topic + "/" + this->deviceName + "/last_boot";
    this->lastBootPending   = !publish(topic.c_str(), this->val.data(), true, false);
}

bool PubMqtt::doesSubscriptionExist(const std::string& topic, uint8_t qos) {
    return std::find_if(subscribedTopics.begin(), subscribedTopics.end(), [&](const auto& entry) {
               return std::get<0>(entry) == topic && std::get<1>(entry) == qos;
           }) != subscribedTopics.end();
}

void PubMqtt::onDataUpdate(std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data) {
    if (!this->client.connected() || !this->enabled)
        return;

    for (const auto& [topic, point] : data) {
        if (point.timestamp == 0) // invalid data, only used to fill data-class
            continue;

        if ((topic.field == static_cast<uint8_t>(AhoyLib::InverterField::RfHwVersion)) ||
            (topic.field == static_cast<uint8_t>(AhoyLib::InverterField::RfFwVersion)))
            continue;

        if (topic.category == static_cast<uint8_t>(DataManagement::SubscriptionTopic::Category::InverterInfo)) {
            Inverter* iv = sys->findInverterById(topic.index);
            if (nullptr == iv)
                continue;

            if (topic.field == static_cast<uint8_t>(HmSubCmd::AlarmData))
                this->inverterData.alarmEvent(iv);
            else
                this->inverterData.onPayloadEvent(topic.field, iv);

            continue;
        }

        std::string subtopic;
        if ((topic.category == static_cast<uint8_t>(DataManagement::SubscriptionTopic::Category::Inverter))) {
            Inverter* iv = sys->findInverterById(topic.index);
            if (nullptr == iv)
                continue;
            subtopic = iv->name + "/";
        } else
            subtopic = this->deviceName + "/";

        subtopic +=
            std::string(
                AhoyLib::ParserHelper::categoryToChar(static_cast<AhoyLib::InverterCategory>(topic.subCategory))) +
            "/" + std::string(AhoyLib::ParserHelper::fieldToChar(static_cast<AhoyLib::InverterField>(topic.field)));

        char payload[20];
        snprintf(payload, 20, "%g", ah::round3(point.value));

        if (topic.field == static_cast<uint8_t>(AhoyLib::InverterField::LastHeartbeat))
            snprintf(payload, 20, "%u", static_cast<unsigned>(point.timestamp));

        bool retained = false;
        if ((topic.field == static_cast<uint8_t>(AhoyLib::InverterField::YieldDay)) ||
            (topic.field == static_cast<uint8_t>(AhoyLib::InverterField::YieldTotal))) {
            retained = true;
        }

        uint8_t qos = QOS_0;
        if ((topic.field == static_cast<uint8_t>(AhoyLib::InverterField::ActivePowerControl)))
            qos = QOS_2;

        enqueueDataPublish(std::move(subtopic), payload, retained, true, qos);
    }
}

#endif /*ENABLE_MQTT*/
