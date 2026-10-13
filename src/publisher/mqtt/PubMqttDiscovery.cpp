//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_MQTT)
    #include "publisher/mqtt/PubMqttDiscovery.hpp"
    #include "version.h"
    #include "hm/HmInverter.hpp"
    #include "hm/common/ParserHelper.hpp"

PubMqttDiscovery::PubMqttDiscovery(IApp* app, HmSystem* sys, PublishFunc publish)
    : app {app}
    , sys {sys}
    , publish {publish}
    , avtyTopic {} //
{}

void PubMqttDiscovery::sendConfig(const std::string devName, const std::string& mqttTopic,
                                  std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>& data) {
    char buf[100];

    // LWT topic of PubMqtt (<topic>/<devName>/status, retained online/offline)
    this->avtyTopic = mqttTopic + "/" + devName + "/status";

    for (auto& [topic, point] : data) {
        if (topic.category == static_cast<uint8_t>(DataManagement::SubscriptionTopic::Category::InverterInfo))
            continue;

        if ((topic.field == static_cast<uint8_t>(AhoyLib::InverterField::RfHwVersion)) ||
            (topic.field == static_cast<uint8_t>(AhoyLib::InverterField::RfFwVersion)))
            continue;

        bool isTotal =
            (topic.category == static_cast<uint8_t>(DataManagement::SubscriptionTopic::Category::InverterSum));
        JsonDocument doc;
        JsonObject obj = doc.to<JsonObject>();

        Inverter* iv = sys->findInverterById(topic.index);
        if ((nullptr == iv) && !isTotal)
            continue;

        const char* cat =
            AhoyLib::ParserHelper::categoryToChar(static_cast<AhoyLib::InverterCategory>(topic.subCategory));
        const char* field = AhoyLib::ParserHelper::fieldToChar(static_cast<AhoyLib::InverterField>(topic.field));

        std::string node, ids, uniqueId, statNode;
        if (isTotal) {
            statNode = devName;
            node     = devName + "-TOTAL";
            ids      = node;
            uniqueId = devName + node + "_dtu_" + std::string(field);
        } else {
            statNode = iv->name;
            node     = iv->name;
            snprintf(buf, 100, "%llx", iv->info.serial.u64);
            ids = buf;
            snprintf(buf, 100, "%llx_%s_%s", iv->info.serial.u64, cat, field);
            uniqueId = buf;
        }

        snprintf(buf, 100, "%s_%s", cat, field);
        if (topic.field == static_cast<uint8_t>(AhoyLib::InverterField::Rssi))
            obj["name"] = "DTU RX RSSI";
        else if (topic.field == static_cast<uint8_t>(AhoyLib::InverterField::RssiIv))
            obj["name"] = "Inverter RX RSSI";
        else
            obj["name"] = String(buf);

        snprintf(buf, 100, "%s/%s/%s/%s", mqttTopic.c_str(), statNode.c_str(), cat, field);
        obj["stat_t"] = String(buf);

        obj["uniq_id"]      = uniqueId;
        obj["unit_of_meas"] = AhoyLib::ParserHelper::fieldUnitToChar(static_cast<AhoyLib::InverterField>(topic.field));
        obj["exp_aft"]      = 86400; // 1 day // MQTT_INTERVAL + 5;

        const char* deviceClass = fieldToDeviceClass(static_cast<AhoyLib::InverterField>(topic.field));
        if (nullptr != deviceClass)
            obj["dev_cla"] = deviceClass;

        switch (static_cast<AhoyLib::InverterField>(topic.field)) {
            case AhoyLib::InverterField::YieldDay:
            case AhoyLib::InverterField::YieldTotal:
                obj["stat_cla"] = "total_increasing";
                break;

            default:
                obj["stat_cla"] = "measurement";
                break;
        }

        if (topic.field == static_cast<uint8_t>(AhoyLib::InverterField::LastHeartbeat)) {
            obj.remove("unit_of_meas");
            obj.remove("stat_cla");
            obj["dev_cla"] = "timestamp";
            obj["val_tpl"] = "{{ value | int | as_datetime }}";
        }

        obj["avty_t"]  = this->avtyTopic;
        JsonObject dev = obj["dev"].to<JsonObject>();
        genJsonDev(dev, node.c_str(), ids.c_str());
        if (isTotal) {
            dev["mf"]  = "AhoyDTU";
            dev["mdl"] = "AhoyDTU";
            dev["sw"]  = VERSION_STRING;
        }

        String json;
        serializeJson(doc, json);

        snprintf(buf, 100, "%s/sensor/%s/%s_%s/config", MQTT_DISCOVERY_PREFIX, node.c_str(), cat, field);
        if (!publish(buf, json.c_str(), true, false))
            return; // tcp ip stack can't deliver messages (mostly bandwidth problem)

        yield();
    }

    sendSystemConfig(devName, mqttTopic);

    this->sys->loopThroughInverters([this, devName, mqttTopic](Inverter* iv) {
        sendPowerLimitConfig(devName, mqttTopic, iv, true);  // slider
        sendPowerLimitConfig(devName, mqttTopic, iv, false); // box
        sendButtonConfig(iv, mqttTopic, "restart", "1");
        sendSwitchConfig(iv, mqttTopic, "power");
    });
}

