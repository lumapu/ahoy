//-----------------------------------------------------------------------------
// 2024 Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(PLUGIN_ZEROEXPORT)

#ifndef __POWERMETERx_H__
#define __POWERMETERx_H__

#include <AsyncJson.h>
#include <HTTPClient.h>

#include "ZeroExport.hpp"
#include "../../config/plugin/zeroExport/SettingZeroExport.h"
#include "../../utils/DynamicJsonHandler.h"
#include "../../publisher/mqtt/PubMqtt.hpp"

#if defined(ZEROEXPORT_POWERMETER_TIBBER)
#include <string.h>

#include <list>

#include "utils/dbg.h"
#include "plugins/zeroExport/lib/sml.h"

#include "../HttpClientHelper.hpp"

typedef struct {
    const unsigned char OBIS[6];
    void (*Fn)(double &);
    float *Arg;
} OBISHandler;
#endif

class powermeterx {
    private: /*types*/
        using PowermeterType = ZeroExportGroup::PowermeterType;
        using PowermeterTarget = ZeroExportGroup::PowermeterTarget;

    public:
        powermeterx(IApp *app, ZeroExport* zeroExport)
            : zeroExport {zeroExport}
            , mApp {app}
            , httpHelper {}
        {}

        virtual ~powermeterx() = default;

        bool setup(SettingZeroExport *cfg, const char mqttTopic[], PubMqtt *mqtt, DynamicJsonHandler *log) {
            mCfg = cfg;
            snprintf(this->mqttTopic, SettingMqtt::MqttMaxTopicLength, "%s", mqttTopic);
            mMqtt = mqtt;

            if(mqtt->isConnected())
                onMqttConnect();

            this->httpHelper.setup(cfg->debug);

            return true;
        }

        void loop(void) {
            if (millis() - mPreviousTsp <= 1000) return;  // skip when it is to fast
            mPreviousTsp = millis();

            #ifdef ZEROEXPORT_DEBUG
                if (mCfg->debug) DBGPRINTLN(F("pm Takt:"));
            #endif /*ZEROEXPORT_DEBUG*/

            bool result = false;

            this->zeroExport->loopThroughGroups([this, &result](ZeroExportGroup* grp) {
                if ((!grp->enabled) || (grp->sleep))
                    return true; // skip group

                if ((millis() - grp->pm_peviousTsp) < ((uint16_t)grp->pm_refresh * 1000))
                    return true;
                grp->pm_peviousTsp = millis();

                #ifdef ZEROEXPORT_DEBUG
                    if (mCfg->debug) DBGPRINTLN(F("pm Do:"));
                #endif /*ZEROEXPORT_DEBUG*/

                result = false;
                float power = 0.0;

                if (! mApp->isNetworkConnected([](String ip) {})) {
                    return true;
                }

                switch (grp->pm_type) {
                    #if defined(ZEROEXPORT_POWERMETER_SHELLY)
                    case PowermeterType::Shelly:
                        getPowermeterWattsShelly(grp);
                        break;
                    #endif
                    #if defined(ZEROEXPORT_POWERMETER_TASMOTA)
                    case PowermeterType::Tasmota:
                        getPowermeterWattsTasmota(grp);
                        break;
                    #endif
                    #if defined(ZEROEXPORT_POWERMETER_HICHI)
                    case PowermeterType::Hichi:
                        result = getPowermeterWattsHichi(*mLog, group, &power);
                        break;
                    #endif
                    #if defined(ZEROEXPORT_POWERMETER_TIBBER)
                    /*  Anscheinend nutzt bei mir Tibber auch diese Freq.
                        862.75 MHz - keine Verbindung
                        863.00 MHz - geht (standard) jedoch hat Tibber dann Probleme... => 4 & 5 Balken
                        863.25 MHz - geht (ohne Tibber Probleme) => 3 & 4 Balken
                    */
                    case PowermeterType::Tibber:
                        if (grp->pm_refresh < 3) grp->pm_refresh = 3;
                        getPowermeterWattsTibber(grp);
                        break;
                    #endif
                    #if defined(ZEROEXPORT_POWERMETER_SHRDZM)
                    case PowermeterType::Shrdzm:
                        getPowermeterWattsShrdzm(grp);
                        break;
                    #endif
                }

                return true;
            });
        }

