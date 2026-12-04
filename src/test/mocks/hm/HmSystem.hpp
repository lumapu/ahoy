//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#include <vector>

#include "hm/HmInverter.hpp"
#include "hm/hmDefines.h"
#include "hm/common/AhoyTypes.hpp"

constexpr auto AbsolutNonPersistent = static_cast<uint16_t>(AhoyLib::ActivePowerControlType::AbsolutNonPersistent);

class HmSystem {
public:
    Inverter* findInverterById(uint8_t id) {
        if (inverter.getIndex() == id)
            return &inverter;
        return secondInverter.getIndex() == id ? &secondInverter : nullptr;
    }

private:
    Inverter inverter;
    Inverter secondInverter{1};
};

class IApp {
public:
    struct Request {
        HmSubControlCmd command;
        uint16_t limitInTenthsOfWatts;
    };
    std::vector<Request> requests;
    bool acceptRequest = true;

    bool setControlRequest(Inverter* inverter, uint8_t command) {
        requests.push_back({static_cast<HmSubControlCmd>(command), inverter->powerLimitSetPoint.first});
        return acceptRequest;
    }
};
