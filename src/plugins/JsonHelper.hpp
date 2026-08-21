//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __JSONHELPER_HPP__
#define __JSONHELPER_HPP__

#include <ArduinoJson.h>

namespace jsonHelper {
    float evaluateJsonExpression(JsonDocument& jsonDoc, const std::string& expr);
    float parseFactor(JsonDocument& jsonDoc, const std::string& expr, int& index);
    float parseTerm(JsonDocument& jsonDoc, const std::string& expr, int& index);
    float parseExpression(JsonDocument& jsonDoc, const std::string& expr, int& index);

    std::string trim(const std::string& s);
}

#endif /*__JSONHELPER_HPP__*/
