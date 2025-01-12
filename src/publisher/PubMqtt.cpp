//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "PubMqtt.h"

PubMqtt::PubMqtt(IApp* app, HmSystem* sys, uint32_t* utcTimestamp, uint32_t* uptime)
    : mClient {}
    , mCfgMqtt {nullptr}
    , mApp {app}
    , mSys {sys}
    , mUtcTimestamp {utcTimestamp}
    , mUptime {uptime}

    , mDevName {nullptr}
    , mVersion {nullptr}
    , SendIvData {app, sys, utcTimestamp, &this->mSendList}
    , mRxCnt {0}
    , mTxCnt {0}
    , mSubscriptionCb {nullptr}
    , mDiscovery {}
    , mLastAnyAvail {false}
    , mIntervalTimeout {1}
{
    #if defined(ESP32)
        mutex = xSemaphoreCreateBinaryStatic(&mutexBuffer);
        xSemaphoreGive(mutex);
    #else
        mutex = false;
    #endif

    mVal.fill(0);
    mTopic.fill(0);
    mSubTopic.fill(0);
    mClientId.fill(0);
    mLwtTopic.fill(0);
}

PubMqtt::~PubMqtt() {
    #if defined(ESP32)
    vSemaphoreDelete(mutex);
    #endif
}

void PubMqtt::setup(SettingMqtt* cfg, const char* devName, const char* version) {
    mCfgMqtt = cfg;
    mDevName = devName;
    mVersion = version;

    SendIvData.setup(cfg);
    SendIvData.setPublishFunc([this](const char *subTopic, const char *payload, bool retained, uint8_t qos) {
        publish(subTopic, payload, retained, true, qos);
    });

    snprintf(mLwtTopic.data(), mLwtTopic.size(), "%s/mqtt", mCfgMqtt->topic);

    if((strlen(mCfgMqtt->user) > 0) && (strlen(mCfgMqtt->pwd) > 0))
        mClient.setCredentials(mCfgMqtt->user, mCfgMqtt->pwd);

    if(strlen(mCfgMqtt->clientId) > 0)
        snprintf(mClientId.data(), mClientId.size(), "%s", mCfgMqtt->clientId);
    else {
        snprintf(mClientId.data(), mClientId.size(), "%s-", mDevName);
        uint8_t pos = strlen(mClientId.data());
        mClientId[pos++] = WiFi.macAddress().substring( 9, 10).c_str()[0];
        mClientId[pos++] = WiFi.macAddress().substring(10, 11).c_str()[0];
        mClientId[pos++] = WiFi.macAddress().substring(12, 13).c_str()[0];
        mClientId[pos++] = WiFi.macAddress().substring(13, 14).c_str()[0];
        mClientId[pos++] = WiFi.macAddress().substring(15, 16).c_str()[0];
        mClientId[pos++] = WiFi.macAddress().substring(16, 17).c_str()[0];
        mClientId[pos++] = '\0';
    }

    mClient.setClientId(mClientId.data());
    mClient.setServer(mCfgMqtt->broker, mCfgMqtt->port);
    mClient.setWill(mLwtTopic.data(), QOS_0, true, mqttStr[MQTT_STR_LWT_NOT_CONN]);
    mClient.onConnect(std::bind(&PubMqtt::onConnect, this, std::placeholders::_1));
    mClient.onDisconnect(std::bind(&PubMqtt::onDisconnect, this, std::placeholders::_1));
    mClient.onMessage(std::bind(&PubMqtt::onMessage, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3, std::placeholders::_4, std::placeholders::_5, std::placeholders::_6));
}

void PubMqtt::loop() {
    std::queue<PubMqttMessage> queue;
    xSemaphoreTake(mutex, portMAX_DELAY);
    queue.swap(mReceiveQueue);
    xSemaphoreGive(mutex);

    while (!queue.empty()) {
        PubMqttMessage *entry = &queue.front();
        handleMessage(entry->topic, entry->payload, entry->len, entry->index, entry->total);
        queue.pop();
    }

    SendIvData.loop();

    #if defined(ESP8266)
    mClient.loop();
    yield();
    #endif

    if(mDiscovery.running)
        discoveryConfigLoop();
}

