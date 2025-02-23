//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __JSON_HELPER_HPP__
#define __JSON_HELPER_HPP__

#include <ArduinoJson.h>

namespace jsonHelper {
    float evaluateJsonExpression(DynamicJsonDocument& jsonDoc, const String& expr);
    float parseFactor(DynamicJsonDocument& jsonDoc, const String& expr, int& index);
    float parseTerm(DynamicJsonDocument& jsonDoc, const String& expr, int& index);
    float parseExpression(DynamicJsonDocument& jsonDoc, const String& expr, int& index);
}

#endif /*__JSON_HELPER_HPP__*/