//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __JSON_HELPER_HPP__
#define __JSON_HELPER_HPP__

#include <ArduinoJson.h>

namespace jsonHelper {
    float evaluateJsonExpression(JsonDocument& jsonDoc, const std::string& expr);
    float parseFactor(JsonDocument& jsonDoc, const std::string& expr, int& index);
    float parseTerm(JsonDocument& jsonDoc, const std::string& expr, int& index);
    float parseExpression(JsonDocument& jsonDoc, const std::string& expr, int& index);

    std::string trim(const std::string& s);
}

#endif /*__JSON_HELPER_HPP__*/