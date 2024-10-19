//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "SettingMqtt.h"

SettingMqtt::SettingMqtt()
    : port {1883}
    , json {false}
    , interval {0}
    , enableRetain {true}
{
    memset(this->broker, 0, MqttMaxAddressLength);
    memset(this->user, 0, MqttMaxUserLength);
    memset(this->pwd, 0, MqttMaxPasswordLength);
    snprintf(this->topic, MqttMaxTopicLength, "inverter");
    setDefaultDeviceName(this->clientId, MqttMaxClientIdLength);
}

const char* SettingMqtt::getKey() {
    constexpr static const char* const key = "mqtt";
    return key;
}

void SettingMqtt::toJson(JsonObject obj, bool includePassword) {
    obj[F("broker")] = broker;
    obj[F("port")] = port;
    obj[F("clientId")] = clientId;
    obj[F("user")] = user;
    if(includePassword)
        obj[F("pwd")] = pwd;
    obj[F("topic")] = topic;
    obj[F("json")] = json;
    obj[F("intvl")] = interval;
    obj[F("retain")] = enableRetain;
}

void SettingMqtt::fromJson(JsonObject obj) {
    getChar(obj, F("broker"), this->broker, MqttMaxAddressLength);
    getVal<uint16_t>(obj, F("port"), &this->port);
    getChar(obj, F("clientId"), this->clientId, MqttMaxClientIdLength);
    getChar(obj, F("user"), this->user, MqttMaxUserLength);
    getChar(obj, F("pwd"), this->pwd, MqttMaxPasswordLength);
    getChar(obj, F("topic"), this->topic, MqttMaxTopicLength);
    getVal<bool>(obj, F("json"), &this->json);
    getVal<uint16_t>(obj, F("intvl"), &this->interval);
    getVal<bool>(obj, F("retain"), &this->enableRetain);
}
