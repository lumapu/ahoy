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

    bool  getValueFromJson(JsonDocument& jsonDoc, const std::string& path, float& value);
    float parseFactor(JsonDocument& jsonDoc, const std::string& expr, int& index, bool& ok);
    float parseTerm(JsonDocument& jsonDoc, const std::string& expr, int& index, bool& ok);
    float parseExpression(JsonDocument& jsonDoc, const std::string& expr, int& index, bool& ok);
    bool  evaluateJsonExpression(JsonDocument& jsonDoc, const std::string& expr, float& result);
}

#endif /*__JSONHELPER_HPP__*/
