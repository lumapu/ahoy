//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __DYNAMICJSONHANDLER_HPP__
    #define __DYNAMICJSONHANDLER_HPP__

    #include <Arduino.h>
    #include <ArduinoJson.h>
    #include <string>
    #include "utils/DebugPrint.hpp"
    #include "config/Settings.h"

class DynamicJsonHandler {
    public:
        DynamicJsonHandler();
        virtual ~DynamicJsonHandler() = default;

        template <typename T> void addProperty(const std::string& key, const T& value);

        String toString();
        void clear();
        size_t size() const;

    private:
        JsonDocument doc;
};

template <typename T> void DynamicJsonHandler::addProperty(const std::string& key, const T& value) { doc[key] = value; }

#endif /*__DYNAMICJSONHANDLER_HPP__*/
