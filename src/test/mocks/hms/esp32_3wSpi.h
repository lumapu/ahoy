//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once
#include <algorithm>
#include "Cmt2300aHardware.h"

class esp32_3wSpi {
    public:
        bool mInitialized = false;
        bool isInitialized() const { return mInitialized; }
        void init(uint8_t, uint8_t, uint8_t, uint8_t) { mInitialized = true; }

        void writeReg(uint8_t addr, uint8_t val) {
            gMock.registers[addr] = val;
            if (gMock.onWriteReg)
                gMock.onWriteReg(addr, val);
        }

        uint8_t readReg(uint8_t addr) {
            if (gMock.onReadReg)
                return gMock.onReadReg(addr);
            return gMock.registers[addr];
        }

        void writeFifo(const uint8_t buf[], uint8_t len) {
            for (uint8_t i = 0; i < len; ++i) {
                gMock.txFifoWritten.push_back(buf[i]);
            }
        }

        void readFifo(uint8_t buf[], uint8_t* len, uint8_t maxlen) {
            if (gMock.rxFifoData.empty()) {
                *len = 0;
                return;
            }
            *len            = gMock.rxFifoData[0];
            uint8_t copyLen = std::min<uint8_t>(maxlen - 1, gMock.rxFifoData.size() - 1);
            for (uint8_t i = 0; i < copyLen; ++i) {
                buf[i] = gMock.rxFifoData[i + 1];
            }
        }
};
