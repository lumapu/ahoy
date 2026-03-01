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

void PubMqttDiscovery::sendConfig(std::string devName, std::string mqttTopic, std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>& data) {
    char buf[100];

    for(auto& [topic, point] : data) {
        StaticJsonDocument<768> doc;
        JsonObject obj = doc.to<JsonObject>();

        Inverter* iv = sys->findInverterById(topic.index);
        if(nullptr == iv)
            continue;

        const char* cat = AhoyLib::ParserHelper::categoryToChar(static_cast<AhoyLib::InverterCategory>(topic.subCategory));
        const char* field = AhoyLib::ParserHelper::fieldToChar(static_cast<AhoyLib::InverterField>(topic.field));

        snprintf(buf, 100, "%s_%s", cat, field);
        obj["name"] = String(buf);

        snprintf(buf, 100, "%s/%s/%s/%s", mqttTopic.c_str(), iv->name.c_str(), cat, field);
        obj["stat_t"] = String(buf);

        snprintf(buf, 100, "%llx_%s_%s", iv->info.serial.u64, cat, field);
        obj["uniq_id"] = String(buf);

        obj["unit_of_meas"] = AhoyLib::ParserHelper::fieldUnitToChar(static_cast<AhoyLib::InverterField>(topic.field));
        obj["exp_aft"] = MQTT_INTERVAL + 5;
        obj["dev_cla"] = fieldToDeviceClass(static_cast<AhoyLib::InverterField>(topic.field));
        obj["stat_cla"] = "measurement";

        JsonObject dev = obj.createNestedObject("dev");

        dev["name"] = iv->name;
        dev["mdl"] = iv->name;
        dev["mf"] = String("Hoymiles");

        snprintf(buf, 100, "%llx", iv->info.serial.u64);
        dev["ids"] = String(buf);

        snprintf(buf, 100, "http://%s", this->app->getIp().c_str());
        dev["cu"] = String(buf);

        String json;
        serializeJson(doc, json);

        snprintf(buf, 100, "%s/sensor/%s/%s_%s/config", MQTT_DISCOVERY_PREFIX, iv->name.c_str(), cat, field);
        if(!publish(buf, json.c_str(), true, false)) {
            Log.warn("mqtt cant deliver");
            return; // tcp ip stack can't deliver messages (mostly bandwidth problem)
        }

        yield();
    }


    /*    DynamicJsonDocument doc(256);
        JsonObject obj = doc.to<JsonObject>();
        std::array<char, 64> topic;
        std::array<char, 32> name;
        std::array<char, 32> uniq_id;
        std::array<char, 350> buf;

        obj["name"] = iv->name;
        obj["ids"] = String(iv->info.serial.u64, HEX);
        obj["mdl"] = iv->name;

        obj["cu"] = F("http://") + this->app->getIp();
        obj["mf"] = F("Hoymiles");

        JsonObject deviceObj = obj.createNestedObject("dev");
        const char *devCls, *stateCls;

        for(uint8_t i = 0; i < rec->length; i++) {
            if (rec->assign[i].ch == CH0)
                snprintf(name.data(), name.size(), "%s", iv->getFieldName(i, rec));
            else
                snprintf(name.data(), name.size(), "CH%d_%s", rec->assign[i].ch, iv->getFieldName(i, rec));

            if (sendJson)
                snprintf(topic.data(), name.size(), "/ch%d", rec->assign[i].ch);
            else
                snprintf(topic.data(), name.size(), "/ch%d/%s", rec->assign[i].ch, iv->getFieldName(i, rec));
            snprintf(uniq_id.data(), uniq_id.size(), "ch%d_%s", rec->assign[i].ch, iv->getFieldName(i, rec));

            devCls = getFieldDeviceClass(rec->assign[i].fieldId);
            stateCls = getFieldStateClass(rec->assign[i].fieldId);

#warning("getMaxAllocHeap used here, ensure sufficient memory is available!")
            DynamicJsonDocument doc2(512);
            doc2[F("name")] = String(name.data());

            if (sendJson) {
                doc2[F("val_tpl")] = String("{{ value_json.") + iv->getFieldName(i, rec) + String(" }}");
                doc2[F("stat_t")] = mqttTopic + "/" + std::string(iv->name) + std::string(topic.data());
            } else
                doc2[F("stat_t")] = mqttTopic + "/" + std::string(iv->name) + std::string(topic.data());

            doc2[F("unit_of_meas")] = iv->getUnit(i, rec);
            doc2[F("uniq_id")] = String(iv->info.serial.u64, HEX) + "_" + uniq_id.data();
            doc2[F("dev")] = deviceObj;

            if (!(String(stateCls) == String("total_increasing")))
                doc2[F("exp_aft")] = MQTT_INTERVAL + 5;  // add 5 sec if connection is bad or ESP too slow @TODO: stimmt das wirklich als expire!?
            if (devCls != nullptr)
                doc2[F("dev_cla")] = String(devCls);
            if (stateCls != nullptr)
                doc2[F("stat_cla")] = String(stateCls);

            snprintf(topic.data(), topic.size(), "%s/sensor/%s/ch%d_%s/config", MQTT_DISCOVERY_PREFIX, iv->name.c_str(), rec->assign[i].ch, iv->getFieldName(i, rec));

            size_t size = measureJson(doc2) + 1;
            serializeJson(doc2, buf.data(), size);


            if(FLD_EVT != rec->assign[i].fieldId)
                publish(topic.data(), buf.data(), true, false);

            yield();
        }
    });

    sendTotalConfig(devName, mqttTopic, sendJson);*/
}