    /** getDataAVG
     * Holt die Daten vom Powermeter
     * @param group
     * @returns value
     */
    float getDataAVG(uint8_t group) {
        float avg = 0.0;

        for (int i = 0; i < 5; i++) {
            avg += zeroExport->findGroupById(group)->powerMeterBuffer[i];
        }
        avg = avg / 5.0;

        return avg;
    }

    /** getDataMIN
     * Holt die Daten vom Powermeter
     * @param group
     * @returns value
     */
    float getDataMIN(uint8_t group) {
        float min = 0.0;
        ZeroExportGroup *grp = zeroExport->findGroupById(group);

        for (int i = 0; i < 5; i++) {
            if (i == 0)
                min = grp->powerMeterBuffer[i];
            if (min > grp->powerMeterBuffer[i])
                min = grp->powerMeterBuffer[i];
        }

        return min;
    }

    /** getDataMAX
     * Holt die Daten vom Powermeter
     * @param group
     * @returns value
     */
    float getDataMAX(uint8_t group) {
        float max = 0.0;
        ZeroExportGroup *grp = zeroExport->findGroupById(group);

        for (int i = 0; i < 5; i++) {
            if (i == 0)
                max = grp->powerMeterBuffer[i];
            if (max < grp->powerMeterBuffer[i])
                max = grp->powerMeterBuffer[i];
        }

        return max;
    }

    /** onMqttConnect
     *
     */
    void onMqttConnect(void) {
        #if defined(ZEROEXPORT_POWERMETER_MQTT)
        this->zeroExport->loopThroughGroups([this](ZeroExportGroup* grp) {
            if (!strcmp(grp->pm_src, ""))
                return true;

            if (!grp->enabled)
                return true;

            if (grp->pm_type == PowermeterType::Mqtt)
                mMqtt->subscribeExtern(String(grp->pm_src).c_str(), PubMqtt::QOS_2);

            return true;
        });
        #endif /*ZEROEXPORT_POWERMETER_MQTT*/
    }

    bool onMqttMessage(const char* topic, const uint8_t* payload, size_t len) {
        bool result = false;

        #if defined(ZEROEXPORT_POWERMETER_MQTT)
            this->zeroExport->loopThroughGroups([this, topic, payload, len, &result](ZeroExportGroup* grp) {
                if (!grp->enabled)
                    return true;
                if (grp->pm_type != PowermeterType::Mqtt)
                    return true;
                if (!strcmp(grp->pm_src, ""))
                    return true;
                if (strcmp(grp->pm_src, topic) != 0)
                    return true; // strcmp liefert 0 wenn gleich

                float power = 0.0;
                String sPayload = String((const char*)payload).substring(0, len);

                if (sPayload.startsWith("{") && sPayload.endsWith("}") || sPayload.startsWith("[") && sPayload.endsWith("]"))
                {
                    #ifdef ZEROEXPORT_DEBUG
                        DPRINTLN(DBG_INFO, String("ze: mqtt powermeter val: ") + sPayload);
                    #endif /*ZEROEXPORT_DEBUG*/

                    DynamicJsonDocument datajson(2048); // TODO: JSON größe dynamisch machen?
                    if(!deserializeJson(datajson, sPayload.c_str()))
                    {
                        #ifdef ZEROEXPORT_DEBUG
                            DPRINTLN(DBG_INFO, String("ze: mqtt powermeter deserialize ok"));
                            DPRINTLN(DBG_INFO, String(datajson.as<String>()));
                        #endif /*ZEROEXPORT_DEBUG*/
                        power = extractJsonKey(datajson, grp->pm_jsonPath);
                    }

                } else {
                    #ifdef ZEROEXPORT_DEBUG
                        DPRINTLN(DBG_INFO, String("ze: mqtt powermeter kein json"));
                    #endif /*ZEROEXPORT_DEBUG*/
                    power = sPayload.toFloat();
                }

                bufferWrite(grp, power);
                grp->power = power;

                // MQTT - Powermeter
                DPRINTLN(DBG_INFO, String("ze: mqtt powermeter ") + String(power));
                if (mCfg->debug) {
                    if (mMqtt->isConnected()) {
                        mMqtt->publish(String("zero/state/groups/" + String(grp->id) + "/powermeter/P").c_str(), String(ah::round1(power)).c_str(), false);
                    }
                }

                result = true;

                return true;
            });

        #endif /*ZEROEXPORT_POWERMETER_MQTT*/

        return result;
    }

