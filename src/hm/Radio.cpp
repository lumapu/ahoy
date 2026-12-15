//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "hm/Radio.hpp"
#include "hm/hmDefines.h"
#include "hm/HmInverter.hpp"

Radio::Radio()
    : Component {Component::Type::Radio}

    , irqOk {IrqStatus::Unknown}
    , serialDebug {false}
    , privacyMode {true}
    , printWholeTrace {false}
    , irqRcvd {false}
    , dtuSn {generateDtuSn()}
    , lastFrameCallback {nullptr}

    , txRetriesNext {15}

    , bufCtrl {} //, multiFrameRequest {}
    , multiFrameInverter {nullptr} {
    this->preventLoopCall = true; // prevent loop call from component control
    request.setDtuSn(dtuSn);
}

void Radio::setLastFrameCallback(LastFrameCallback cb) { this->lastFrameCallback = cb; }

void Radio::setDebugOptions(bool serialDebug, bool privacyMode, bool printWholeTrace) {
    this->serialDebug     = serialDebug;
    this->privacyMode     = privacyMode;
    this->printWholeTrace = printWholeTrace;
}

void Radio::handleIntr() {
    this->irqRcvd = true;
    this->irqOk   = IrqStatus::Ok;
}

Radio::IrqStatus Radio::getIrqStatus() const { return this->irqOk; }

uint32_t Radio::getDTUSn(void) const { return this->dtuSn; }

void Radio::pushReceivedFrame(const packet_t& packet) {
    std::lock_guard<std::mutex> lock(bufCtrlMutex);
    bufCtrl.push(packet);
}

std::queue<packet_t> Radio::takeReceivedFrames() {
    std::queue<packet_t> buffer;
    {
        std::lock_guard<std::mutex> lock(bufCtrlMutex);
        std::swap(bufCtrl, buffer);
    }
    return buffer;
}

uint32_t Radio::generateDtuSn() {
    uint32_t chipID = 0;
#ifdef ESP32
    chipID = (ESP.getEfuseMac() & 0xffffffff);
#else
    chipID = ESP.getChipId();
#endif

    uint32_t retval = 0;
    for (int i = 0; i < (7 << 2); i += 4) {
        uint8_t t = (chipID >> i) & 0x0f;
        if (t > 0x09)
            t -= 6;
        retval |= (t << i);
    }
    retval |= 0x80000000; // the first digit is an 8 for DTU production year 2022, the rest is filled with the ESP
                          // chipID in decimal

    return retval;
}