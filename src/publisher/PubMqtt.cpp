//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "PubMqtt.h"

PubMqtt::PubMqtt(IApp* app, HmSystem* sys, uint32_t* utcTimestamp, uint32_t* uptime)
    : client {}
    , config {nullptr}
    , app {app}
    , sys {sys}
    , utcTimestamp {utcTimestamp}
    , uptime {uptime}

    , devName {nullptr}
    , version {nullptr}
    , sendIvData {app, sys, utcTimestamp, &this->sendList}
    , rxCnt {0}
    , txCnt {0}
    , subscriptionCb {nullptr}
    , discovery {}
    , lastAnyAvail {false}
    , intervalTimeout {1}
    , val {}
    , topic {}
    , subTopic {}
    , clientId {}
    , lwtTopic {}

    , sendList {}
    , sendAlarm {}
    , receiveQueue {}
{
    #if defined(ESP32)
        mutex = xSemaphoreCreateBinaryStatic(&mutexBuffer);
        xSemaphoreGive(mutex);
    #else
        mutex = false;
    #endif
}

PubMqtt::~PubMqtt() {
    #if defined(ESP32)
    vSemaphoreDelete(mutex);
    #endif
}

void PubMqtt::setup(SettingMqtt* config, const char* devName, const char* version) {
    this->config = config;
    this->devName = devName;
    this->version = version;

    this->sendIvData.setup(config);
    this->sendIvData.setPublishFunc([this](const char *subTopic, const char *payload, bool retained, uint8_t qos) {
        publish(subTopic, payload, retained, true, qos);
    });

    snprintf(this->lwtTopic.data(), this->lwtTopic.size(), "%s/mqtt", this->config->topic);

    if((strlen(this->config->user) > 0) && (strlen(this->config->pwd) > 0))
        this->client.setCredentials(this->config->user, this->config->pwd);

    if(strlen(this->config->clientId) > 0)
        snprintf(this->clientId.data(), this->clientId.size(), "%s", this->config->clientId);
    else {
        snprintf(this->clientId.data(), this->clientId.size(), "%s-", this->devName);
        uint8_t pos = strlen(this->clientId.data());
        this->clientId[pos++] = WiFi.macAddress().substring( 9, 10).c_str()[0];
        this->clientId[pos++] = WiFi.macAddress().substring(10, 11).c_str()[0];
        this->clientId[pos++] = WiFi.macAddress().substring(12, 13).c_str()[0];
        this->clientId[pos++] = WiFi.macAddress().substring(13, 14).c_str()[0];
        this->clientId[pos++] = WiFi.macAddress().substring(15, 16).c_str()[0];
        this->clientId[pos++] = WiFi.macAddress().substring(16, 17).c_str()[0];
        this->clientId[pos++] = '\0';
    }

    this->client.setClientId(this->clientId.data());
    this->client.setServer(this->config->broker, this->config->port);
    this->client.setWill(this->lwtTopic.data(), QOS_0, true, mqttStr[MQTT_STR_LWT_NOT_CONN]);
    this->client.onConnect(std::bind(&PubMqtt::onConnect, this, std::placeholders::_1));
    this->client.onDisconnect(std::bind(&PubMqtt::onDisconnect, this, std::placeholders::_1));
    this->client.onMessage(std::bind(&PubMqtt::onMessage, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3, std::placeholders::_4, std::placeholders::_5, std::placeholders::_6));
}

void PubMqtt::loop() {
    std::queue<PubMqttMessage> queue;
    xSemaphoreTake(mutex, portMAX_DELAY);
    queue.swap(this->receiveQueue);
    xSemaphoreGive(mutex);

    while (!queue.empty()) {
        PubMqttMessage *entry = &queue.front();
        handleMessage(entry->topic, entry->payload, entry->len, entry->index, entry->total);
        queue.pop();
    }

    this->sendIvData.loop();

    #if defined(ESP8266)
    this->client.loop();
    yield();
    #endif

    if(this->discovery.running)
        discoveryConfigLoop();
}

