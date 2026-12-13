//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "plugins/JsonHelper.hpp"
#include "utils/mqttHelper.h"

#include <cerrno>
#include <cstdlib>
#include <charconv>
#include <climits>
#include <cmath>

namespace jsonHelper {

// float getValueFromJson(JsonDocument& jsonDoc, const String& path) {
//     String trimmedPath = path;
//     trimmedPath.trim();
//     JsonVariant var = jsonDoc;
//     int pos;

//     while ((pos = trimmedPath.indexOf('.')) != -1) {
//         String key = trimmedPath.substring(0, pos);
//         trimmedPath = trimmedPath.substring(pos + 1);

//         if (key.endsWith("]")) { // Falls es ein Array ist (z. B. emeters[0])
//             int bracketPos = key.indexOf('[');
//             String arrayKey = key.substring(0, bracketPos);
//             int index = key.substring(bracketPos + 1, key.length() - 1).toInt();

//             var = var[arrayKey][index]; // Hole den Index-Wert aus dem Array
//         } else {
//             var = var[key];
//         }
//     }

//     var = var[trimmedPath]; // Letztes Element im Pfad

//     if (var.is<float>()) {
//         return var.as<float>();
//     } else if (var.is<int>()) {
//         return var.as<int>();
//     }

//     return 0.0; // Falls kein gültiger Wert gefunden wurde
// }

float getValueFromJson(JsonDocument& jsonDoc, const std::string& path) {
    std::string trimmedPath = trim(path);
    JsonVariant var         = jsonDoc;
    int pos;

    while ((pos = trimmedPath.find_first_of('.')) != std::string::npos) {
        std::string key = trimmedPath.substr(0, pos);
        trimmedPath     = trimmedPath.substr(pos + 1);

        if (key.find_first_of(':') != std::string::npos) { // **Fix:** Nur wenn `:` ein Key-Teil ist, wird es behandelt
            var = var[key];
        } else if (key[key.length() - 1] == ']') { // Falls es ein Array ist (z. B. em:0)
            const size_t bracketPos = key.find_first_of('[');
            if (bracketPos == std::string::npos)
                return 0.0; // ungültiger Array-Pfad
            std::string arrayKey       = key.substr(0, bracketPos);
            const std::string indexStr = key.substr(bracketPos + 1);
            char* endPtr               = nullptr;
            errno                      = 0;
            const long parsedIndex     = std::strtol(indexStr.c_str(), &endPtr, 10);
            if (endPtr == indexStr.c_str() || errno == ERANGE || parsedIndex < 0 || parsedIndex > INT_MAX)
                return 0.0; // ungültiger Array-Index
            int index = static_cast<int>(parsedIndex);

            var = var[arrayKey][index]; // Hole den Index-Wert aus dem Array
        } else {
            var = var[key];
        }
    }

    var = var[trimmedPath]; // Letztes Element im Pfad

    if (var.is<float>()) {
        return var.as<float>();
    } else if (var.is<int>()) {
        return var.as<float>();
    }

    return 0.0; // Falls kein gültiger Wert gefunden wurde
}

// Parse Faktoren: Einzelwerte oder geklammerte Ausdrücke
// float parseFactor(JsonDocument& jsonDoc, const String& expr, int& index) {
//     while (index < expr.length() && isspace(expr[index])) index++; // Leerzeichen überspringen

//     if (expr[index] == '(') { // Falls der Ausdruck eine Klammer enthält
//         index++;
//         float result = parseExpression(jsonDoc, expr, index);
//         index++; // ')' überspringen
//         return result;
//     }

//     // Prüfen, ob es sich um eine Zahl handelt (Zahlen direkt erkennen)
//     if (isdigit(expr[index]) || expr[index] == '.') {
//         int start = index;
//         while (index < expr.length() && (isdigit(expr[index]) || expr[index] == '.')) {
//             index++;
//         }
//         return expr.substring(start, index).toFloat(); // Zahl extrahieren und zurückgeben
//     }

//     // Falls keine Zahl: JSON-Pfad auswerten
//     int start = index;
//     while (index < expr.length() && (isalnum(expr[index]) || expr[index] == '.' || expr[index] == '_' || expr[index]
//     == '[' || expr[index] == ']')) {
//         index++;
//     }

//     String path = expr.substring(start, index);
//     return getValueFromJson(jsonDoc, path);
// }

float parseFactor(JsonDocument& jsonDoc, const std::string& expr, int& index) {
    while (index < expr.length() && isspace(expr[index]))
        index++; // Leerzeichen überspringen

    if (expr[index] == '(') {                                 // Falls Klammer beginnt
        index++;                                              // '(' überspringen
        float result = parseExpression(jsonDoc, expr, index); // Klammer-Inhalt berechnen
        while (index < expr.length() && isspace(expr[index]))
            index++; // Leerzeichen nach Klammer überspringen
        if (expr[index] == ')')
            index++; // ')' überspringen
        return result;
    }

    int start = index;
    // **Hier `:` als erlaubtes Zeichen hinzufügen!**
    while (index < expr.length() && (isalnum(expr[index]) || expr[index] == '.' || expr[index] == '_' ||
                                     expr[index] == '[' || expr[index] == ']' || expr[index] == ':')) {
        index++;
    }

    std::string path = expr.substr(start, index - start);
    if (path.length() > 0 && isdigit(path[0])) { // Falls Zahl statt JSON-Pfad
        errno              = 0;
        const float number = std::strtof(path.c_str(), nullptr);
        if (errno == ERANGE)
            return 0.0f;
        return number;
    }

    return getValueFromJson(jsonDoc, path);
}

// // Parse Terme: Multiplikation und Division
// float parseTerm(JsonDocument& jsonDoc, const String& expr, int& index) {
//     float value = parseFactor(jsonDoc, expr, index);

//     while (index < expr.length()) {
//         while (index < expr.length() && isspace(expr[index])) index++; // Leerzeichen überspringen

//         char op = expr[index];
//         if (op != '*' && op != '/') break;

//         index++; // Operator überspringen

//         float nextValue = parseFactor(jsonDoc, expr, index);
//         if (op == '*') value *= nextValue;
//         else if (op == '/' && nextValue != 0) value /= nextValue; // Division durch 0 vermeiden
//     }

//     return value;
// }

float parseTerm(JsonDocument& jsonDoc, const std::string& expr, int& index) {
    float value = parseFactor(jsonDoc, expr, index); // Erster Wert oder Klammerausdruck holen

    while (index < expr.length()) {
        while (index < expr.length() && isspace(expr[index]))
            index++; // Leerzeichen überspringen

        char op = expr[index];
        if (op != '*' && op != '/')
            break; // Falls kein * oder / kommt, Abbruch

        index++; // Operator überspringen

        float nextValue = parseFactor(jsonDoc, expr, index); // Nächsten Wert oder Klammerausdruck holen
        if (op == '*')
            value *= nextValue;
        else if (op == '/' && nextValue != 0)
            value /= nextValue; // Division durch 0 vermeiden
    }

    return value;
}

// Parse Ausdruck: Addition und Subtraktion
float parseExpression(JsonDocument& jsonDoc, const std::string& expr, int& index) {
    float value = parseTerm(jsonDoc, expr, index);

    while (index < expr.length()) {
        while (index < expr.length() && isspace(expr[index]))
            index++; // Leerzeichen überspringen

        char op = expr[index];
        if (op != '+' && op != '-')
            break;

        index++; // Operator überspringen

        float nextValue = parseTerm(jsonDoc, expr, index);
        if (op == '+')
            value += nextValue;
        else if (op == '-')
            value -= nextValue;
    }

    return value;
}

// Hauptfunktion zur Auswertung des JSON-Ausdrucks
float evaluateJsonExpression(JsonDocument& jsonDoc, const std::string& expr) {
    int index = 0;
    return parseExpression(jsonDoc, expr, index);
}

std::string trim(const std::string& s) {
    size_t start = 0;
    while (start < s.length() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }

    size_t end = s.length();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }

