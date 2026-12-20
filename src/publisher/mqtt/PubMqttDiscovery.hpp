//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __PUBMQTTDISCOVERY_HPP__
    #define __PUBMQTTDISCOVERY_HPP__

    #include <functional>

    #include <ArduinoJson.h>

    #include "hm/HmSystem.hpp"

    #if defined(ENABLE_MQTT)

class PubMqttDiscovery {
    public: /*types*/
        using PublishFunc = std::function<bool(const char* subTopic, const char* payload, bool retained, uint8_t qos)>;

    private: /*types*/
        struct MapDevClass {
                AhoyLib::InverterField id;
                const char* cla;
        };

        static constexpr MapDevClass fieldClass[] = {{AhoyLib::InverterField::Voltage, "voltage"},
                                                     {AhoyLib::InverterField::Current, "current"},
                                                     {AhoyLib::InverterField::Power, "power"},
                                                     {AhoyLib::InverterField::PowerDc, "power"},
                                                     {AhoyLib::InverterField::YieldDay, "energy"},
                                                     {AhoyLib::InverterField::YieldTotal, "energy"},
                                                     {AhoyLib::InverterField::Voltage_1N, "voltage"},
                                                     {AhoyLib::InverterField::Voltage_2N, "voltage"},
                                                     {AhoyLib::InverterField::Voltage_3N, "voltage"},
                                                     {AhoyLib::InverterField::Voltage_12, "voltage"},
                                                     {AhoyLib::InverterField::Voltage_23, "voltage"},
                                                     {AhoyLib::InverterField::Voltage_31, "voltage"},
                                                     {AhoyLib::InverterField::Current_1, "current"},
                                                     {AhoyLib::InverterField::Current_2, "current"},
                                                     {AhoyLib::InverterField::Current_3, "current"},
                                                     {AhoyLib::InverterField::Frequency, "frequency"},
                                                     {AhoyLib::InverterField::Temperature, "temperature"},
                                                     {AhoyLib::InverterField::Powerfactor, "power_factor"},
                                                     {AhoyLib::InverterField::QAc, "reactive_power"},
                                                     {AhoyLib::InverterField::MaxPower, "power"},
                                                     {AhoyLib::InverterField::MaxTemperature, "temperature"},
                                                     {AhoyLib::InverterField::Rssi, "signal_strength"},
                                                     {AhoyLib::InverterField::RssiIv, "signal_strength"}};

    public:
        PubMqttDiscovery(IApp* app, HmSystem* sys, PublishFunc publish);
        virtual ~PubMqttDiscovery() = default;

        void sendConfig(const std::string devName, const std::string& mqttTopic,
                        std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>& data);

    private:
        void sendSystemConfig(const std::string& devName, const std::string& mqttTopic);
        void sendPowerLimitConfig(const std::string devName, const std::string& mqttTopic, Inverter* iv);
        void sendButtonConfig(Inverter* iv, const std::string& mqttTopic, const char* cmd, const char* payload);
        void sendSwitchConfig(Inverter* iv, const std::string& mqttTopic, const char* cmd);
        const char* fieldToDeviceClass(const AhoyLib::InverterField& field);
        void genJsonDev(JsonObject json, const char* name, const char* ids);

    private:
        IApp* app;
        HmSystem* sys;
        PublishFunc publish;
        std::string avtyTopic;
};

    #endif /*ENABLE_MQTT*/

#endif /*__PUBMQTTDISCOVERY_HPP__*/
