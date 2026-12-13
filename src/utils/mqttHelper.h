//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __MQTTHELPER_HPP__
#define __MQTTHELPER_HPP__

#include <Arduino.h>
#include <cstdint>
#include <cstring>
#include <stdio.h>
#include <stdlib.h>
#include "utils/DebugPrint.hpp"
#include "utils/helper.h"
#include <limits>

#include <string>
#include <type_traits>
#include <vector>
#include <algorithm>
#include <cctype>



namespace mqttHelper {



    std::vector<std::string> splitTopic(const std::string& topic, char delimiter = '/');



    bool getBoolProperty(const std::string& payload, bool *cfg, int cfgSize);



    bool getCharProperty(const std::string& payload, char *cfg, int cfgSize);



    template <typename T>
    bool getIntProperty(const std::string& payload, T* cfg, int cfgSize) {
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
                return true;
            }
        Log.warn(DebugPrint::Function::Mqtt, "Fehler: Der Wert passt nicht in den Ziel-Typ T");
        return false;
    }



    // template <typename T>
    // bool checkIntegerProperty(const std::string& tmpTopic, const std::string& subTopic, const std::string& payload, T* cfg, DynamicJsonHandler *log) {
    //     // Überprüfe, ob das Thema übereinstimmt
    //     if(tmpTopic.compare(subTopic) == 0) {
    //         // Konvertiere payload in einen String und dann in Zahl
    //         String sPayload = String(payload.c_str());

    //         // Variablen zum Speichern des Werts
    //         T value;
    //         bool conversionSuccess = false;

    //         // Führe die Konvertierung durch abhängig vom Typ T
    //         if constexpr (std::is_integral<T>::value) {
    //             long tmpValue = sPayload.toInt();
    //             if (tmpValue >= std::numeric_limits<T>::min() && tmpValue <= std::numeric_limits<T>::max()) {
    //                 value = static_cast<T>(tmpValue);
    //                 conversionSuccess = true;
    //             }
    //         } else if constexpr (std::is_floating_point<T>::value) {
    //             float tmpValue = sPayload.toFloat();
    //             if (tmpValue >= std::numeric_limits<T>::lowest() && tmpValue <= std::numeric_limits<T>::max()) {
    //                 value = static_cast<T>(tmpValue);
    //                 conversionSuccess = true;
    //             }
    //         }

    //         if (conversionSuccess) {
    //             *cfg = value;
    //             log->addProperty("v", value);  // Runden nur, wenn T nicht Ganzzahl ist
    //             return true;
    //         } else {
    //             log->addProperty("v", F("Fehler: Der Wert passt nicht in den Ziel-Typ T"));
    //             return false;
    //         }
    //     }
    //     return false;
    // }



    // bool checkCharProperty(const std::string& tmpTopic, const std::string& subTopic, const std::string& payload, char* cfg, int cfgSize, DynamicJsonHandler* log);



    // bool checkBoolProperty(const std::string& tmpTopic, const std::string& subTopic, const std::string& payload, bool *cfg, DynamicJsonHandler *log);



    bool matchTopic(const std::string& filter, const std::string& topic);
    bool matchTopic(const std::vector<std::string>& filterParts, const std::vector<std::string>& topicParts);



    std::string extractPlusPart(const std::string& filter, const std::string& topic);



} /*EMD namespace*/

#endif /*__MQTTHELPER_HPP__*/