    return s.substr(start, end - start);
}

// Pfad auflösen; true = Pfad existiert und enthält eine Zahl
bool getValueFromJson(JsonDocument& jsonDoc, const std::string& path, float& value) {
    std::string trimmedPath = trim(path);
    JsonVariantConst var    = jsonDoc; // read-only, legt keine Knoten an
    size_t pos;

    while ((pos = trimmedPath.find('.')) != std::string::npos) {
        std::string key = trimmedPath.substr(0, pos);
        trimmedPath     = trimmedPath.substr(pos + 1);

        if (key.find(':') != std::string::npos) {
            var = var[key];
        } else if (!key.empty() && key.back() == ']') { // Array, z. B. emeters[0]
            size_t bracketPos = key.find('[');
            if (bracketPos == std::string::npos)
                return false;

            int index            = 0;
            const char* start    = key.data() + bracketPos + 1;
            const char* end      = key.data() + key.size() - 1;
            const auto [ptr, ec] = std::from_chars(start, end, index, 10);
            if (ec != std::errc {} || ptr != end || index < 0)
                return false; // ungültiger Array-Index

            std::string arrayKey = key.substr(0, bracketPos);
            var                  = var[arrayKey][index];
        } else {
            var = var[key];
        }

        if (var.isNull())
            return false; // Zwischenknoten fehlt
    }

    var = var[trimmedPath]; // Letztes Element im Pfad

    if (var.is<float>() || var.is<int>()) {
        value = var.as<float>();
        return true;
    }
    return false; // nicht vorhanden oder keine Zahl
}