void PubMqtt::tickerSecond() {
    if (this->intervalTimeout > 0)
        this->intervalTimeout--;

    if(this->client.disconnected()) {
        this->client.connect();
        return; // next try in a second
    }

    if(0 == this->config->interval) // no fixed interval, publish once new data were received (from inverter)
        sendInverterData();
    else { // send mqtt data in a fixed interval
        if(this->intervalTimeout == 0) {
            this->intervalTimeout = this->config->interval;
            this->sendList.push(sendListCmdIv(RealTimeRunData_Debug, NULL));
            sendInverterData();
        }
    }

    sendAlarmData();
}

void PubMqtt::tickerMinute() {
    snprintf(this->val.data(), this->val.size(), "%u", (*this->uptime));
    publish(subtopics[MQTT_UPTIME], this->val.data());
    publish(subtopics[MQTT_RSSI], String(WiFi.RSSI()).c_str());
    publish(subtopics[MQTT_FREE_HEAP], String(ESP.getFreeHeap()).c_str());
    #if defined(ESP32)
    snprintf(this->val.data(), this->val.size(), "%.2f", ah::readTemperature());
    publish(subtopics[MQTT_TEMP_SENS_C], this->val.data());
    #else
    publish(subtopics[MQTT_HEAP_FRAG], String(ESP.getHeapFragmentation()).c_str());
    #endif
}

bool PubMqtt::tickerSun(uint32_t sunrise, uint32_t sunset, int16_t offsM, int16_t offsE, bool isSunrise) {
    if (!this->client.connected())
        return false;

    publish(subtopics[MQTT_SUNRISE], String(sunrise).c_str(), true);
    publish(subtopics[MQTT_SUNSET], String(sunset).c_str(), true);
    publish(subtopics[MQTT_COMM_START], String(sunrise + offsM).c_str(), true);
    publish(subtopics[MQTT_COMM_STOP], String(sunset + offsE).c_str(), true);

    this->sys->loopThroughInverters([this](Inverter* iv) {
        snprintf(this->subTopic.data(), this->subTopic.size(), "%s/dis_night_comm", iv->name);
        publish(this->subTopic.data(), ((iv->commEnabled) ? dict[STR_TRUE] : dict[STR_FALSE]), true);
    });

    snprintf(this->subTopic.data(), this->subTopic.size(), "comm_disabled");
    publish(this->subTopic.data(), (((*this->utcTimestamp > (sunset + offsE)) || (*this->utcTimestamp < (sunrise + offsM))) ? dict[STR_TRUE] : dict[STR_FALSE]), true);

    return true;
}

void PubMqtt::notAvailChanged(bool allNotAvail) {
    if(!allNotAvail)
        this->sendIvData.resetYieldDay();
}

bool PubMqtt::tickerComm(bool disabled) {
     if (!this->client.connected())
        return false;

    publish(subtopics[MQTT_COMM_DISABLED], ((disabled) ? dict[STR_TRUE] : dict[STR_FALSE]), true);
    publish(subtopics[MQTT_COMM_DIS_TS], String(*this->utcTimestamp).c_str(), true);

    return true;
}

void PubMqtt::tickerMidnight() {
    // set Total YieldDay to zero
    snprintf(this->subTopic.data(), this->subTopic.size(), "total/%s", fields[FLD_YD]);
    snprintf(this->val.data(), this->val.size(), "0");
    publish(this->subTopic.data(), this->val.data(), true);
}

void PubMqtt::payloadEventListener(uint8_t cmd, Inverter *iv) {
    if(this->client.connected()) { // prevent overflow if MQTT broker is not reachable but set
        if((0 == this->config->interval) || (RealTimeRunData_Debug != cmd)) // no interval or no live data
            this->sendList.push(sendListCmdIv(cmd, iv));
    }
}

void PubMqtt::alarmEvent(Inverter *iv) {
    this->sendAlarm.push(iv);
}

void PubMqtt::publish(const char *subTopic, const char *payload, bool retained, bool addTopic, uint8_t qos) {
    if(!this->client.connected())
        return;

    if(addTopic)
        snprintf(this->topic.data(), this->topic.size(), "%s/%s", this->config->topic, subTopic);
    else
        snprintf(this->topic.data(), this->topic.size(), "%s", subTopic);

    if(!this->config->enableRetain)
        retained = false;

    this->client.publish(this->topic.data(), qos, retained, payload);
    yield();
    this->txCnt++;
}

