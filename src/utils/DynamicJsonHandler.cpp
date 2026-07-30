#include "DynamicJsonHandler.h"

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
