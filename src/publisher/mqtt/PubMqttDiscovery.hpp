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

    public:
        PubMqttDiscovery(IApp* app, HmSystem* sys, PublishFunc publish);
        virtual ~PubMqttDiscovery() = default;

        void sendConfig(std::string devName, std::string mqttTopic, std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>& data);

    private:
        void sendTotalConfig(std::string devName, std::string mqttTopic, bool sendJson);
        const char* getFieldDeviceClass(uint8_t fieldId);
        const char* getFieldStateClass(uint8_t fieldId);

    private:
        IApp *app;
        HmSystem *sys;
        PublishFunc publish;
};


#endif /*ENABLE_MQTT*/
#endif /*__PUB_MQTT_DISCOVERY_HPP__*/