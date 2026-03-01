//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __PUB_MQTT_DISCOVERY_HPP__
#define __PUB_MQTT_DISCOVERY_HPP__

#include <functional>

#include <ArduinoJson.h>

#include "../../hm/HmSystem.hpp"

#if defined(ENABLE_MQTT)

class PubMqttDiscovery {
    public: /*types*/
        using PublishFunc = std::function<bool(const char *subTopic, const char *payload, bool retained, uint8_t qos)>;

    private: /*types*/
        struct MapDevClass {
            AhoyLib::InverterField id;
            const char* cla;
        };

        static constexpr MapDevClass fieldClass[] = {
            { AhoyLib::InverterField::Voltage, "voltage" },
            { AhoyLib::InverterField::Current, "current" },
            { AhoyLib::InverterField::Power, "power" },
            { AhoyLib::InverterField::YieldDay, "energy" },
            { AhoyLib::InverterField::YieldTotal, "energy" },
            { AhoyLib::InverterField::Voltage_1N, "voltage" },
            { AhoyLib::InverterField::Voltage_2N, "voltage" },
            { AhoyLib::InverterField::Voltage_3N, "voltage" },
            { AhoyLib::InverterField::Voltage_12, "voltage" },
            { AhoyLib::InverterField::Voltage_23, "voltage" },
            { AhoyLib::InverterField::Voltage_31, "voltage" },
            { AhoyLib::InverterField::Current_1, "current" },
            { AhoyLib::InverterField::Current_2, "Current" },
            { AhoyLib::InverterField::Current_3, "current" },
            { AhoyLib::InverterField::Frequency, "frequency" },
            { AhoyLib::InverterField::Temperature, "temperature" },
            { AhoyLib::InverterField::Powerfactor, "power_factor" },
            { AhoyLib::InverterField::Efficiency, "efficiency" },
            { AhoyLib::InverterField::Irradiation, "percent" },
            { AhoyLib::InverterField::MaxPower, "power" },
            { AhoyLib::InverterField::MaxTemperature, "temperature" }
        };

    public:
        PubMqttDiscovery(IApp* app, HmSystem* sys, PublishFunc publish);
        virtual ~PubMqttDiscovery() = default;

        void sendConfig(std::string devName, std::string mqttTopic, std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>& data);

    private:
        void sendTotalConfig(std::string devName, std::string mqttTopic, bool sendJson);
        const char* getFieldDeviceClass(uint8_t fieldId);
        const char* getFieldStateClass(uint8_t fieldId);


        const char* fieldToDeviceClass(const AhoyLib::InverterField& field);

    private:
        IApp *app;
        HmSystem *sys;
        PublishFunc publish;
};


#endif /*ENABLE_MQTT*/
#endif /*__PUB_MQTT_DISCOVERY_HPP__*/