void PubMqtt::tickerSecond() {
    if (mIntervalTimeout > 0)
        mIntervalTimeout--;

    if(mClient.disconnected()) {
        mClient.connect();
        return; // next try in a second
    }

    if(0 == mCfgMqtt->interval) // no fixed interval, publish once new data were received (from inverter)
        sendIvData();
    else { // send mqtt data in a fixed interval
        if(mIntervalTimeout == 0) {
            mIntervalTimeout = mCfgMqtt->interval;
            mSendList.push(sendListCmdIv(RealTimeRunData_Debug, NULL));
            sendIvData();
        }
    }

    sendAlarmData();
}

void PubMqtt::tickerMinute() {
    snprintf(mVal.data(), mVal.size(), "%u", (*mUptime));
    publish(subtopics[MQTT_UPTIME], mVal.data());
    publish(subtopics[MQTT_RSSI], String(WiFi.RSSI()).c_str());
    publish(subtopics[MQTT_FREE_HEAP], String(ESP.getFreeHeap()).c_str());
    #if defined(ESP32)
    snprintf(mVal.data(), mVal.size(), "%.2f", ah::readTemperature());
    publish(subtopics[MQTT_TEMP_SENS_C], mVal.data());
    #else
    publish(subtopics[MQTT_HEAP_FRAG], String(ESP.getHeapFragmentation()).c_str());
    #endif
}

bool PubMqtt::tickerSun(uint32_t sunrise, uint32_t sunset, int16_t offsM, int16_t offsE, bool isSunrise) {
    if (!mClient.connected())
        return false;

    publish(subtopics[MQTT_SUNRISE], String(sunrise).c_str(), true);
    publish(subtopics[MQTT_SUNSET], String(sunset).c_str(), true);
    publish(subtopics[MQTT_COMM_START], String(sunrise + offsM).c_str(), true);
    publish(subtopics[MQTT_COMM_STOP], String(sunset + offsE).c_str(), true);

    mSys->loopThroughInverters([this](Inverter* iv) {
        snprintf(mSubTopic.data(), mSubTopic.size(), "%s/dis_night_comm", iv->name);
        publish(mSubTopic.data(), ((iv->commEnabled) ? dict[STR_TRUE] : dict[STR_FALSE]), true);
    });

    snprintf(mSubTopic.data(), mSubTopic.size(), "comm_disabled");
    publish(mSubTopic.data(), (((*mUtcTimestamp > (sunset + offsE)) || (*mUtcTimestamp < (sunrise + offsM))) ? dict[STR_TRUE] : dict[STR_FALSE]), true);

    return true;
}

void PubMqtt::notAvailChanged(bool allNotAvail) {
    if(!allNotAvail)
        SendIvData.resetYieldDay();
}

bool PubMqtt::tickerComm(bool disabled) {
     if (!mClient.connected())
        return false;

    publish(subtopics[MQTT_COMM_DISABLED], ((disabled) ? dict[STR_TRUE] : dict[STR_FALSE]), true);
    publish(subtopics[MQTT_COMM_DIS_TS], String(*mUtcTimestamp).c_str(), true);

    return true;
}

void PubMqtt::tickerMidnight() {
    // set Total YieldDay to zero
    snprintf(mSubTopic.data(), mSubTopic.size(), "total/%s", fields[FLD_YD]);
    snprintf(mVal.data(), mVal.size(), "0");
    publish(mSubTopic.data(), mVal.data(), true);
}

void PubMqtt::payloadEventListener(uint8_t cmd, Inverter *iv) {
    if(mClient.connected()) { // prevent overflow if MQTT broker is not reachable but set
        if((0 == mCfgMqtt->interval) || (RealTimeRunData_Debug != cmd)) // no interval or no live data
            mSendList.push(sendListCmdIv(cmd, iv));
    }
}

void PubMqtt::alarmEvent(Inverter *iv) {
    this->sendAlarm.push(iv);
}

