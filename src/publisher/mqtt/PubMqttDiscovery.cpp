//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_MQTT)
#include "PubMqttDiscovery.hpp"
#include "../../hm/HmInverter.hpp"
#include "../../hm/common/ParserHelper.hpp"

PubMqttDiscovery::PubMqttDiscovery(IApp* app, HmSystem* sys, PublishFunc publish)
    : app {app}
    , sys {sys}
    , publish {publish}
{
}

void PubMqttDiscovery::sendConfig(const std::string devName, const std::string& mqttTopic, std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>& data) {
    char buf[100];

    for(auto& [topic, point] : data) {
        if(topic.category == static_cast<uint8_t>(DataManagement::SubscriptionTopic::Category::InverterInfo))
            continue;

        bool isTotal = (topic.category == static_cast<uint8_t>(DataManagement::SubscriptionTopic::Category::InverterSum));
        StaticJsonDocument<768> doc;
        JsonObject obj = doc.to<JsonObject>();

        Inverter* iv = sys->findInverterById(topic.index);
        if((nullptr == iv) && !isTotal)
            continue;

        const char* cat = AhoyLib::ParserHelper::categoryToChar(static_cast<AhoyLib::InverterCategory>(topic.subCategory));
        const char* field = AhoyLib::ParserHelper::fieldToChar(static_cast<AhoyLib::InverterField>(topic.field));

        std::string node, ids, uniqueId, statNode;
        if(isTotal) {
            statNode= devName;
            node = devName +"-TOTAL";
            ids = node;
            uniqueId = devName + node + "_dtu_" + std::string(field);
        } else {
            statNode = iv->name;
            node = iv->name;
            snprintf(buf, 100, "%llx", iv->info.serial.u64);
            ids = buf;
            snprintf(buf, 100, "%llx_%s_%s", iv->info.serial.u64, cat, field);
            uniqueId = buf;
        }

        snprintf(buf, 100, "%s_%s", cat, field);
        obj["name"] = String(buf);

        snprintf(buf, 100, "%s/%s/%s/%s", mqttTopic.c_str(), statNode.c_str(), cat, field);
        obj["stat_t"] = String(buf);


        obj["uniq_id"] = uniqueId;
        obj["unit_of_meas"] = AhoyLib::ParserHelper::fieldUnitToChar(static_cast<AhoyLib::InverterField>(topic.field));
        obj["exp_aft"] = 86400; // 1 day // MQTT_INTERVAL + 5;
        obj["dev_cla"] = fieldToDeviceClass(static_cast<AhoyLib::InverterField>(topic.field));

        switch(static_cast<AhoyLib::InverterField>(topic.field)) {
            case AhoyLib::InverterField::YieldDay:
            case AhoyLib::InverterField::YieldTotal:
            obj["stat_cla"] = "total_increasing";
            break;

            default:
            obj["stat_cla"] = "measurement";
            break;
        }

        genJsonDev(obj.createNestedObject("dev"), node.c_str(), ids.c_str());

        String json;
        serializeJson(doc, json);

        snprintf(buf, 100, "%s/sensor/%s/%s_%s/config", MQTT_DISCOVERY_PREFIX, node.c_str(), cat, field);
        if(!publish(buf, json.c_str(), true, false))
            return; // tcp ip stack can't deliver messages (mostly bandwidth problem)

        yield();
    }

    this->sys->loopThroughInverters([this, devName, mqttTopic](Inverter* iv) {
        sendPowerLimitConfig(devName, mqttTopic, iv, true);  // slider
        sendPowerLimitConfig(devName, mqttTopic, iv, false); // box
        sendButtonConfig(iv, mqttTopic, "reboot", "1");
        sendSwitchConfig(iv, mqttTopic, "power");
    });
}