    private:
        void mqttSubscribe(String gr, String payload) {
            // mqttPublish(gr, payload);
            mMqtt->subscribe(gr.c_str(), PubMqtt::QOS_2);
        }

        /*uint16_t mqttUnsubscribe(const char *subTopic,)
        { TODO: hier weiter?
            return mMqtt->unsubscribe(topic);  // add as many topics as you like
        }*/

        void mqttPublish(String gr, String payload, bool retain = false) {
            mMqtt->publish(gr.c_str(), payload.c_str(), retain);
        }

    /** findKeyInJson
     *
     */
    bool findKeyInJson(JsonVariant variant, const char* key, float& value) {
        // Überprüfen, ob der aktuelle Variant ein Objekt ist
        if (variant.is<JsonObject>()) {
            JsonObject obj = variant.as<JsonObject>();

            // Durchlaufe alle Schlüssel im Objekt
            for (JsonPair pair : obj) {
                if (strcmp(pair.key().c_str(), key) == 0) {
                    // Wenn der Schlüssel gefunden wird, setze den Wert
                    value = (float)pair.value().as<float>();
                    return true;
                }
            }

            // Durchlaufe alle Werte im Objekt und suche rekursiv
            for (JsonPair pair : obj) {
                if (findKeyInJson(pair.value(), key, value)) {
                    return true;
                }
            }
        }
        // Überprüfen, ob der aktuelle Variant ein Array ist
        else if (variant.is<JsonArray>()) {
            JsonArray arr = variant.as<JsonArray>();

            // Durchlaufe das Array und suche rekursiv
            for (JsonVariant item : arr) {
                if (findKeyInJson(item, key, value)) {
                    return true;
                }
            }
        }
        return false; // Schlüssel nicht gefunden
    }

    /** extractJsonKey
     *
     */
    float extractJsonKey(DynamicJsonDocument data, const char* key) {
        float value = 0.0F;
        if (findKeyInJson(data, key, value)) {
            return value;
        } else {
            DPRINTLN(DBG_INFO, String("ze: mqtt powermeter deserialize no key ") + String(key));
            return 0.0F;
        }
    }