void PubMqtt::publish(const char *subTopic, const char *payload, bool retained, bool addTopic, uint8_t qos) {
    if(!mClient.connected())
        return;

    if(addTopic)
        snprintf(mTopic.data(), mTopic.size(), "%s/%s", mCfgMqtt->topic, subTopic);
    else
        snprintf(mTopic.data(), mTopic.size(), "%s", subTopic);

    if(!mCfgMqtt->enableRetain)
        retained = false;

    mClient.publish(mTopic.data(), qos, retained, payload);
    yield();
    mTxCnt++;
}

void PubMqtt::subscribe(const char *subTopic, uint8_t qos) {
    char topic[SettingMqtt::MqttMaxTopicLength + 20];
    snprintf(topic, (SettingMqtt::MqttMaxTopicLength + 20), "%s/%s", mCfgMqtt->topic, subTopic);
    mClient.subscribe(topic, qos);
}

void PubMqtt::setSubscriptionCb(SubscriptionCb cb) {
    mSubscriptionCb = cb;
}

void PubMqtt::sendDiscoveryConfig(void) {
    DPRINTLN(DBG_VERBOSE, F("sendMqttDiscoveryConfig"));
    mDiscovery.running  = true;
    mDiscovery.lastIvId = 0;
    mDiscovery.sub = 0;
    mDiscovery.foundIvCnt = 0;
}

void PubMqtt::setPowerLimitAck(Inverter *iv) {
    if (NULL != iv) {
        snprintf(mSubTopic.data(), mSubTopic.size(), "%s/%s", iv->name, subtopics[MQTT_ACK_PWR_LMT]);
        snprintf(mVal.data(), mVal.size(), "%.1f", iv->powerLimit[0]/10.0);
        publish(mSubTopic.data(), mVal.data(), true, true, QOS_2);
    }
}

void PubMqtt::onInveterStateChange(Inverter *iv, InverterStatus oldState, InverterStatus newState) {
    // if status changed from producing to not producing send last data immediately
    if (InverterStatus::WAS_PRODUCING == oldState)
        sendDataWasProducting(iv, RealTimeRunData_Debug);

    snprintf(mSubTopic.data(), mSubTopic.size(), "%s/available", iv->name);
    snprintf(mVal.data(), mVal.size(), "%d", (uint8_t)newState);
    publish(mSubTopic.data(), mVal.data(), true);
}

