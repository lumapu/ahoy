//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once
#include <cstdint>
#include <cstring>
#include <functional>
#include <vector>

struct Cmt2300aHardwareMockState {
        uint32_t currentMillis = 0;
        uint8_t registers[256] = {0};
        std::vector<uint8_t> rxFifoData;
        std::vector<uint8_t> txFifoWritten;

        std::function<void(uint8_t addr, uint8_t val)> onWriteReg = nullptr;
        std::function<uint8_t(uint8_t addr)> onReadReg            = nullptr;
        std::function<void(uint32_t ticks)> onDelay               = nullptr;

        void reset() {
            currentMillis = 0;
            std::memset(registers, 0, sizeof(registers));
            rxFifoData.clear();
            txFifoWritten.clear();
            onWriteReg = nullptr;
            onReadReg  = nullptr;
            onDelay    = nullptr;
        }
};

inline Cmt2300aHardwareMockState gMock;
