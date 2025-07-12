#include <vector>
#include <string>
#include <sstream>

#include "mqttHelper.h"

namespace mqttHelper {

    std::vector<std::string> splitTopic(const std::string& topic, char delimiter)
    {
        std::vector<std::string> parts;
        std::stringstream ss(topic);
        std::string item;

        while (std::getline(ss, item, delimiter)) {
            if (!item.empty())  // optional: ignoriert leere Teile (z. B. doppelte '/')
                parts.push_back(item);
        }

        return parts;
    }

    bool getBoolProperty(const std::string& payload, bool *cfg, int cfgSize, DynamicJsonHandler *log) {
        if (payload == "1" || payload == "true") {
            *cfg = true;
//                log->addProperty("v", *cfg);
            return true;
        } else if (payload == "0" || payload == "false") {
            *cfg = false;
//                log->addProperty("v", *cfg);
            return true;
        }
        Log.warn(F("Payload is not a valid boolean value"));
//                log->addProperty("v", "payload error");
        return false;
    }

    bool getCharProperty(const std::string& payload, char *cfg, int cfgSize, DynamicJsonHandler *log) {
        cfg[0] = '\0';
        strncpy(cfg, payload.c_str(), cfgSize - 1);
        cfg[cfgSize - 1] = '\0';

        log->addProperty("v", cfg);

        return true;
    }

    bool checkCharProperty(const std::string& tmpTopic, const std::string& subTopic, const std::string& payload, char *cfg, int cfgSize, DynamicJsonHandler *log) {
        if(tmpTopic.compare(subTopic) == 0) {
            String sPayload = String(payload.c_str());

            strncpy(cfg, sPayload.c_str(), cfgSize - 1);
            cfg[cfgSize - 1] = '\0';

            log->addProperty("v", cfg);

            return true;
        }

        return false;
    }

    /*bool checkCharProperty(const char *tmpTopic, const char *subTopic, const uint8_t *payload, size_t len, char *cfg, int cfgSize, DynamicJsonHandler *log) {
        // Check if tmpTopic starts with subTopic
        if (strncmp(tmpTopic, subTopic, strlen(subTopic)) == 0) {
            // Convert payload to a String instance
            String sPayload = String((const char*)payload).substring(0, len);

            // Copy the String into cfg and ensure cfg is null-terminated
            strncpy(cfg, sPayload.c_str(), cfgSize - 1);
            cfg[cfgSize - 1] = '\0';  // Ensure cfg is null-terminated

            // Add the property to the log
            log->addProperty("v", cfg);

            return true;  // Successfully processed the property
        }

        return false;  // Did not process the property
    }*/

    bool checkBoolProperty(const std::string& tmpTopic, const std::string& subTopic, const std::string& payload, bool *cfg, DynamicJsonHandler *log) {
        if(tmpTopic.compare(subTopic) == 0) {
            String sPayload = String(payload.c_str());

            if (sPayload == "1" || sPayload == "true") {
                *cfg = true;
                log->addProperty("v", *cfg);
            } else if (sPayload == "0" || sPayload == "false") {
                *cfg = false;
                log->addProperty("v", *cfg);
            } else {
                Log.warn(F("Payload is not a valid boolean value"));
                log->addProperty("v", "payload error");
            }
            return true;
        }
        return false;
    }

    /*bool checkBoolProperty(const char *tmpTopic, const char *subTopic, const uint8_t *payload, size_t len, bool *cfg, DynamicJsonHandler *log) {
        if (strncmp(tmpTopic, subTopic, strlen(subTopic)) == 0) {
            String sPayload = String((const char*)payload).substring(0, len);

            if (sPayload == "1" || sPayload == "true") {
                *cfg = true;
                log->addProperty("v", *cfg);
            } else if (sPayload == "0" || sPayload == "false") {
                *cfg = false;
                log->addProperty("v", *cfg);
            } else {
                Log.warn(F("Payload is not a valid boolean value"));
                log->addProperty("v", "payload error");
            }
            return true;
        }
        return false;
    }*/

    bool matchTopic(const std::string& filter, const std::string& topic) {
        std::string fStr = std::string(filter);
        std::string tStr = std::string(topic.c_str());

        int fIndex = 0, tIndex = 0;
        while (true) {
            int fEnd = fStr.find_first_of('/', fIndex);
            int tEnd = tStr.find_first_of('/', tIndex);

            if (fEnd == -1) fEnd = fStr.length();
            if (tEnd == -1) tEnd = tStr.length();

            std::string fToken = fStr.substr(fIndex, fEnd);
            std::string tToken = tStr.substr(tIndex, tEnd);

            // Ende erreicht
            if (fToken.length() == 0 && tToken.length() == 0) break;

            if (fToken == "#") return true; // '#' matched alles danach
            if (fToken != "+" && fToken != tToken) return false;

            // Weiter zum nächsten Level
            if (fEnd == fStr.length() && tEnd == tStr.length()) return true;
            if (fEnd == fStr.length() || tEnd == tStr.length()) return false;

            fIndex = fEnd + 1;
            tIndex = tEnd + 1;
        }

        return true;
    }