    /** parseJson
     *
     */
    float parseJson(DynamicJsonDocument& jsonDoc, const char* jsonPath) {
        JsonVariant value = jsonDoc.as<JsonVariant>();

        // JSON-Pfad aufteilen (mit "." als Trennzeichen)
        char pathCopy[strlen(jsonPath) + 1];
        strcpy(pathCopy, jsonPath); // Kopie des Pfads erstellen, da strtok den Originalstring verändert

        char* token = strtok(pathCopy, "."); // Pfad in Abschnitte splitten
        while (token != nullptr) {
            // Prüfen, ob der aktuelle Token auf ein Array hinweist (z. B. "data[0]")
            char* arrayStart = strchr(token, '[');
            if (arrayStart != nullptr) {
                *arrayStart = '\0'; // Schlüssel vom Array-Index trennen
                int index = atoi(arrayStart + 1); // Array-Index extrahieren

                value = value[token]; // Zum Schlüssel navigieren
                if (!value.is<JsonArray>() || value.isNull()) return NAN;

                value = value[index]; // Zum Array-Index navigieren
            } else {
                value = value[token]; // Zum nächsten Schlüssel navigieren
            }

            if (value.isNull()) return NAN; // Fehler, wenn Schlüssel/Index nicht existiert
            token = strtok(nullptr, ".");  // Nächster Abschnitt des Pfads
        }

        // Wert als Float zurückgeben, egal ob es ursprünglich ein `int` oder `float` ist
        if (value.is<int>() || value.is<float>()) {
            return value.as<float>();
        }

        return NAN; // Fehler, falls der Typ nicht passt
    }

#if defined(ZEROEXPORT_POWERMETER_SHELLY)
    void getPowermeterWattsShelly(ZeroExportGroup* grp) {
        DPRINTLN(DBG_INFO, "mod: getPowermeterWattsShelly");

        httpHelper.add(String("http://") + String(grp->pm_src), "",
            [this, grp](int returnCode, String payload)
        {
            if (returnCode == HTTP_CODE_OK) {
                bool retval = true;
                float power = 0.0;

                DynamicJsonDocument doc(2048);
                DeserializationError error = deserializeJson(doc, payload);
                if (error) {
                    DPRINT(DBG_ERROR, "deserJson: ");
                    DBGPRINTLN(String(error.c_str()));
                    retval = false;
                } else {
                    if (mCfg->debug) {
                        DPRINT(DBG_INFO, "pm_target: ");
                        DBGPRINTLN(String((uint8_t)grp->pm_target));
                    }

                    switch (grp->pm_target) {
                        case PowermeterTarget::L1:
                            if (doc.containsKey(F("emeters"))) {
                                // Shelly 3EM
                                power = doc["emeters"][0]["power"];
                            } else if (doc.containsKey(F("em:0"))) {
                                // Shelly pro 3EM
                                power = doc["em:0"]["a_act_power"];
                            } else if (doc.containsKey(F("a_act_power"))) {
                                // Shelly pro 3EM
                                power = doc["a_act_power"];
                            }
                            break;
                        case PowermeterTarget::L2:
                            if (doc.containsKey(F("emeters"))) {
                                // Shelly 3EM
                                power = doc["emeters"][1]["power"];
                            } else if (doc.containsKey(F("em:0"))) {
                                // Shelly pro 3EM
                                power = doc["em:0"]["b_act_power"];
                            } else if (doc.containsKey(F("b_act_power"))) {
                                // Shelly pro 3EM
                                power = doc["b_act_power"];
                            }
                            break;
                        case PowermeterTarget::L3:
                            if (doc.containsKey(F("emeters"))) {
                                // Shelly 3EM
                                power = doc["emeters"][2]["power"];
                            } else if (doc.containsKey(F("em:0"))) {
                                // Shelly pro 3EM
                                power = doc["em:0"]["c_act_power"];
                            } else if (doc.containsKey(F("c_act_power"))) {
                                // Shelly pro 3EM
                                power = doc["c_act_power"];
                            }
                            break;
                        case PowermeterTarget::Sum:
                        default:
                            if (doc.containsKey(F("total_power"))) {
                                // Shelly 3EM
                                power = doc["total_power"];
                            } else if (doc.containsKey(F("em:0"))) {
                                // Shelly pro 3EM
                                power = doc["em:0"]["total_act_power"];
                            } else if (doc.containsKey(F("total_act_power"))) {
                                // Shelly pro 3EM
                                power = doc["total_act_power"];
                            }
                            break;
                    }
                }

                if(retval) {
                    bufferWrite(grp, power);
                    grp->power = power;

                    if (mCfg->debug) {
                        DPRINT(DBG_INFO, "power: ");
                        DBGPRINTLN(String(power));
                    }

                    if (mCfg->log_over_mqtt) {
                        mMqtt->publish(String("zero/state/groups/" + String(grp->id) + "/powermeter/P").c_str(), String(ah::round1(power)).c_str(), false);
                    }
                }
            }
        });
    }
#endif

#if defined(ZEROEXPORT_POWERMETER_TASMOTA)
    void getPowermeterWattsTasmota(ZeroExportGroup* grp) {
        DPRINTLN(DBG_INFO, "mod: getPowermeterWattsTasmota");

        httpHelper.add(String("http://") + String(grp->pm_src), String(grp->pm_cred),
            [this, grp](int returnCode, String payload)
        {
            if (returnCode == HTTP_CODE_OK && payload.length() > 0) {
                bool result = true;
                float power = 0.0;

                DynamicJsonDocument doc(payload.length() + 256);
                DeserializationError error = deserializeJson(doc, payload);

                if (error) {
                    DPRINT(DBG_ERROR, "deserJSON: ");
                    DBGPRINTLN(String(error.c_str()));
                    result = false;
                } else
                    power = parseJson(doc, grp->pm_jsonPath);

                if(result) {
                    bufferWrite(grp, power);
                    grp->power = power;

                    if (mCfg->debug) {
                        DPRINT(DBG_INFO, "power: ");
                        DBGPRINTLN(String(power));
                    }

                    if (mCfg->log_over_mqtt) {
                        mMqtt->publish(String("zero/state/groups/" + String(grp->id) + "/powermeter/P").c_str(), String(ah::round1(power)).c_str(), false);
                    }
                }
            }
        });


    }
#endif

#if defined(ZEROEXPORT_POWERMETER_HICHI)
    /** getPowermeterWattsHichi
     * ...
     * @param logObj
     * @param group
     * @returns true/false
     */
    bool getPowermeterWattsHichi(DynamicJsonHandler logObj, uint8_t group, float *power) {
        logObj["mod"] = "getPowermeterWattsHichi";

        // Hier neuer Code - Anfang

        // TODO: Noch nicht komplett

        // Hier neuer Code - Ende

        return false;
    }
#endif

#if defined(ZEROEXPORT_POWERMETER_TIBBER)
    /** getPowermeterWattsTibber
     * ...
     * @param logObj
     * @param group
     * @returns true/false
     * @TODO: Username & Passwort wird mittels base64 verschlüsselt. Dies wird für die Authentizierung benötigt. Wichtig diese im WebUI unkenntlich zu machen und base64 im eeprom zu speichern, statt klartext.
     * @TODO: Abfrage Interval einbauen. Info: Datei-Size kann auch mal 0-bytes sein!
     */

