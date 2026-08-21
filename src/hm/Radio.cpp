//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "Radio.hpp"
#include "../hm/hmDefines.h"
#include "../hm/HmInverter.hpp"

Radio::Radio()
    : Component {Component::Type::Radio}

    , irqOk {IrqStatus::Unknown}
    , serialDebug {false}
    , privacyMode {true}
    , printWholeTrace {false}
    , irqRcvd {false}
    , dtuSn {generateDtuSn()}

    , txRetriesNext {15}
    , framesExpected {0x0c}

    , bufCtrl {}
    , multiFrameRequest {}
{
    this->preventLoopCall = true; // prevent loop call from component control
    request.setDtuSn(dtuSn);
}

void Radio::setDebugOptions(bool serialDebug, bool privacyMode, bool printWholeTrace) {
    this->serialDebug     = serialDebug;
    this->privacyMode     = privacyMode;
    this->printWholeTrace = printWholeTrace;
}

void Radio::handleIntr() {
    this->irqRcvd = true;
    this->irqOk = IrqStatus::Ok;
}

Radio::IrqStatus Radio::getIrqStatus() const {
    return this->irqOk;
}

/*void Radio::startMultiFramePacket(Inverter *iv, uint8_t mid, const uint8_t *payload, uint16_t len, uint16_t timeout) {
    this->radioWaitTime.startTimeMonitor(timeout);

    this->multiFrameRequest.iv      = iv;
    this->multiFrameRequest.payload  = payload;
    this->multiFrameRequest.len      = len;
    this->multiFrameRequest.offset   = 0;
    this->multiFrameRequest.mid      = mid;
    this->multiFrameRequest.crc      = 0xffff;
    this->multiFrameRequest.frameId  = 1;
    this->multiFrameRequest.phase    = MultiFrameRequest::Phase::Data;

    sendMultiFrameDataChunk();
}*/

uint32_t Radio::getDTUSn(void) const {
    return this->dtuSn;
}

void Radio::setExpectedFrames(uint8_t framesExpected) {
    this->framesExpected = framesExpected;
}

uint8_t Radio::getExpectedFrames(void) const {
    return this->framesExpected;
}

std::queue<packet_t> Radio::takeReceivedFrames() {
    std::queue<packet_t> buffer;
    std::swap(bufCtrl, buffer);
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
    for(int i = 0; i < (7 << 2); i += 4) {
        uint8_t t = (chipID >> i) & 0x0f;
        if(t > 0x09)
            t -= 6;
        retval |= (t << i);
    }
    retval |= 0x80000000; // the first digit is an 8 for DTU production year 2022, the rest is filled with the ESP chipID in decimal

    return retval;
}


/*
bool Radio::continueMultiFramePacket() {
    if(!this->multiFrameRequest.isActive())
        return true; // nothing running -> treat as "done", caller proceeds normally

    if(MultiFrameRequest::Phase::Data == this->multiFrameRequest.phase) {
        this->multiFrameRequest.frameId++;
        if(this->multiFrameRequest.offset < this->multiFrameRequest.len) {
            sendMultiFrameDataChunk();
            return false; // more data frames to go
        }
        this->multiFrameRequest.phase = MultiFrameRequest::Phase::Terminator;
        sendMultiFrameTerminator();
        return false; // still waiting for the terminator's own ACK
    }

    // terminator was ACKed -> sequence complete
    this->multiFrameRequest.phase = MultiFrameRequest::Phase::Idle;
    return true;
}

void Radio::abortMultiFramePacket() {
    this->multiFrameRequest.phase = MultiFrameRequest::Phase::Idle;
}

void Radio::sendMultiFrameDataChunk() {
    initPacket(this->multiFrameRequest.iv->info.radioId.u64, this->multiFrameRequest.mid, this->multiFrameRequest.frameId);

    uint8_t chunk[MultiFrameRequest::ChunkSize];
    memset(chunk, 0x00, sizeof(chunk));
    uint16_t remaining = this->multiFrameRequest.len - this->multiFrameRequest.offset;
    uint8_t chunkLen = (remaining > MultiFrameRequest::ChunkSize) ? MultiFrameRequest::ChunkSize : static_cast<uint8_t>(remaining);
    memcpy(chunk, &this->multiFrameRequest.payload[this->multiFrameRequest.offset], chunkLen);
    memcpy(&mTxBuf[10], chunk, MultiFrameRequest::ChunkSize);

    // running CRC16 over the *actual* payload bytes only, zero-padding excluded
    this->multiFrameRequest.crc = ah::crc16(chunk, chunkLen, this->multiFrameRequest.crc);
    this->multiFrameRequest.offset += chunkLen;

    sendPacket(this->multiFrameRequest.iv, 10 + MultiFrameRequest::ChunkSize, false, false); // CRC8 only, no per-frame CRC16
}

void Radio::sendMultiFrameTerminator() {
    initPacket(this->multiFrameRequest.iv->info.radioId.u64, this->multiFrameRequest.mid, this->multiFrameRequest.frameId | ALL_FRAMES);

    mTxBuf[10] = (this->multiFrameRequest.crc >> 8) & 0xff;
    mTxBuf[11] = (this->multiFrameRequest.crc     ) & 0xff;

    sendPacket(this->multiFrameRequest.iv, 12, false, false); // CRC8 only; CRC16 bytes were written manually above
}*/