    /*bool matchTopic(const char* filter, const char* topic) {
        String fStr = String(filter);
        String tStr = String(topic);

        int fIndex = 0, tIndex = 0;
        while (true) {
            int fEnd = fStr.indexOf('/', fIndex);
            int tEnd = tStr.indexOf('/', tIndex);

            if (fEnd == -1) fEnd = fStr.length();
            if (tEnd == -1) tEnd = tStr.length();

            String fToken = fStr.substring(fIndex, fEnd);
            String tToken = tStr.substring(tIndex, tEnd);

            // Ende erreicht
            if (fToken.length() == 0 && tToken.length() == 0) break;

            if (fToken == "#") return true; // '#' matched alles danach
            if (fToken != "+" && fToken != tToken) return false;

            // Weiter zum nächsten Level
            if (fEnd == fStr.length() && tEnd == tStr.length()) return true;
            if (fEnd == fStr.length() || tEnd == tStr.length()) return false;

            fIndex = fEnd + 1;
            tIndex = tEnd + 1;
        }

        return true;
    }*/

    std::string extractPlusPart(const std::string& filter, const std::string& topic) {
        std::string fStr = std::string(filter);
        std::string tStr = std::string(topic.c_str());

        int fIndex = 0, tIndex = 0;
        while (true) {
            int fEnd = fStr.find_first_of('/', fIndex);
            int tEnd = tStr.find_first_of('/', tIndex);

            if (fEnd == -1) fEnd = fStr.length();
            if (tEnd == -1) tEnd = tStr.length();

            std::string fToken = fStr.substr(fIndex, fEnd);
            std::string tToken = tStr.substr(tIndex, tEnd);

            if (fToken == "+") {
                return tToken;
            }

            if (fEnd == fStr.length() || tEnd == tStr.length()) {
                break;
            }

            fIndex = fEnd + 1;
            tIndex = tEnd + 1;
        }

        return "";
    }

    /*String extractPlusPart(const char* filter, const char* topic) {
        String fStr = String(filter);
        String tStr = String(topic);

        int fIndex = 0, tIndex = 0;
        while (true) {
            int fEnd = fStr.indexOf('/', fIndex);
            int tEnd = tStr.indexOf('/', tIndex);

            if (fEnd == -1) fEnd = fStr.length();
            if (tEnd == -1) tEnd = tStr.length();

            String fToken = fStr.substring(fIndex, fEnd);
            String tToken = tStr.substring(tIndex, tEnd);

            if (fToken == "+") {
                return tToken;
            }

            if (fEnd == fStr.length() || tEnd == tStr.length()) {
                break;
            }

            fIndex = fEnd + 1;
            tIndex = tEnd + 1;
        }

        return "";
    }*/

}
// --- END Namespace ---

    /** checkProperty
     *
     */
/*
    // final function what "all" combines other function into one
    template <typename T>
    bool checkProperty(const char *tmpTopic, const char *subTopic, const uint8_t *payload, size_t len, T *cfg, DynamicJsonHandler *log) {
        if (strncmp(tmpTopic, subTopic, strlen(subTopic)) == 0) {
            String sPayload = String((const char*)payload).substring(0, len);

            // Überprüfung und Zuweisung je nach Typ T
            if constexpr (std::is_integral_v<T>) {
                T value;
                sscanf(sPayload.c_str(), "%lld", &value);  // Beachte "%lld" für int64_t und uint64_t
                if (value <= std::numeric_limits<T>::max() && value >= std::numeric_limits<T>::min()) {
                    *cfg = value;
                } else {
                    log->addProperty("v", F("Fehler: Der Wert passt nicht in den Ziel-Typ T"));
                    return false;
                }
            } else if constexpr (std::is_same_v<T, bool>) {
                *cfg = (sPayload == "1" || sPayload == "true");
                if (*cfg) {
                    log->addProperty("v", "true");
                } else {
                    log->addProperty("v", "false");
                }
            } else if constexpr (std::is_same_v<T, char*> || std::is_same_v<T, const char*>) {
                strncpy(*cfg, sPayload.c_str(), cfgSize - 1);
                (*cfg)[cfgSize - 1] = '\0';
            } else {
                // Handle andere Datentypen
                return false;
            }

            // Füge die Eigenschaft zum Log hinzu
            log->addProperty("v", sPayload.c_str());

            return true;
        }

        return false;
    }
*/