void PubMqtt::subscribe(const char *subTopic, uint8_t qos) {
    char topic[SettingMqtt::MqttMaxTopicLength + 20];
    snprintf(topic, (SettingMqtt::MqttMaxTopicLength + 20), "%s/%s", this->config->topic, subTopic);
    this->client.subscribe(topic, qos);
}

void PubMqtt::setSubscriptionCb(SubscriptionCb cb) {
    this->subscriptionCb = cb;
}

void PubMqtt::sendDiscoveryConfig(void) {
    DPRINTLN(DBG_VERBOSE, F("sendMqttDiscoveryConfig"));
    this->discovery.running  = true;
    this->discovery.lastIvId = 0;
    this->discovery.sub = 0;
    this->discovery.foundIvCnt = 0;
}

void PubMqtt::setPowerLimitAck(Inverter *iv) {
    if (NULL != iv) {
        snprintf(this->subTopic.data(), this->subTopic.size(), "%s/%s", iv->name, subtopics[MQTT_ACK_PWR_LMT]);
        snprintf(this->val.data(), this->val.size(), "%.1f", iv->powerLimit[0]/10.0);
        publish(this->subTopic.data(), this->val.data(), true, true, QOS_2);
    }
}

void PubMqtt::onInveterStateChange(Inverter *iv, InverterStatus oldState, InverterStatus newState) {
    // if status changed from producing to not producing send last data immediately
    if (InverterStatus::WAS_PRODUCING == oldState)
        sendDataWasProducting(iv, RealTimeRunData_Debug);

    snprintf(this->subTopic.data(), this->subTopic.size(), "%s/available", iv->name);
    snprintf(this->val.data(), this->val.size(), "%d", (uint8_t)newState);
    publish(this->subTopic.data(), this->val.data(), true);
}

void PubMqtt::onConnect(bool sessionPreset) {
    DPRINTLN(DBG_INFO, F("MQTT connected"));

    publish(subtopics[MQTT_VERSION], this->version, false);
    publish(subtopics[MQTT_DEVICE], this->devName, false);
    publish(subtopics[MQTT_IP_ADDR], this->app->getIp().c_str(), true);
    tickerMinute();
    publish(this->lwtTopic.data(), mqttStr[MQTT_STR_LWT_CONN], true, false);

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
    subscribe(subscr[MQTT_SUBS_SET_TIME]);
}

void PubMqtt::onDisconnect(espMqttClientTypes::DisconnectReason reason) {
    DPRINT(DBG_INFO, F("MQTT disconnected, reason: "));
    switch (reason) {
        case espMqttClientTypes::DisconnectReason::TCP_DISCONNECTED:
            DBGPRINTLN(F("TCP disconnect"));
            break;
        case espMqttClientTypes::DisconnectReason::MQTT_UNACCEPTABLE_PROTOCOL_VERSION:
            DBGPRINTLN(F("wrong protocol version"));
            break;
        case espMqttClientTypes::DisconnectReason::MQTT_IDENTIFIER_REJECTED:
            DBGPRINTLN(F("identifier rejected"));
            break;
        case espMqttClientTypes::DisconnectReason::MQTT_SERVER_UNAVAILABLE:
            DBGPRINTLN(F("broker unavailable"));
            break;
        case espMqttClientTypes::DisconnectReason::MQTT_MALFORMED_CREDENTIALS:
            DBGPRINTLN(F("malformed credentials"));
            break;
        case espMqttClientTypes::DisconnectReason::MQTT_NOT_AUTHORIZED:
            DBGPRINTLN(F("not authorized"));
            break;
        default:
            DBGPRINTLN(F("unknown"));
    }
}

void PubMqtt::onMessage(const espMqttClientTypes::MessageProperties& properties, const char* topic, const uint8_t* payload, size_t len, size_t index, size_t total) {
    if(len == 0)
        return;

    xSemaphoreTake(mutex, portMAX_DELAY);
    this->receiveQueue.push(PubMqttMessage(topic, payload, len, index, total));
    xSemaphoreGive(mutex);

}

