//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "config/SettingMqtt.h"

SettingMqtt::SettingMqtt()
    : enabled {false}
    , broker {}
    , port {1883}
    , clientId {}
    , user {}
    , pwd {}
    , topic {}
    , json {false}
    , enableRetain {true} {}

const char* SettingMqtt::getKey() {
    constexpr static const char* const key = "mqtt";
    return key;
}

SettingChanges::SettingChange SettingMqtt::getChangeFlag() const { return SettingChange::Mqtt; }

void SettingMqtt::toJson(JsonObject obj, bool includePassword) {
    obj[F("en")]       = enabled;
    obj[F("broker")]   = broker;
    obj[F("port")]     = port;
    obj[F("clientId")] = clientId;
    obj[F("user")]     = user;
    if (includePassword)
        obj[F("pwd")] = pwd;
    obj[F("topic")]  = topic;
    obj[F("json")]   = json;
    obj[F("retain")] = enableRetain;
}

void SettingMqtt::fromJson(JsonObject obj, bool fromFile) {
    getVal<bool>(obj, F("en"), &this->enabled);
    getString(obj, F("broker"), this->broker);
    getVal<uint16_t>(obj, F("port"), &this->port);
    getString(obj, F("clientId"), this->clientId);
    getString(obj, F("user"), this->user);
    getString(obj, F("pwd"), this->pwd);
    getString(obj, F("topic"), this->topic);
    getVal<bool>(obj, F("json"), &this->json);
    getVal<bool>(obj, F("retain"), &this->enableRetain);

    cleanMqttTopic(this->topic);
}