    sml_states_t currentState;

    float _powerMeterTotal = 0.0;

    float _powerMeter1Power = 0.0;
    float _powerMeter2Power = 0.0;
    float _powerMeter3Power = 0.0;

    float _powerMeterImport = 0.0;
    float _powerMeterExport = 0.0;

    /*
     07 81 81 c7 82 03 ff		#objName: OBIS Kennzahl für den Hersteller
     07 01 00 01 08 00 ff		#objName: OBIS Kennzahl für Wirkenergie Bezug gesamt tariflos
     07 01 00 01 08 01 ff 		#objName: OBIS-Kennzahl für Wirkenergie Bezug Tarif1
     07 01 00 01 08 02 ff		#objName: OBIS-Kennzahl für Wirkenergie Bezug Tarif2
     07 01 00 02 08 00 ff		#objName: OBIS-Kennzahl für Wirkenergie Einspeisung gesamt tariflos
     07 01 00 02 08 01 ff		#objName: OBIS-Kennzahl für Wirkenergie Einspeisung Tarif1
     07 01 00 02 08 02 ff		#objName: OBIS-Kennzahl für Wirkenergie Einspeisung Tarif2
    */
    const std::list<OBISHandler> smlHandlerList{
        {{0x01, 0x00, 0x10, 0x07, 0x00, 0xff}, &smlOBISW, &_powerMeterTotal},   // total - OBIS-Kennzahl für momentane Gesamtwirkleistung
        {{0x01, 0x00, 0x24, 0x07, 0x00, 0xff}, &smlOBISW, &_powerMeter1Power},  // OBIS-Kennzahl für momentane Wirkleistung in Phase L1
        {{0x01, 0x00, 0x38, 0x07, 0x00, 0xff}, &smlOBISW, &_powerMeter2Power},  // OBIS-Kennzahl für momentane Wirkleistung in Phase L2
        {{0x01, 0x00, 0x4c, 0x07, 0x00, 0xff}, &smlOBISW, &_powerMeter3Power},  // OBIS-Kennzahl für momentane Wirkleistung in Phase L3
        {{0x01, 0x00, 0x01, 0x08, 0x00, 0xff}, &smlOBISWh, &_powerMeterImport},
        {{0x01, 0x00, 0x02, 0x08, 0x00, 0xff}, &smlOBISWh, &_powerMeterExport}};