float parseFactor(JsonDocument& jsonDoc, const std::string& expr, int& index, bool& ok) {
    while (index < expr.length() && isspace(expr[index]))
        index++;

    if (expr[index] == '-') { // unäres Minus (-x)
        index++;
        return -parseFactor(jsonDoc, expr, index, ok);
    }

    if (expr[index] == '(') {
        index++;
        float result = parseExpression(jsonDoc, expr, index, ok);
        while (index < expr.length() && isspace(expr[index]))
            index++;
        if (expr[index] == ')')
            index++;
        return result;
    }

    int start = index;
    while (index < expr.length() && (isalnum(expr[index]) || expr[index] == '.' || expr[index] == '_' ||
                                     expr[index] == '[' || expr[index] == ']' || expr[index] == ':')) {
        index++;
    }

    std::string path = expr.substr(start, index - start); // Länge, nicht Endposition!
    if (path.empty()) {
        ok = false;
        return 0.0f;
    }

    if (isdigit(path[0])) { // Zahl statt JSON-Pfad
        char* endPtr       = nullptr;
        errno              = 0;
        const float number = std::strtof(path.c_str(), &endPtr);
        if (endPtr == path.c_str() || *endPtr != '\0' || errno == ERANGE) {
            ok = false;
            return 0.0f;
        }
        return number;
    }

    float value = 0.0f;
    if (!getValueFromJson(jsonDoc, path, value))
        ok = false;
    return value;
}

float parseTerm(JsonDocument& jsonDoc, const std::string& expr, int& index, bool& ok) {
    float value = parseFactor(jsonDoc, expr, index, ok);

    while (index < expr.length()) {
        while (index < expr.length() && isspace(expr[index]))
            index++;

        char op = expr[index];
        if (op != '*' && op != '/')
            break;
        index++;

        float nextValue = parseFactor(jsonDoc, expr, index, ok);
        if (op == '*')
            value *= nextValue;
        else if (op == '/' && nextValue != 0)
            value /= nextValue;
    }
    return value;
}

float parseExpression(JsonDocument& jsonDoc, const std::string& expr, int& index, bool& ok) {
    float value = parseTerm(jsonDoc, expr, index, ok);

    while (index < expr.length()) {
        while (index < expr.length() && isspace(expr[index]))
            index++;

        char op = expr[index];
        if (op != '+' && op != '-')
            break;
        index++;

        float nextValue = parseTerm(jsonDoc, expr, index, ok);
        if (op == '+')
            value += nextValue;
        else
            value -= nextValue;
    }
    return value;
}

// true = all paths in the expression found, result is valid
bool evaluateJsonExpression(JsonDocument& jsonDoc, const std::string& expr, float& result) {
    // A leading "+." selects a direct field of an unnamed root object.
    if (expr.compare(0, 2, "+.") == 0) {
        const std::string field = expr.substr(2);
        if (field.empty() ||
            field.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") !=
                std::string::npos)
            return false;

        bool found      = false;
        float candidate = 0.0f;

        for (const auto& entry : jsonDoc.as<JsonObjectConst>()) {
            if (!entry.value().is<JsonObjectConst>())
                continue;

            JsonVariantConst member = entry.value()[field];
            if (member.isNull())
                continue;

            // Abort immediately if the field exists multiple times (even if the type doesn't match)
            if (found)
                return false;

            if (member.is<bool>() || !(member.is<float>() || member.is<int>()))
                return false;

            float val = member.as<float>();
            if (!std::isfinite(val))
                return false;

            candidate = val;
            found     = true;
        }

        if (found)
            result = candidate;
        return found;
    }

    int index = 0;
    bool ok   = true;
    result    = parseExpression(jsonDoc, expr, index, ok);
    return ok;
}

} // namespace jsonHelper