inline void PubMqtt::handleMessage(const char* topic, const uint8_t* payload, size_t len, size_t index, size_t total) {
    DPRINT(DBG_INFO, mqttStr[MQTT_STR_GOT_TOPIC]);
    DBGPRINTLN(String(topic));
    if(NULL == this->subscriptionCb)
        return;

    DynamicJsonDocument json(128);
    JsonObject root = json.to<JsonObject>();

    bool limitAbs = false;
    if(len > 0) {
        char *pyld = new char[len + 1];
        memcpy(pyld, payload, len);
        pyld[len] = '\0';
        if(NULL == strstr(topic, "limit"))
            root[F("val")] = atoi(pyld);
        else
            root[F("val")] = atof(pyld);

        if(pyld[len-1] == 'W')
            limitAbs = true;
        delete[] pyld;
    }

    const char *p = topic + strlen(this->config->topic);
    uint8_t pos = 0, elm = 0;
    char tmp[30];

    while(1) {
        if(('/' == p[pos]) || ('\0' == p[pos])) {
            memcpy(tmp, p, pos);
            tmp[pos] = '\0';
            switch(elm++) {
                case 1: root[F("path")] = String(tmp); break;
                case 2:
                    if(strncmp("limit", tmp, 5) == 0) {
                        if(limitAbs)
                            root[F("cmd")] = F("limit_nonpersistent_absolute");
                        else
                            root[F("cmd")] = F("limit_nonpersistent_relative");
                    } else
                        root[F("cmd")] = String(tmp);
                    break;
                case 3: root[F("id")] = atoi(tmp);   break;
                default: break;
            }
            if('\0' == p[pos])
                break;
            p = p + pos + 1;
            pos = 0;
        }
        pos++;
    }

    char out[128];
    serializeJson(root, out, 128);
    DPRINTLN(DBG_INFO, "json: " + String(out));
    (this->subscriptionCb)(root);

    this->rxCnt++;
}