void PubMqttDiscovery::sendSystemConfig(const std::string& devName, const std::string& mqttTopic) {
    struct SystemSensor {
            const char* id;
            const char* name;
            const char* stateTopic;
            const char* unit;
            const char* deviceClass;
            const char* stateClass;
            const char* valueTemplate;
    };

    static constexpr SystemSensor sensors[] = {
        {"last_boot", "Last Boot", "last_boot", nullptr, "timestamp", nullptr, "{{ as_datetime(value) }}"},
        {"conn_type", "Connection Type", "connection_type", nullptr, nullptr, nullptr, nullptr},
        {"wifi_rssi", "WiFi Signal", "wifi_rssi", "dBm", "signal_strength", "measurement", nullptr},
        {"cpu_temp", "CPU Temperature", "cpu_temp", "°C", "temperature", "measurement", nullptr},
        {"heap_free", "Free Heap", "memory", "B", "data_size", "measurement", "{{ value_json.heap.free }}"},
        {"heap_free_min", "Minimum Free Heap", "memory", "B", "data_size", "measurement",
         "{{ value_json.heap.free_min }}"},
        {"heap_max_block", "Largest Free Heap Block", "memory", "B", "data_size", "measurement",
         "{{ value_json.heap.free_max_blocksize }}"},
        {"version", "Version", "version", nullptr, nullptr, nullptr, nullptr},
        {"ip_addr", "IP Address", "ip_addr", nullptr, nullptr, nullptr, nullptr}};

    const std::string node = devName + "-TOTAL";
    char buf[160];

    for (const auto& sensor : sensors) {
        JsonDocument doc;
        JsonObject obj = doc.to<JsonObject>();

        obj["name"] = sensor.name;
        snprintf(buf, sizeof(buf), "%s/%s/%s", mqttTopic.c_str(), devName.c_str(), sensor.stateTopic);
        obj["stat_t"] = String(buf);

        snprintf(buf, sizeof(buf), "%s_%s", node.c_str(), sensor.id);
        obj["uniq_id"] = String(buf);
        obj["ent_cat"] = "diagnostic";

        if (sensor.unit)
            obj["unit_of_meas"] = sensor.unit;
        if (sensor.deviceClass)
            obj["dev_cla"] = sensor.deviceClass;
        if (sensor.stateClass)
            obj["stat_cla"] = sensor.stateClass;
        if (sensor.valueTemplate)
            obj["val_tpl"] = sensor.valueTemplate;

        obj["avty_t"]  = this->avtyTopic;
        JsonObject dev = obj["dev"].to<JsonObject>();
        genJsonDev(dev, node.c_str(), node.c_str());
        dev["mf"]  = "AhoyDTU";
        dev["mdl"] = "AhoyDTU";
        dev["sw"]  = VERSION_STRING;

        String json;
        serializeJson(doc, json);

        snprintf(buf, sizeof(buf), "%s/sensor/%s/system_%s/config", MQTT_DISCOVERY_PREFIX, node.c_str(), sensor.id);
        if (!publish(buf, json.c_str(), true, false))
            return;
        yield();
    }
}