void PubMqttDiscovery::sendTotalConfig(std::string devName, std::string mqttTopic, bool sendJson) {
    //constexpr static uint8_t fldTotal[4] = {FLD_PAC, FLD_YT, FLD_YD, FLD_PDC};

    std::string node_id = devName + "_TOTAL";
#warning("getMaxAllocHeap used here, ensure sufficient memory is available!")
    DynamicJsonDocument doc(256);
    std::array<char, 64> topic;
    std::array<char, 32> name;
    std::array<char, 32> uniq_id;
    const char *devCls, *stateCls;

    doc[F("name")] = node_id;
    doc[F("ids")] = node_id;
    doc[F("mdl")] = node_id;
    doc[F("cu")] = F("http://") + this->app->getIp();
    doc[F("mf")] = F("Hoymiles");
    JsonObject deviceObj = doc.as<JsonObject>();

    for(uint8_t i = 0; i < 4; i++) {
        #warning reeanble, read
        /*snprintf(name.data(), name.size(), "Total %s", fields[fldTotal[i]]);
        snprintf(topic.data(), topic.size(), "/%s", fields[fldTotal[i]]);
        snprintf(uniq_id.data(), uniq_id.size(), "total_%s", fields[fldTotal[i]]);
        devCls = getFieldDeviceClass(fldTotal[i]);
        stateCls = getFieldStateClass(fldTotal[i]);*/

#warning("getMaxAllocHeap used here, ensure sufficient memory is available!")
        DynamicJsonDocument doc2(512);
        constexpr static const char* unitTotal[] = {"W", "kWh", "Wh", "W"};
        doc2[F("name")] = String(name.data());

        if (sendJson) {
            #warning reeanble, read
            //doc2[F("val_tpl")] = String("{{ value_json.") + fields[fldTotal[i]] + String(" }}");
            doc2[F("stat_t")] = mqttTopic + "/total";
        } else
            doc2[F("stat_t")] = mqttTopic + "/total" + std::string(topic.data());

        doc2[F("unit_of_meas")] = unitTotal[i];
        doc2[F("uniq_id")] = node_id + "_" + uniq_id.data();
        doc2[F("dev")] = deviceObj;

        if (!(String(stateCls) == String("total_increasing")))
            doc2[F("exp_aft")] = MQTT_INTERVAL + 5;  // add 5 sec if connection is bad or ESP too slow @TODO: stimmt das wirklich als expire!?
        if (devCls != nullptr)
            doc2[F("dev_cla")] = String(devCls);
        if (stateCls != nullptr)
            doc2[F("stat_cla")] = String(stateCls);

        #warning reeanble, read
        //snprintf(topic.data(), topic.size(), "%s/sensor/%s/total_%s/config", MQTT_DISCOVERY_PREFIX, node_id.c_str(), fields[fldTotal[i]]);

        size_t size = measureJson(doc2) + 1;
        char buf[size];
        serializeJson(doc2, buf, size);
        publish(topic.data(), buf, true, false);
    }
}

const char* PubMqttDiscovery::fieldToDeviceClass(const AhoyLib::InverterField& field) {
    for(const auto& fld : fieldClass) {
        if(static_cast<uint8_t>(fld.id) == static_cast<uint8_t>(field))
            return fld.cla;
    }
    return "na";
}

#warning reeanble, read
/*
const char* PubMqttDiscovery::getFieldDeviceClass(uint8_t fieldId) {
    uint8_t pos = 0;
    for (; pos < DEVICE_CLS_ASSIGN_LIST_LEN; pos++) {
        if (deviceFieldAssignment[pos].fieldId == fieldId)
            break;
    }
    return (pos >= DEVICE_CLS_ASSIGN_LIST_LEN) ? nullptr : deviceClasses[deviceFieldAssignment[pos].deviceClsId];
}

const char* PubMqttDiscovery::getFieldStateClass(uint8_t fieldId) {
    uint8_t pos = 0;
    for (; pos < DEVICE_CLS_ASSIGN_LIST_LEN; pos++) {
        if (deviceFieldAssignment[pos].fieldId == fieldId)
            break;
    }
    return (pos >= DEVICE_CLS_ASSIGN_LIST_LEN) ? nullptr : stateClasses[deviceFieldAssignment[pos].stateClsId];
}*/
#endif // ENABLE_MQTT