void PubMqttDiscovery::sendPowerLimitConfig(const std::string devName, const std::string& mqttTopic, Inverter* iv, bool slider) {
    if(nullptr == iv)
        return;

    char buf[128];
    StaticJsonDocument<768> doc;
    JsonObject obj = doc.to<JsonObject>();

    snprintf(buf, sizeof(buf), "%llx", iv->info.serial.u64);
    std::string ids = buf;

    obj["unit_of_meas"] = "%";
    obj["mode"] = (slider) ? "slider" : "box";
    obj["retain"] = false;

    snprintf(buf, sizeof(buf), "%s_power_limit_%s", iv->name.c_str(), obj["mode"].as<const char*>());
    obj["unique_id"] = String(buf);

    obj["name"] = iv->name + " active power control";

    snprintf(buf, sizeof(buf), "%s/%s/Status/ActivePowerControl", mqttTopic.c_str(), iv->name.c_str());
    obj["stat_t"] = String(buf);

    snprintf(buf, sizeof(buf), "%s/%s/control/limit", mqttTopic.c_str(), iv->name.c_str());
    obj["cmd_t"] = String(buf);

    obj["min"] = 0.0;
    obj["max"] = 100.0;
    obj["step"] = 0.1;

    genJsonDev(obj.createNestedObject("dev"), iv->name.c_str(), ids.c_str());

    String json;
    serializeJson(doc, json);

    snprintf(buf, sizeof(buf), "%s/number/%s/power_limit_%s/config", MQTT_DISCOVERY_PREFIX, iv->name.c_str(), obj["mode"].as<const char*>());
    publish(buf, json.c_str(), true, false);
}

void PubMqttDiscovery::sendButtonConfig(Inverter* iv, const std::string& mqttTopic, const char* cmd, const char* payload) {
    if(nullptr == iv)
        return;

    char buf[128];
    StaticJsonDocument<512> doc;
    JsonObject obj = doc.to<JsonObject>();

    snprintf(buf, sizeof(buf), "%llx", iv->info.serial.u64);
    std::string ids = buf;

    obj["retain"] = false;
    obj["payload_press"] = payload;

    snprintf(buf, sizeof(buf), "%s_button_%s", iv->name.c_str(), cmd);
    obj["unique_id"] = String(buf);
    obj["name"] = String(cmd);

    snprintf(buf, sizeof(buf), "%s/%s/control/%s", mqttTopic.c_str(), iv->name.c_str(), cmd);
    obj["cmd_t"] = String(buf);

    //snprintf(buf, sizeof(buf), "%s/%s/Ac/Power", mqttTopic.c_str(), iv->name.c_str());
    //obj["stat_t"] = String(buf);

    genJsonDev(obj.createNestedObject("dev"), iv->name.c_str(), ids.c_str());

    String json;
    serializeJson(doc, json);

    snprintf(buf, sizeof(buf), "%s/button/%s/%s/config", MQTT_DISCOVERY_PREFIX, iv->name.c_str(), cmd);
    publish(buf, json.c_str(), true, false);
}

void PubMqttDiscovery::sendSwitchConfig(Inverter* iv, const std::string& mqttTopic, const char* cmd) {
    if(nullptr == iv)
        return;

    char buf[128];
    StaticJsonDocument<512> doc;
    JsonObject obj = doc.to<JsonObject>();

    snprintf(buf, sizeof(buf), "%llx", iv->info.serial.u64);
    std::string ids = buf;

    obj["retain"] = false;
    obj["pl_on"] = "on";
    obj["pl_off"] = "off";

    snprintf(buf, sizeof(buf), "%s_sw_%s", iv->name.c_str(), cmd);
    obj["unique_id"] = String(buf);
    obj["name"] = String(cmd);

    snprintf(buf, sizeof(buf), "%s/%s/control/%s", mqttTopic.c_str(), iv->name.c_str(), cmd);
    obj["cmd_t"] = String(buf);

    //snprintf(buf, sizeof(buf), "%s/%s/Ac/Power", mqttTopic.c_str(), iv->name.c_str());
    //obj["stat_t"] = String(buf);

    genJsonDev(obj.createNestedObject("dev"), iv->name.c_str(), ids.c_str());

    String json;
    serializeJson(doc, json);

    snprintf(buf, sizeof(buf), "%s/switch/%s/%s/config", MQTT_DISCOVERY_PREFIX, iv->name.c_str(), cmd);
    publish(buf, json.c_str(), true, false);
}

void PubMqttDiscovery::genJsonDev(JsonObject json, const char* name, const char* ids) {
    json["ids"] = ids;
    json["name"] = name;
    json["mdl"] = name;
    json["mf"] = "Hoymiles";

    char buf[50];
    snprintf(buf, 50, "http://%s", this->app->getIp().c_str());
    json["cu"] = String(buf);
}

const char* PubMqttDiscovery::fieldToDeviceClass(const AhoyLib::InverterField& field) {
    for(const auto& fld : fieldClass) {
        if(static_cast<uint8_t>(fld.id) == static_cast<uint8_t>(field))
            return fld.cla;
    }
    return "na";
}

#endif // ENABLE_MQTT
