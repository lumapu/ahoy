//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SETTINGMQTT_HPP__
    #define __SETTINGMQTT_HPP__

    #include "config/SettingBase.h"

class SettingMqtt : public SettingBase {
    public: /*types*/
        /*constexpr static uint8_t MqttMaxAddressLength = 65; // DNS name
        constexpr static uint8_t MqttMaxUserLength = 65;
        constexpr static uint8_t MqttMaxTopicLength = 65;
        constexpr static uint8_t MqttMaxPasswordLength = 65;
        constexpr static uint8_t MqttMaxClientIdLength = 24; // number of chars is limited to 23 up to v3.1 of MQTT
        */

    public:
        SettingMqtt();
        virtual ~SettingMqtt() = default;

        const char* getKey() override;
        SettingChange getChangeFlag() const override;
        void toJson(JsonObject obj, bool includePassword = false) override;
        void fromJson(JsonObject obj, bool fromFile) override;

    public:
        bool enabled;
        std::string broker;
        uint16_t port;
        std::string clientId;
        std::string user;
        std::string pwd;
        std::string topic;
        bool json;
        bool enableRetain;
};

#endif /*__SETTINGMQTT_HPP__*/