    /*
    Daniel92: https://tibber.com/de/api/lookup/price-overview?postalCode=
    Hab ich mal ausgelesen... hintendran die PLZ eingeben
    energy/todayHours/<aktuelleStunde>/priceIncludingVat
    */
    void getPowermeterWattsTibber(ZeroExportGroup* grp) {
        DPRINTLN(DBG_INFO, "mod: getPowermeterWattsTibber");

        httpHelper.add(String("http://") + String(grp->pm_src) + "/" + String(grp->pm_jsonPath), String(grp->pm_cred),
            [this, grp](int returnCode, String payload)
        {
            if (returnCode == HTTP_CODE_OK && payload.length() > 0) {
                bool result = false;
                float power = 0.0;
                double readVal = 0;
                unsigned char c;

                for (int i = 0; i < payload.length(); ++i) {
                    c = payload[i];
                    sml_states_t smlCurrentState = smlState(c);

                    switch (smlCurrentState) {
                        case SML_FINAL:
                            power = _powerMeterTotal;
                            // TODO: pm_taget auswerten und damit eine Regelung auf Sum, L1, L2, L3
                            // ermöglichen (setup.html nicht vergessen)
                            result = true;
                            break;
                        case SML_LISTEND:
                            // check handlers on last received list
                            for (auto &handler : smlHandlerList) {
                                if (smlOBISCheck(handler.OBIS)) {
                                    handler.Fn(readVal);
                                    *handler.Arg = readVal;
                                }
                            }
                            break;
                    }
                }

                if(result) {
                    bufferWrite(grp, power);
                    grp->power = power;

                    if (mCfg->debug) {
                        DPRINT(DBG_INFO, "power: ");
                        DBGPRINTLN(String(power));
                    }

                    if (mCfg->log_over_mqtt) {
                        mMqtt->publish(String("zero/state/groups/" + String(grp->id) + "/powermeter/P").c_str(), String(ah::round1(power)).c_str(), false);
                    }
                }
            }
        });
    }
#endif

#if defined(ZEROEXPORT_POWERMETER_SHRDZM)
    /**
     * @TODO: Username & Passwort wird mittels base64 verschlüsselt. Dies wird für die Authentizierung benötigt. Wichtig diese im WebUI unkenntlich zu machen und base64 im eeprom zu speichern, statt klartext.
     * @TODO: Abfrage Interval einbauen. Info: Datei-Size kann auch mal 0-bytes sein?
     */
    void getPowermeterWattsShrdzm(ZeroExportGroup* grp) {
        DPRINTLN(DBG_INFO, "mod: getPowermeterWattsShrdzm");

        httpHelper.add(String("http://") + String(grp->pm_src), String(grp->pm_cred),
            [this, grp](int returnCode, String payload)
        {
            if (returnCode == HTTP_CODE_OK && payload.length() > 0) {
                bool result = false;
                float power = 0.0;

                DynamicJsonDocument doc(payload.length() + 256);
                DeserializationError error = deserializeJson(doc, payload);

                if (error) {
                    DPRINT(DBG_ERROR, "deserJSON: ");
                    DBGPRINT(String(error.c_str()));
                    return;
                } else {
                    power = extractJsonKey(doc, grp->pm_jsonPath);
                    result = true;
                }

                if(result) {
                    bufferWrite(grp, power);
                    grp->power = power;

                    if (mCfg->debug) {
                        DPRINT(DBG_INFO, "power: ");
                        DBGPRINTLN(String(power));
                    }

                    if (mCfg->log_over_mqtt) {
                        mMqtt->publish(String("zero/state/groups/" + String(grp->id) + "/powermeter/P").c_str(), String(ah::round1(power)).c_str(), false);
                    }
                }
            }
        });
    }
#endif

    /** bufferWrite
     *
     */
    void bufferWrite(ZeroExportGroup* grp, float raw) {
        grp->powerMeterBuffer[grp->powerMeterBufferPos] = raw;
        grp->powerMeterBufferPos = (grp->powerMeterBufferPos + 1) % ZeroExportGroup::PowerMeterBufferLength;
    }

    template<typename T=uint8_t>
    void getVal(JsonObject obj, const char *key, T *dst) {
        if(obj.containsKey(key))
            *dst = obj[key];
    }

    private:
        ZeroExport* zeroExport;

        HttpClientHelper httpHelper;

        SettingZeroExport *mCfg;
        char mqttTopic[SettingMqtt::MqttMaxTopicLength];
        PubMqtt *mMqtt = nullptr;
        IApp *mApp = nullptr;

        uint32_t mPreviousTsp = millis();

        StaticJsonDocument<512> mqttDoc;  // DynamicJsonDocument mqttDoc(512);
        JsonObject mqttObj = mqttDoc.to<JsonObject>();
};

#endif /*__POWERMETERx_H__*/

#endif /* #if defined(PLUGIN_ZEROEXPORT) */