void PubMqtt::onConnect(bool sessionPreset) {
    DPRINTLN(DBG_INFO, F("MQTT connected"));

    publish(subtopics[MQTT_VERSION], mVersion, false);
    publish(subtopics[MQTT_DEVICE], mDevName, false);
    publish(subtopics[MQTT_IP_ADDR], mApp->getIp().c_str(), true);
    tickerMinute();
    publish(mLwtTopic.data(), mqttStr[MQTT_STR_LWT_CONN], true, false);

    snprintf(mVal.data(), mVal.size(), "ctrl/restart_ahoy");
    subscribe(mVal.data());

    for(uint8_t i = 0; i < mSys->getNumInverters(); i++) {
        snprintf(mVal.data(), mVal.size(), "ctrl/limit/%d", i);
        subscribe(mVal.data(), QOS_2);
        snprintf(mVal.data(), mVal.size(), "ctrl/restart/%d", i);
        subscribe(mVal.data());
        snprintf(mVal.data(), mVal.size(), "ctrl/power/%d", i);
        subscribe(mVal.data());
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
    mReceiveQueue.push(PubMqttMessage(topic, payload, len, index, total));
    xSemaphoreGive(mutex);

}

inline void PubMqtt::handleMessage(const char* topic, const uint8_t* payload, size_t len, size_t index, size_t total) {
    DPRINT(DBG_INFO, mqttStr[MQTT_STR_GOT_TOPIC]);
    DBGPRINTLN(String(topic));
    if(NULL == mSubscriptionCb)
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

    const char *p = topic + strlen(mCfgMqtt->topic);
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
    (mSubscriptionCb)(root);

    mRxCnt++;
}

void PubMqtt::discoveryConfigLoop(void) {
    DynamicJsonDocument doc(256);

    constexpr static uint8_t fldTotal[] = {FLD_PAC, FLD_YT, FLD_YD, FLD_PDC};

    String node_id = String(mDevName) + "_TOTAL";
    bool total = (mDiscovery.lastIvId == mSys->getNumInverters());

    Inverter *iv = mSys->findInverterById(mDiscovery.lastIvId);
    record_t *rec = nullptr;
    if (nullptr != iv) {
        rec = iv->getRecordStruct(RealTimeRunData_Debug);
        if(0 == mDiscovery.sub)
            mDiscovery.foundIvCnt++;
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

        doc[F("cu")] = F("http://") +  mApp->getIp();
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
            if (rec->assign[mDiscovery.sub].ch == CH0)
                snprintf(name.data(), name.size(), "%s", iv->getFieldName(mDiscovery.sub, rec));
            else
                snprintf(name.data(), name.size(), "CH%d_%s", rec->assign[mDiscovery.sub].ch, iv->getFieldName(mDiscovery.sub, rec));
            if (!mCfgMqtt->json)
                snprintf(topic.data(), name.size(), "/ch%d/%s", rec->assign[mDiscovery.sub].ch, iv->getFieldName(mDiscovery.sub, rec));
            else
                snprintf(topic.data(), name.size(), "/ch%d", rec->assign[mDiscovery.sub].ch);
            snprintf(uniq_id.data(), uniq_id.size(), "ch%d_%s", rec->assign[mDiscovery.sub].ch, iv->getFieldName(mDiscovery.sub, rec));

            devCls = getFieldDeviceClass(rec->assign[mDiscovery.sub].fieldId);
            stateCls = getFieldStateClass(rec->assign[mDiscovery.sub].fieldId);
        }
        else { // total values
            snprintf(name.data(), name.size(), "Total %s", fields[fldTotal[mDiscovery.sub]]);
            snprintf(topic.data(), topic.size(), "/%s", fields[fldTotal[mDiscovery.sub]]);
            snprintf(uniq_id.data(), uniq_id.size(), "total_%s", fields[fldTotal[mDiscovery.sub]]);
            devCls = getFieldDeviceClass(fldTotal[mDiscovery.sub]);
            stateCls = getFieldStateClass(fldTotal[mDiscovery.sub]);
        }

        DynamicJsonDocument doc2(512);
        constexpr static const char* unitTotal[] = {"W", "kWh", "Wh", "W"};
        doc2[F("name")] = String(name.data());

        if (mCfgMqtt->json) {
            if (total) {
                doc2[F("val_tpl")] = String("{{ value_json.") + fields[fldTotal[mDiscovery.sub]] + String(" }}");
                doc2[F("stat_t")] = String(mCfgMqtt->topic) + "/" + "total";
            }
            else {
                doc2[F("val_tpl")] = String("{{ value_json.") + iv->getFieldName(mDiscovery.sub, rec) + String(" }}");
                doc2[F("stat_t")] = String(mCfgMqtt->topic) + "/" + String(iv->name) + String(topic.data());
            }
        }
        else {
            doc2[F("stat_t")] = String(mCfgMqtt->topic) + "/" + ((!total) ? String(iv->name) : "total" ) + String(topic.data());
        }
        doc2[F("unit_of_meas")] = ((!total) ? (iv->getUnit(mDiscovery.sub, rec)) : (unitTotal[mDiscovery.sub]));
        doc2[F("uniq_id")] = ((!total) ? (String(iv->info.serial.u64, HEX)) : (node_id)) + "_" + uniq_id.data();
        doc2[F("dev")] = deviceObj;

        if (!(String(stateCls) == String("total_increasing")))
            doc2[F("exp_aft")] = MQTT_INTERVAL + 5;  // add 5 sec if connection is bad or ESP too slow @TODO: stimmt das wirklich als expire!?
        if (devCls != nullptr)
            doc2[F("dev_cla")] = String(devCls);
        if (stateCls != nullptr)
            doc2[F("stat_cla")] = String(stateCls);

        if (!total)
            snprintf(topic.data(), topic.size(), "%s/sensor/%s/ch%d_%s/config", MQTT_DISCOVERY_PREFIX, iv->name, rec->assign[mDiscovery.sub].ch, iv->getFieldName(mDiscovery.sub, rec));
        else // total values
            snprintf(topic.data(), topic.size(), "%s/sensor/%s/total_%s/config", MQTT_DISCOVERY_PREFIX, node_id.c_str(), fields[fldTotal[mDiscovery.sub]]);

        size_t size = measureJson(doc2) + 1;
        serializeJson(doc2, buf.data(), size);

        if(nullptr != rec) {
            if(FLD_EVT != rec->assign[mDiscovery.sub].fieldId)
                publish(topic.data(), buf.data(), true, false);
        } else if(total)
            publish(topic.data(), buf.data(), true, false);

        if(++mDiscovery.sub == ((!total) ? (rec->length) : 4)) {
            mDiscovery.sub = 0;
            checkDiscoveryEnd();
        }
    } else {
        mDiscovery.sub = 0;
        checkDiscoveryEnd();
    }

    yield();
}