void PubMqtt::discoveryConfigLoop(void) {
    DynamicJsonDocument doc(256);

    constexpr static uint8_t fldTotal[] = {FLD_PAC, FLD_YT, FLD_YD, FLD_PDC};

    String node_id = String(this->devName) + "_TOTAL";
    bool total = (this->discovery.lastIvId == this->sys->getNumInverters());

    Inverter *iv = this->sys->findInverterById(this->discovery.lastIvId);
    record_t *rec = nullptr;
    if (nullptr != iv) {
        rec = iv->getRecordStruct(RealTimeRunData_Debug);
        if(0 == this->discovery.sub)
            this->discovery.foundIvCnt++;
    }

    if ((nullptr != iv) || total) {
        if (!total) {
            doc[F("name")] = iv->name;
            doc[F("ids")] = String(iv->info.serial.u64, HEX);
            doc[F("mdl")] = iv->name;
        } else {
            doc[F("name")] = node_id;
            doc[F("ids")] = node_id;
            doc[F("mdl")] = node_id;
        }

        doc[F("cu")] = F("http://") +  this->app->getIp();
        doc[F("mf")] = F("Hoymiles");
        JsonObject deviceObj = doc.as<JsonObject>(); // deviceObj is only pointer!?

        std::array<char, 64> topic;
        std::array<char, 32> name;
        std::array<char, 32> uniq_id;
        std::array<char, 350> buf;
        topic.fill(0);
        name.fill(0);
        uniq_id.fill(0);
        buf.fill(0);
        const char *devCls, *stateCls;

        if (!total) {
            if (rec->assign[this->discovery.sub].ch == CH0)
                snprintf(name.data(), name.size(), "%s", iv->getFieldName(this->discovery.sub, rec));
            else
                snprintf(name.data(), name.size(), "CH%d_%s", rec->assign[this->discovery.sub].ch, iv->getFieldName(this->discovery.sub, rec));
            if (!this->config->json)
                snprintf(topic.data(), name.size(), "/ch%d/%s", rec->assign[this->discovery.sub].ch, iv->getFieldName(this->discovery.sub, rec));
            else
                snprintf(topic.data(), name.size(), "/ch%d", rec->assign[this->discovery.sub].ch);
            snprintf(uniq_id.data(), uniq_id.size(), "ch%d_%s", rec->assign[this->discovery.sub].ch, iv->getFieldName(this->discovery.sub, rec));

            devCls = getFieldDeviceClass(rec->assign[this->discovery.sub].fieldId);
            stateCls = getFieldStateClass(rec->assign[this->discovery.sub].fieldId);
        }
        else { // total values
            snprintf(name.data(), name.size(), "Total %s", fields[fldTotal[this->discovery.sub]]);
            snprintf(topic.data(), topic.size(), "/%s", fields[fldTotal[this->discovery.sub]]);
            snprintf(uniq_id.data(), uniq_id.size(), "total_%s", fields[fldTotal[this->discovery.sub]]);
            devCls = getFieldDeviceClass(fldTotal[this->discovery.sub]);
            stateCls = getFieldStateClass(fldTotal[this->discovery.sub]);
        }

        DynamicJsonDocument doc2(512);
        constexpr static const char* unitTotal[] = {"W", "kWh", "Wh", "W"};
        doc2[F("name")] = String(name.data());

        if (this->config->json) {
            if (total) {
                doc2[F("val_tpl")] = String("{{ value_json.") + fields[fldTotal[this->discovery.sub]] + String(" }}");
                doc2[F("stat_t")] = String(this->config->topic) + "/" + "total";
            }
            else {
                doc2[F("val_tpl")] = String("{{ value_json.") + iv->getFieldName(this->discovery.sub, rec) + String(" }}");
                doc2[F("stat_t")] = String(this->config->topic) + "/" + String(iv->name) + String(topic.data());
            }
        }
        else {
            doc2[F("stat_t")] = String(this->config->topic) + "/" + ((!total) ? String(iv->name) : "total" ) + String(topic.data());
        }
        doc2[F("unit_of_meas")] = ((!total) ? (iv->getUnit(this->discovery.sub, rec)) : (unitTotal[this->discovery.sub]));
        doc2[F("uniq_id")] = ((!total) ? (String(iv->info.serial.u64, HEX)) : (node_id)) + "_" + uniq_id.data();
        doc2[F("dev")] = deviceObj;

        if (!(String(stateCls) == String("total_increasing")))
            doc2[F("exp_aft")] = MQTT_INTERVAL + 5;  // add 5 sec if connection is bad or ESP too slow @TODO: stimmt das wirklich als expire!?
        if (devCls != nullptr)
            doc2[F("dev_cla")] = String(devCls);
        if (stateCls != nullptr)
            doc2[F("stat_cla")] = String(stateCls);

        if (!total)
            snprintf(topic.data(), topic.size(), "%s/sensor/%s/ch%d_%s/config", MQTT_DISCOVERY_PREFIX, iv->name, rec->assign[this->discovery.sub].ch, iv->getFieldName(this->discovery.sub, rec));
        else // total values
            snprintf(topic.data(), topic.size(), "%s/sensor/%s/total_%s/config", MQTT_DISCOVERY_PREFIX, node_id.c_str(), fields[fldTotal[this->discovery.sub]]);

        size_t size = measureJson(doc2) + 1;
        serializeJson(doc2, buf.data(), size);

        if(nullptr != rec) {
            if(FLD_EVT != rec->assign[this->discovery.sub].fieldId)
                publish(topic.data(), buf.data(), true, false);
        } else if(total)
            publish(topic.data(), buf.data(), true, false);

        if(++this->discovery.sub == ((!total) ? (rec->length) : 4)) {
            this->discovery.sub = 0;
            checkDiscoveryEnd();
        }
    } else {
        this->discovery.sub = 0;
        checkDiscoveryEnd();
    }

    yield();
}

void PubMqtt::checkDiscoveryEnd(void) {
    if(++this->discovery.lastIvId == this->sys->getNumInverters()) {
        // check if only one inverter was found, then don't create 'total' sensor
        if(this->discovery.foundIvCnt == 1)
            this->discovery.running = false;
    } else if(this->discovery.lastIvId == (this->sys->getNumInverters() + 1))
        this->discovery.running = false;
}

const char *PubMqtt::getFieldDeviceClass(uint8_t fieldId) {
    uint8_t pos = 0;
    for (; pos < DEVICE_CLS_ASSIGN_LIST_LEN; pos++) {
        if (deviceFieldAssignment[pos].fieldId == fieldId)
            break;
    }
    return (pos >= DEVICE_CLS_ASSIGN_LIST_LEN) ? NULL : deviceClasses[deviceFieldAssignment[pos].deviceClsId];
}