void PubMqttDiscovery::sendPowerLimitConfig(const std::string devName, const std::string& mqttTopic, Inverter* iv,
                                            bool slider) {
    if (nullptr == iv)
        return;

    char buf[128];
    JsonDocument doc;
    JsonObject obj = doc.to<JsonObject>();

    snprintf(buf, sizeof(buf), "%llx", iv->info.serial.u64);
    std::string ids = buf;

    obj["unit_of_meas"] = "%";
    obj["mode"]         = (slider) ? "slider" : "box";
    obj["retain"]       = false;

    snprintf(buf, sizeof(buf), "%s_power_limit_%s", iv->name.c_str(), obj["mode"].as<const char*>());
    obj["unique_id"] = String(buf);

    obj["name"] = iv->name + " active power control";

    snprintf(buf, sizeof(buf), "%s/%s/Status/ActivePowerControl", mqttTopic.c_str(), iv->name.c_str());
    obj["stat_t"] = String(buf);

    snprintf(buf, sizeof(buf), "%s/%s/ctrl/limit", mqttTopic.c_str(), iv->name.c_str());
    obj["cmd_t"] = String(buf);

    obj["min"]  = 0.0;
    obj["max"]  = 100.0;
    obj["step"] = 0.1;

    obj["avty_t"] = this->avtyTopic;
    genJsonDev(obj["dev"].to<JsonObject>(), iv->name.c_str(), ids.c_str());

    String json;
    serializeJson(doc, json);

    snprintf(buf, sizeof(buf), "%s/number/%s/power_limit_%s/config", MQTT_DISCOVERY_PREFIX, iv->name.c_str(),
             obj["mode"].as<const char*>());
    publish(buf, json.c_str(), true, false);
}

void PubMqttDiscovery::sendButtonConfig(Inverter* iv, const std::string& mqttTopic, const char* cmd,
                                        const char* payload) {
    if (nullptr == iv)
        return;

    char buf[128];
    JsonDocument doc;
    JsonObject obj = doc.to<JsonObject>();

    snprintf(buf, sizeof(buf), "%llx", iv->info.serial.u64);
    std::string ids = buf;

    obj["retain"]        = false;
    obj["payload_press"] = payload;

    snprintf(buf, sizeof(buf), "%s_button_%s", iv->name.c_str(), cmd);
    obj["unique_id"] = String(buf);
    obj["name"]      = String(cmd);

    snprintf(buf, sizeof(buf), "%s/%s/ctrl/%s", mqttTopic.c_str(), iv->name.c_str(), cmd);
    obj["cmd_t"] = String(buf);

    // snprintf(buf, sizeof(buf), "%s/%s/Ac/Power", mqttTopic.c_str(), iv->name.c_str());
    // obj["stat_t"] = String(buf);

    obj["avty_t"] = this->avtyTopic;
    genJsonDev(obj["dev"].to<JsonObject>(), iv->name.c_str(), ids.c_str());

    String json;
    serializeJson(doc, json);

    snprintf(buf, sizeof(buf), "%s/button/%s/%s/config", MQTT_DISCOVERY_PREFIX, iv->name.c_str(), cmd);
    publish(buf, json.c_str(), true, false);
}

void PubMqttDiscovery::sendSwitchConfig(Inverter* iv, const std::string& mqttTopic, const char* cmd) {
    if (nullptr == iv)
        return;

    char buf[128];
    JsonDocument doc;
    JsonObject obj = doc.to<JsonObject>();

    snprintf(buf, sizeof(buf), "%llx", iv->info.serial.u64);
    std::string ids = buf;

    obj["retain"] = false;
    obj["pl_on"]  = "on";
    obj["pl_off"] = "off";

    snprintf(buf, sizeof(buf), "%s_sw_%s", iv->name.c_str(), cmd);
    obj["unique_id"] = String(buf);
    obj["name"]      = String(cmd);

    snprintf(buf, sizeof(buf), "%s/%s/ctrl/%s", mqttTopic.c_str(), iv->name.c_str(), cmd);
    obj["cmd_t"] = String(buf);

    // snprintf(buf, sizeof(buf), "%s/%s/Ac/Power", mqttTopic.c_str(), iv->name.c_str());
    // obj["stat_t"] = String(buf);

    obj["avty_t"] = this->avtyTopic;
    genJsonDev(obj["dev"].to<JsonObject>(), iv->name.c_str(), ids.c_str());

    String json;
    serializeJson(doc, json);

    snprintf(buf, sizeof(buf), "%s/switch/%s/%s/config", MQTT_DISCOVERY_PREFIX, iv->name.c_str(), cmd);
    publish(buf, json.c_str(), true, false);
}

void PubMqttDiscovery::genJsonDev(JsonObject json, const char* name, const char* ids) {
    json["ids"]  = ids;
    json["name"] = name;
    json["mdl"]  = name;
    json["mf"]   = "Hoymiles";

    char buf[50];
    snprintf(buf, 50, "http://%s", this->app->getIp().c_str());
    json["cu"] = String(buf);
}

const char* PubMqttDiscovery::fieldToDeviceClass(const AhoyLib::InverterField& field) {
    for (const auto& fld : fieldClass) {
        if (static_cast<uint8_t>(fld.id) == static_cast<uint8_t>(field))
            return fld.cla;
    }
    return nullptr;
}

#endif // ENABLE_MQTT
