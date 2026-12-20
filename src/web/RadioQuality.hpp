// Shared Lossrate counters used by page headers and both live WebSockets.
#pragma once

#include "hm/HmSystem.hpp"
#include <ArduinoJson.h>

inline void addRadioQuality(JsonObject obj, HmSystem* sys) {
    uint32_t values[8] = {}; // NRF TX lost/sent, RX lost/sent; then CMT
    sys->loopThroughInverters([&](Inverter* iv) {
        if (!iv->enable)
            return;
        const auto type = iv->getRadioType();
        if (type != Radio::Type::NRF && type != Radio::Type::CMT)
            return;
        if (Inverter::InverterStatus::Off == iv->getStatus())
            return;
        const unsigned i = type == Radio::Type::NRF ? 0 : 4;
        const auto& s    = iv->radioStatistics;
        if (s.ivSent > 0 && s.ivLoss <= s.ivSent) {
            values[i] += s.ivLoss;
            values[i + 1] += s.ivSent;
        }
        if (s.dtuSent > 0 && s.dtuLoss <= s.dtuSent) {
            values[i + 2] += s.dtuLoss;
            values[i + 3] += s.dtuSent;
        }
    });
    JsonArray a = obj["radio"].to<JsonArray>();
    for (auto v : values)
        a.add(v);
}
