//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#include <cstdint>
#include <string>
#include <utility>

class Inverter {
public:
    enum class InverterStatus : uint8_t;

    struct Info {
        uint16_t firmwareVersion = 0;
        uint16_t powerCapacity = 0;
    } info;

    bool enable = true;
    std::string name;
    std::pair<uint16_t, uint16_t> powerLimitSetPoint{};
    bool available = true;
    bool producing = true;
    bool checkAvailable() const { return available; }
    bool checkProducing() const { return producing; }

    explicit Inverter(uint8_t index = 0) : mIndex(index) {}

    void setIndex(uint8_t index) { mIndex = index; }
    uint8_t getIndex() const { return mIndex; }

private:
    uint8_t mIndex;
};