void PubMqtt::checkDiscoveryEnd(void) {
    if(++mDiscovery.lastIvId == mSys->getNumInverters()) {
        // check if only one inverter was found, then don't create 'total' sensor
        if(mDiscovery.foundIvCnt == 1)
            mDiscovery.running = false;
    } else if(mDiscovery.lastIvId == (mSys->getNumInverters() + 1))
        mDiscovery.running = false;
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

    mSys->loopThroughInverters([this, &allAvail, &anyAvail, &changed](Inverter* iv) {
        if (iv->enableCommunication) {
            if (InverterStatus::OFF < iv->getStatus())
                anyAvail = true;
            else // inverter is enabled but not available
                allAvail = false;
        }
    });

    if(changed) {
        snprintf(mVal.data(), mVal.size(), "%d", ((allAvail) ? MQTT_STATUS_ONLINE : ((anyAvail) ? MQTT_STATUS_PARTIAL : MQTT_STATUS_OFFLINE)));
        publish("status", mVal.data(), true);
    }

    return anyAvail;
}

void PubMqtt::sendAlarmData() {
    Inverter *iv;
    uint32_t localTime = gTimezone.toLocal(*mUtcTimestamp);
    uint32_t lastMidnight = gTimezone.toUTC(localTime - (localTime % 86400));  // last midnight local time
    while(!this->sendAlarm.empty()) {

        iv = this->sendAlarm.front();
        if (iv->enableCommunication) {
            snprintf(mSubTopic.data(), mSubTopic.size(), "%s/alarm/cnt", iv->name);
            snprintf(mVal.data(), mVal.size(), "%d", iv->alarmCnt);
            publish(mSubTopic.data(), mVal.data(), false);

            for(uint8_t j = 0; j < 10; j++) {
                if(0 != iv->lastAlarm[j].code) {
                    snprintf(mSubTopic.data(), mSubTopic.size(), "%s/alarm/%d", iv->name, j);
                    snprintf(mVal.data(), mVal.size(), "{\"code\":%d,\"str\":\"%s\",\"start\":%d,\"end\":%d}",
                        iv->lastAlarm[j].code,
                        iv->getAlarmStr(iv->lastAlarm[j].code).c_str(),
                        iv->lastAlarm[j].start + lastMidnight,
                        iv->lastAlarm[j].end + lastMidnight);
                    publish(mSubTopic.data(), mVal.data(), false);
                    yield();
                }
            }
        }
        this->sendAlarm.pop();
    }
}

void PubMqtt::sendDataWasProducting(Inverter *iv, uint8_t curInfoCmd) {
    if (mCfgMqtt->json)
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

            snprintf(mSubTopic.data(), mSubTopic.size(), "%s/ch%d/%s", iv->name, rec->assign[i].ch, fields[rec->assign[i].fieldId]);
            snprintf(mVal.data(), mVal.size(), "%.3f", ah::round3(iv->getValue(i, rec)));
            publish(mSubTopic.data(), mVal.data(), retained);

            yield();
        }
    }
}

void PubMqtt::sendIvData() {
    bool anyAvail = processIvStatus();
    if (mLastAnyAvail != anyAvail)
        mSendList.push(sendListCmdIv(RealTimeRunData_Debug, NULL));  // makes sure that total values are calculated

    if(mSendList.empty())
        return;

    SendIvData.start();
    mLastAnyAvail = anyAvail;
}