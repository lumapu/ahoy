//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SETTING_MQTT_H__
#define __SETTING_MQTT_H__

#include "SettingBase.h"

#pragma once

class SettingMqtt : public SettingBase {
    public: /*types*/
        constexpr static uint8_t MqttMaxAddressLength = 65; // DNS name
        constexpr static uint8_t MqttMaxUserLength = 65;
        constexpr static uint8_t MqttMaxTopicLength = 65;
        constexpr static uint8_t MqttMaxPasswordLength = 65;
        constexpr static uint8_t MqttMaxClientIdLength = 24; // number of chars is limited to 23 up to v3.1 of MQTT

    public:
        SettingMqtt();
        virtual ~SettingMqtt() = default;

        const char* getKey() override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj) override;

    public:
        char broker[MqttMaxAddressLength];
        uint16_t port;
        char clientId[MqttMaxClientIdLength];
        char user[MqttMaxUserLength];
        char pwd[MqttMaxPasswordLength];
        char topic[MqttMaxTopicLength];
        bool json;
        uint16_t interval;
        bool enableRetain;

    private:
        constexpr static const char* const key = "mqtt";
};

#endif /*__SETTING_MQTT_H__*/
