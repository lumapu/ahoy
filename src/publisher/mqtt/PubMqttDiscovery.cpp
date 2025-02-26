//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "PubMqttDiscovery.hpp"
#include "../../hm/HmInverter.hpp"

PubMqttDiscovery::PubMqttDiscovery(IApp* app, HmSystem* sys, PublishFunc publish)
    : app {app}
    , sys {sys}
    , publish {publish}
{
}

void PubMqttDiscovery::sendConfig(String devName, String mqttTopic, bool sendJson) {
    constexpr static uint8_t fldTotal[] = {FLD_PAC, FLD_YT, FLD_YD, FLD_PDC};
    constexpr static const char* unitTotal[] = {"W", "kWh", "Wh", "W"};

    this->sys->loopThroughInverters([this, mqttTopic, sendJson](Inverter* iv) {
        DynamicJsonDocument doc(256);
        std::array<char, 64> topic;
        std::array<char, 32> name;
        std::array<char, 32> uniq_id;
        std::array<char, 350> buf;

        record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);

        doc[F("name")] = iv->name;
        doc[F("ids")] = String(iv->info.serial.u64, HEX);
        doc[F("mdl")] = iv->name;

        doc[F("cu")] = F("http://") + this->app->getIp();
        doc[F("mf")] = F("Hoymiles");

        JsonObject deviceObj = doc.as<JsonObject>();
        const char *devCls, *stateCls;

        for(uint8_t ch = 0; ch < iv->info.numCh; ch++) {
            if (rec->assign[ch].ch == CH0)
                snprintf(name.data(), name.size(), "%s", iv->getFieldName(ch, rec));
            else
                snprintf(name.data(), name.size(), "CH%d_%s", rec->assign[ch].ch, iv->getFieldName(ch, rec));

            if (sendJson)
                snprintf(topic.data(), name.size(), "/ch%d", rec->assign[ch].ch);
            else
                snprintf(topic.data(), name.size(), "/ch%d/%s", rec->assign[ch].ch, iv->getFieldName(ch, rec));
            snprintf(uniq_id.data(), uniq_id.size(), "ch%d_%s", rec->assign[ch].ch, iv->getFieldName(ch, rec));

            devCls = getFieldDeviceClass(rec->assign[ch].fieldId);
            stateCls = getFieldStateClass(rec->assign[ch].fieldId);

            DynamicJsonDocument doc2(512);
            doc2[F("name")] = String(name.data());

            if (sendJson) {
                doc2[F("val_tpl")] = String("{{ value_json.") + iv->getFieldName(ch, rec) + String(" }}");
                doc2[F("stat_t")] = mqttTopic + "/" + String(iv->name) + String(topic.data());
            } else
                doc2[F("stat_t")] = mqttTopic + "/" + String(iv->name) + String(topic.data());

            doc2[F("unit_of_meas")] = iv->getUnit(ch, rec);
            doc2[F("uniq_id")] = String(iv->info.serial.u64, HEX) + "_" + uniq_id.data();
            doc2[F("dev")] = deviceObj;

            if (!(String(stateCls) == String("total_increasing")))
                doc2[F("exp_aft")] = MQTT_INTERVAL + 5;  // add 5 sec if connection is bad or ESP too slow @TODO: stimmt das wirklich als expire!?
            if (devCls != nullptr)
                doc2[F("dev_cla")] = String(devCls);
            if (stateCls != nullptr)
                doc2[F("stat_cla")] = String(stateCls);

            snprintf(topic.data(), topic.size(), "%s/sensor/%s/ch%d_%s/config", MQTT_DISCOVERY_PREFIX, iv->name, rec->assign[ch].ch, iv->getFieldName(ch, rec));

            size_t size = measureJson(doc2) + 1;
            serializeJson(doc2, buf.data(), size);


            if(FLD_EVT != rec->assign[ch].fieldId)
                publish(topic.data(), buf.data(), true, false);

            yield();
        }
    });

    sendTotalConfig(devName, mqttTopic, sendJson);
}

void PubMqttDiscovery::sendTotalConfig(String devName, String mqttTopic, bool sendJson) {
    constexpr static uint8_t fldTotal[4] = {FLD_PAC, FLD_YT, FLD_YD, FLD_PDC};

    String node_id = devName + "_TOTAL";
    DynamicJsonDocument doc(256);
    std::array<char, 64> topic;
    std::array<char, 32> name;
    std::array<char, 32> uniq_id;
    std::array<char, 350> buf;
    const char *devCls, *stateCls;

    doc[F("name")] = node_id;
    doc[F("ids")] = node_id;
    doc[F("mdl")] = node_id;
    doc[F("cu")] = F("http://") + this->app->getIp();
    doc[F("mf")] = F("Hoymiles");
    JsonObject deviceObj = doc.as<JsonObject>();

    for(uint8_t i = 0; i < 4; i++) {
        snprintf(name.data(), name.size(), "Total %s", fields[fldTotal[i]]);
        snprintf(topic.data(), topic.size(), "/%s", fields[fldTotal[i]]);
        snprintf(uniq_id.data(), uniq_id.size(), "total_%s", fields[fldTotal[i]]);
        devCls = getFieldDeviceClass(fldTotal[i]);
        stateCls = getFieldStateClass(fldTotal[i]);

        DynamicJsonDocument doc2(512);
        constexpr static const char* unitTotal[] = {"W", "kWh", "Wh", "W"};
        doc2[F("name")] = String(name.data());

        if (sendJson) {
            doc2[F("val_tpl")] = String("{{ value_json.") + fields[fldTotal[i]] + String(" }}");
            doc2[F("stat_t")] = String(mqttTopic) + "/total";
        } else
            doc2[F("stat_t")] = String(mqttTopic) + "/total" + String(topic.data());

        doc2[F("unit_of_meas")] = unitTotal[i];
        doc2[F("uniq_id")] = node_id + "_" + uniq_id.data();
        doc2[F("dev")] = deviceObj;

        if (!(String(stateCls) == String("total_increasing")))
            doc2[F("exp_aft")] = MQTT_INTERVAL + 5;  // add 5 sec if connection is bad or ESP too slow @TODO: stimmt das wirklich als expire!?
        if (devCls != nullptr)
            doc2[F("dev_cla")] = String(devCls);
        if (stateCls != nullptr)
            doc2[F("stat_cla")] = String(stateCls);

        snprintf(topic.data(), topic.size(), "%s/sensor/%s/total_%s/config", MQTT_DISCOVERY_PREFIX, node_id.c_str(), fields[fldTotal[i]]);

        size_t size = measureJson(doc2) + 1;
        serializeJson(doc2, buf.data(), size);
        publish(topic.data(), buf.data(), true, false);
    }
}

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
}