const char *PubMqtt::getFieldStateClass(uint8_t fieldId) {
    uint8_t pos = 0;
    for (; pos < DEVICE_CLS_ASSIGN_LIST_LEN; pos++) {
        if (deviceFieldAssignment[pos].fieldId == fieldId)
            break;
    }
    return (pos >= DEVICE_CLS_ASSIGN_LIST_LEN) ? NULL : stateClasses[deviceFieldAssignment[pos].stateClsId];
}

bool PubMqtt::processIvStatus() {
    // returns true if any inverter is available
    bool allAvail = true;   // shows if all enabled inverters are available
    bool anyAvail = false;  // shows if at least one enabled inverter is available
    bool changed = false;

    this->sys->loopThroughInverters([this, &allAvail, &anyAvail, &changed](Inverter* iv) {
        if (iv->enableCommunication) {
            if (InverterStatus::OFF < iv->getStatus())
                anyAvail = true;
            else // inverter is enabled but not available
                allAvail = false;
        }
    });

    if(changed) {
        snprintf(this->val.data(), this->val.size(), "%d", (uint8_t)((allAvail) ? Status::Online : ((anyAvail) ? Status::Partial : Status::Offline)));
        publish("status", this->val.data(), true);
    }

    return anyAvail;
}

void PubMqtt::sendAlarmData() {
    Inverter *iv;
    uint32_t localTime = gTimezone.toLocal(*this->utcTimestamp);
    uint32_t lastMidnight = gTimezone.toUTC(localTime - (localTime % 86400));  // last midnight local time
    while(!this->sendAlarm.empty()) {

        iv = this->sendAlarm.front();
        if (iv->enableCommunication) {
            snprintf(this->subTopic.data(), this->subTopic.size(), "%s/alarm/cnt", iv->name);
            snprintf(this->val.data(), this->val.size(), "%d", iv->alarmCnt);
            publish(this->subTopic.data(), this->val.data(), false);

            for(uint8_t j = 0; j < 10; j++) {
                if(0 != iv->lastAlarm[j].code) {
                    snprintf(this->subTopic.data(), this->subTopic.size(), "%s/alarm/%d", iv->name, j);
                    snprintf(this->val.data(), this->val.size(), "{\"code\":%d,\"str\":\"%s\",\"start\":%d,\"end\":%d}",
                        iv->lastAlarm[j].code,
                        iv->getAlarmStr(iv->lastAlarm[j].code).c_str(),
                        iv->lastAlarm[j].start + lastMidnight,
                        iv->lastAlarm[j].end + lastMidnight);
                    publish(this->subTopic.data(), this->val.data(), false);
                    yield();
                }
            }
        }
        this->sendAlarm.pop();
    }
}

void PubMqtt::sendDataWasProducting(Inverter *iv, uint8_t curInfoCmd) {
    if (this->config->json)
        return;

    record_t *rec = iv->getRecordStruct(curInfoCmd);
    if (rec->ts > 0) {
        for (uint8_t i = 0; i < rec->length; i++) {
            bool retained = false;
            if (curInfoCmd == RealTimeRunData_Debug) {
                switch (rec->assign[i].fieldId) {
                    case FLD_YT:
                    case FLD_YD:
                        retained = true;
                        break;
                }
            }

            snprintf(this->subTopic.data(), this->subTopic.size(), "%s/ch%d/%s", iv->name, rec->assign[i].ch, fields[rec->assign[i].fieldId]);
            snprintf(this->val.data(), this->val.size(), "%.3f", ah::round3(iv->getValue(i, rec)));
            publish(this->subTopic.data(), this->val.data(), retained);

            yield();
        }
    }
}

void PubMqtt::sendInverterData() {
    bool anyAvail = processIvStatus();
    if (this->lastAnyAvail != anyAvail)
        this->sendList.push(sendListCmdIv(RealTimeRunData_Debug, NULL));  // makes sure that total values are calculated

    if(this->sendList.empty())
        return;

    this->sendIvData.start();
    this->lastAnyAvail = anyAvail;
}