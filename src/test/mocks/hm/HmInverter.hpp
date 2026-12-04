//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#include <cstdint>

class Inverter {
public:
    enum class InverterStatus : uint8_t;

    struct Info {
        uint16_t firmwareVersion = 0;
    } info;

    explicit Inverter(uint8_t index = 0) : mIndex(index) {}

    void setIndex(uint8_t index) { mIndex = index; }
    uint8_t getIndex() const { return mIndex; }

private:
    uint8_t mIndex;
};
