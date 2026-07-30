//-----------------------------------------------------------------------------
// 2025 Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/3.0/de/
//
// The DynamicJsonHandler class is a helper class designed to facilitate the handling of JSON documents on embedded systems such as the ESP32.
// It uses the ArduinoJson library to dynamically manage JSON data and provides functionality for adding properties,
// serializing the document, and managing storage.
//
// Written from tictrick & DanielR92
//
//-----------------------------------------------------------------------------

#ifndef __DYNAMICJSONHANDLER_H__
#define __DYNAMICJSONHANDLER_H__

#include <Arduino.h>
#include <ArduinoJson.h>
#include <string>
#include "utils/DebugPrint.hpp"
#include "../config/Settings.h"

class DynamicJsonHandler {
public:
    DynamicJsonHandler();
    virtual ~DynamicJsonHandler() = default;

    template<typename T>
    void addProperty(const std::string& key, const T& value);

    String toString();
    void clear();
    size_t size() const;

private:
    JsonDocument doc;
};

template<typename T>
void DynamicJsonHandler::addProperty(const std::string& key, const T& value) {
    doc[key] = value;
}

#endif /*__DYNAMICJSONHANDLER_H__*/
