//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "utils/DynamicJsonHandler.h"

#ifdef TEST
DynamicJsonHandler::DynamicJsonHandler() = default;

String DynamicJsonHandler::toString() {
    if (doc.isNull()) return "{}";
    String jsonString;
    serializeJson(doc, jsonString);
    return jsonString;
}

void DynamicJsonHandler::clear() {
    doc.clear();
}

size_t DynamicJsonHandler::size() const {
    return measureJson(doc);
}
#endif