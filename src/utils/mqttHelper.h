#ifndef __MQTT_HELPER_H__
#define __MQTT_HELPER_H__

#include <Arduino.h>
#include <cstdint>
#include <cstring>
#include <stdio.h>
#include <stdlib.h>
#include "DynamicJsonHandler.h"
#include "helper.h"
#include <limits>

#include <string>
#include <sstream>
#include <type_traits>
#include <algorithm>
#include <cctype>

#ifdef ARDUINO
  #include <Arduino.h>
#endif

namespace mqttHelper {
    std::vector<std::string> splitTopic(const std::string& topic, char delimiter = '/');

    bool getBoolProperty(const std::string& payload, bool *cfg, int cfgSize, DynamicJsonHandler *log);

    bool getCharProperty(const std::string& payload, char *cfg, int cfgSize, DynamicJsonHandler *log);

    template <typename T>
    bool getIntProperty(const std::string& payload, T* cfg, int cfgSize, DynamicJsonHandler *log) {
            String sPayload = String(payload.c_str());

            T value;
            bool conversionSuccess = false;

            // Führe die Konvertierung durch abhängig vom Typ T
            if constexpr (std::is_integral<T>::value) {
                long tmpValue = sPayload.toInt();
                if (tmpValue >= std::numeric_limits<T>::min() && tmpValue <= std::numeric_limits<T>::max()) {
                    value = static_cast<T>(tmpValue);
                    conversionSuccess = true;
                }
            } else if constexpr (std::is_floating_point<T>::value) {
                float tmpValue = sPayload.toFloat();
                if (tmpValue >= std::numeric_limits<T>::min() && tmpValue <= std::numeric_limits<T>::max()) {
                    value = static_cast<T>(tmpValue);
                    conversionSuccess = true;
                }
            }

            if (conversionSuccess) {
                *cfg = value;
//                log->addProperty("v", value);  // Runden nur, wenn T nicht Ganzzahl ist
                return true;
//            } else {
//                log->addProperty("v", F("Fehler: Der Wert passt nicht in den Ziel-Typ T"));
//                return false;
            }
        return false;
    }

    template <typename T>
    bool checkIntegerProperty(const std::string& tmpTopic, const std::string& subTopic, const std::string& payload, T* cfg, DynamicJsonHandler *log) {
        // Überprüfe, ob das Thema übereinstimmt
        if(tmpTopic.compare(subTopic) == 0) {
            // Konvertiere payload in einen String und dann in Zahl
            String sPayload = String(payload.c_str());

            // Variablen zum Speichern des Werts
            T value;
            bool conversionSuccess = false;

            // Führe die Konvertierung durch abhängig vom Typ T
            if constexpr (std::is_integral<T>::value) {
                long tmpValue = sPayload.toInt();
                if (tmpValue >= std::numeric_limits<T>::min() && tmpValue <= std::numeric_limits<T>::max()) {
                    value = static_cast<T>(tmpValue);
                    conversionSuccess = true;
                }
            } else if constexpr (std::is_floating_point<T>::value) {
                float tmpValue = sPayload.toFloat();
                if (tmpValue >= std::numeric_limits<T>::lowest() && tmpValue <= std::numeric_limits<T>::max()) {
                    value = static_cast<T>(tmpValue);
                    conversionSuccess = true;
                }
            }

            if (conversionSuccess) {
                *cfg = value;
                log->addProperty("v", value);  // Runden nur, wenn T nicht Ganzzahl ist
                return true;
            } else {
                log->addProperty("v", F("Fehler: Der Wert passt nicht in den Ziel-Typ T"));
                return false;
            }
        }
        return false;
    }

    /*template <typename T>
    bool checkIntegerProperty(const char *tmpTopic, const char *subTopic, const uint8_t *payload, size_t len, T *cfg, DynamicJsonHandler *log) {
        // Überprüfe, ob das Thema übereinstimmt
        if (strncmp(tmpTopic, subTopic, strlen(subTopic)) == 0) {
            // Konvertiere payload in einen String und dann in Zahl
            String sPayload = String((const char*)payload).substring(0, len);

            // Variablen zum Speichern des Werts
            T value;
            bool conversionSuccess = false;

            // Führe die Konvertierung durch abhängig vom Typ T
            if constexpr (std::is_integral<T>::value) {
                long tmpValue = sPayload.toInt();
                if (tmpValue >= std::numeric_limits<T>::min() && tmpValue <= std::numeric_limits<T>::max()) {
                    value = static_cast<T>(tmpValue);
                    conversionSuccess = true;
                }
            } else if constexpr (std::is_floating_point<T>::value) {
                float tmpValue = sPayload.toFloat();
                if (tmpValue >= std::numeric_limits<T>::min() && tmpValue <= std::numeric_limits<T>::max()) {
                    value = static_cast<T>(tmpValue);
                    conversionSuccess = true;
                }
            }

            if (conversionSuccess) {
                *cfg = value;
                log->addProperty("v", value);  // Runden nur, wenn T nicht Ganzzahl ist
                return true;
            } else {
                log->addProperty("v", F("Fehler: Der Wert passt nicht in den Ziel-Typ T"));
                return false;
            }
        }
        return false;
    }*/

    bool checkCharProperty(const std::string& tmpTopic, const std::string& subTopic, const std::string& payload, char* cfg, int cfgSize, DynamicJsonHandler* log);
    //bool checkCharProperty(const char *tmpTopic, const char *subTopic, const uint8_t *payload, size_t len, char *cfg, int cfgSize, DynamicJsonHandler *log);
    bool checkBoolProperty(const std::string& tmpTopic, const std::string& subTopic, const std::string& payload, bool *cfg, DynamicJsonHandler *log);
    //bool checkBoolProperty(const char *tmpTopic, const char *subTopic, const uint8_t *payload, size_t len, bool *cfg, DynamicJsonHandler *log);
    bool matchTopic(const std::string& filter, const std::string& topic);
    //bool matchTopic(const char* filter, const char* topic);
    std::string extractPlusPart(const std::string& filter, const std::string& topic);
    //String extractPlusPart(const char* filter, const char* topic);
}

#endif /*__MQTT_HELPER_H__*/