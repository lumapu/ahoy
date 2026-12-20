//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_IV_FIRMWARE_UPDATE)

    #include "../NrfRadio.hpp"
    #include "../../hms/CmtRadio.hpp"

    #include "../../utils/Util.hpp"

bool CmtRadio::firmwareTxReady() { return this->cmt.isTxReady(); }

bool CmtRadio::sendFirmware(Inverter* iv, uint8_t packetId, const uint8_t* data, uint8_t dataLen) {
    if (nullptr == iv || !isChipConnected() || !firmwareTxReady())
        return false;

    uint8_t* sn      = iv->info.serial.b;
    bool transmitted = false;
    HmPacket::WriteMultiFrameArgs args {packetId, data, dataLen};
    this->request.begin(sn, HmPacketId::FirmwareDownload, args, &iv->encryption,
                        [this, iv, &transmitted](const uint8_t* payload, const uint8_t len) {
                            this->cmt.switchChannel(this->cmt.getBootCh());
                            this->catchForceChannel = false;

                            if (this->serialDebug) {
                                char msg[300];
                                uint8_t pos = snprintf(msg, 300, "(#%d) FirmwareUpdate TX %.2fMhz | ", iv->getIndex(),
                                                       this->cmt.getFreqKhz() / 1000.0f);
                                if (this->printWholeTrace)
                                    Util::dumpPayload(
                                        &msg[pos], 300 - pos, payload, len,
                                        ((this->privacyMode) ? Util::DumpMode::PrivateSerial : Util::DumpMode::Serial));
                                else
                                    snprintf(&msg[pos], 300 - pos, "%02X %02X", payload[0], payload[9]);
                                Log.debug(DebugPrint::Function::Inverter, msg);
                            }

                            this->hoppingMillis = 0xffffffff;
                            this->hoppingActive = false;

                            uint8_t txPowerLevel = iv->getPowerLevel();
                            if (txPowerLevel > 30)
                                txPowerLevel = 10;
                            this->cmt.setPaLevel(static_cast<int8_t>(txPowerLevel) - 10);

                            CmtStatus status = this->cmt.tx(payload, len);
                            this->sendMillis = millis();
                            if (CmtStatus::Success != status) {
                                Log.error(DebugPrint::Function::Inverter, "CMT FirmwareUpdate TX failed, code: %d",
                                          static_cast<uint8_t>(status));
                                if (CmtStatus::ErrorRxInFifo == status)
                                    this->irqRcvd = true;
                                return;
                            }
                            this->rqstGetRx = true;
                            iv->mDtuTxCnt++;
                            transmitted = true;
                        });
    return transmitted;
}

namespace {
constexpr uint32_t FirmwareChannelHoppingMicros = 5192;
uint8_t lastFwNrfTxChannel                      = 0xffU;
} // namespace

namespace AhoyLib::HmFirmware {
uint8_t nrfFirmwareTxChannel() { return lastFwNrfTxChannel; }
} // namespace AhoyLib::HmFirmware

struct NrfRadio::FirmwareState {
        bool hopActive             = false;
        uint32_t hopRefMicros      = 0;
        uint8_t hopChannelIndex    = 0;
        volatile bool txInProgress = false;
        bool lastTxOk              = false;
};

void NrfRadio::initFirmwareRadio() {
    if (nullptr == this->firmware)
        this->firmware = new FirmwareState();
    this->firmware->hopRefMicros    = micros();
    this->firmware->hopChannelIndex = 0;
}

void NrfRadio::destroyFirmwareRadio() {
    delete this->firmware;
    this->firmware = nullptr;
}

void NrfRadio::endFirmwareSession() {
    if (this->firmware) {
        this->firmware->hopActive    = false;
        this->firmware->txInProgress = false;
    }
}

void NrfRadio::endFirmwareUpdate() {
    this->endFirmwareSession();
    if (this->firmware)
        this->firmware->lastTxOk = false;

    this->nrf24.recoverAfterFirmware();
    this->irqRcvd            = false;
    this->rxReady            = false;
    this->nrfIsInRxMode      = false;
    this->activePid          = HmPacketId::Undefined;
    this->multiFrameInverter = nullptr;
}

bool NrfRadio::firmwareLastTxAcked() const { return this->firmware && this->firmware->lastTxOk; }

bool NrfRadio::startFirmwareBootstrapRx() {
    if (nullptr == this->firmware || nullptr == this->lastIv || !isChipConnected())
        return false;

    if (!this->firmware->hopActive) {
        this->firmware->hopActive = true;
        this->txChannelIndex      = this->getFirmwareNextTxChannelIndex();
    }

    this->nrf24.listen(mRfChLst[this->firmware->hopChannelIndex]);
    this->nrfIsInRxMode      = true;
    this->rxChannelIndex     = this->firmware->hopChannelIndex;
    this->tempRxChannelIndex = this->firmware->hopChannelIndex;
    this->timeslotStart      = millis();
    this->innerLoopTimeout   = 1;
    return true;
}

bool NrfRadio::handleFirmwareRadioLoop() {
    if (nullptr == this->firmware)
        return false;

    if (this->firmware->txInProgress)
        return true;

    if ((HmPacketId::FirmwareDownload != this->activePid) || !this->firmware->hopActive)
        return false;

    if (nullptr == this->lastIv)
        return true;

    #if defined(ENABLE_COMPONENT_TIMER)
    const uint32_t startTimeUs = micros();
    #endif

    if (!this->irqRcvd) {
        if (this->nrf24.payloadLength() > 0U) {
            this->rxReady = true;
            if (this->getFirmwareReceived()) {
                this->nrfIsInRxMode = false;
                this->nrf24.stop();
            } else {
                this->innerLoopTimeout = 1;
                this->timeslotStart    = millis();
                this->switchFirmwareRxChannel(true);
                this->rxChannelIndex     = this->firmware->hopChannelIndex;
                this->tempRxChannelIndex = this->firmware->hopChannelIndex;
            }
            this->rxReady = false;
            return true;
        }

        if ((millis() - this->timeslotStart) < this->innerLoopTimeout)
            return true;

        this->switchFirmwareRxChannel(false);
        this->timeslotStart    = millis();
        this->innerLoopTimeout = 1;

    #if defined(ENABLE_COMPONENT_TIMER)
        this->updateTimeInfo(micros() - startTimeUs);
    #endif
        return true;
    }

    this->irqRcvd     = false;
    const uint8_t irq = this->nrf24.clearIrq();
    this->rxReady     = (irq & Nrf24::IrqRxDr) != 0;
    this->lastIrqTime = millis();

    if (this->rxReady) {
        if (this->getFirmwareReceived()) {
            this->nrfIsInRxMode = false;
            this->nrf24.stop();
        } else {
            this->innerLoopTimeout = 1;
            this->timeslotStart    = millis();
            this->switchFirmwareRxChannel(true);
            this->rxChannelIndex     = this->firmware->hopChannelIndex;
            this->tempRxChannelIndex = this->firmware->hopChannelIndex;
        }
        this->rxReady = false;
    }

    #if defined(ENABLE_COMPONENT_TIMER)
    this->updateTimeInfo(micros() - startTimeUs);
    #endif
    return true;
}

bool NrfRadio::getFirmwareReceived() {
    bool isLastPackage      = false;
    bool isRetransmitAnswer = false;
    this->rxReady           = false;

    while (uint8_t len = this->nrf24.payloadLength()) {
        if (len > 0U) {
            packet_t p;
            p.ch     = mRfChLst[this->tempRxChannelIndex];
            p.len    = std::min(len, static_cast<uint8_t>(MAX_RF_PAYLOAD_SIZE));
            p.rssi   = this->nrf24.carrierDetect() ? -63 : -65;
            p.millis = millis() - this->txMillis;
            this->nrf24.read(p.packet, p.len);

            if (p.packet[0] != 0x00) {
                if (!this->checkIvSerial(p.packet, this->lastIv)) {
                    Log.warn(DebugPrint::Function::Inverter, "RX other inverter ");
                } else {
                    this->lastIv->registerFragment();
                    this->pushReceivedFrame(p);

                    if (p.packet[0] == (static_cast<uint8_t>(HmPacketId::StatusAndCommand) + ALL_FRAMES)) {
                        isLastPackage = (p.packet[9] > ALL_FRAMES);
                        if (this->lastIv->hasSingleFragmentMissingRequest())
                            isRetransmitAnswer = true;
                        else if (isLastPackage && this->lastFrameCallback)
                            this->lastFrameCallback(p.packet[9] & ALL_FRAMES);
                    }

                    if (0x8E == p.packet[0]) {
                        Log.debug(DebugPrint::Function::Inverter,
                                  "FirmwareUpdate NRF RX ACK ch=%u len=%u dt=%lums hop=%u hopAge=%luus",
                                  static_cast<unsigned>(p.ch), static_cast<unsigned>(p.len),
                                  static_cast<unsigned long>(p.millis),
                                  static_cast<unsigned>(mRfChLst[this->firmware->hopChannelIndex]),
                                  static_cast<unsigned long>(micros() - this->firmware->hopRefMicros));
                    }

                    this->rxReady = true;
                }
            }
        }
        yield();
    }

    return isLastPackage || isRetransmitAnswer;
}

bool NrfRadio::sendFirmware(Inverter* iv, uint8_t packetId, const uint8_t* data, uint8_t dataLen) {
    if (nullptr == this->firmware)
        this->initFirmwareRadio();
    if (nullptr == iv || !isChipConnected())
        return false;

    uint8_t* sn                         = iv->info.serial.b;
    const bool firstFirmwareIdentityRow = (dataLen >= 4) && (data[0] == 0x06) && (data[3] == 0x11);
    const bool firmwareBootstrapRow10   = (dataLen >= 4) && (data[0] == 0x02) && (data[3] == 0x10);
    const bool finalFirmwarePacket      = (packetId & 0x80U) != 0U;
    bool prepared                       = false;
    this->firmware->lastTxOk            = false;
    HmPacket::WriteMultiFrameArgs args {packetId, data, dataLen};
    this->request.begin(
        sn, HmPacketId::FirmwareDownload, args, &iv->encryption,
        [this, iv, &prepared, firstFirmwareIdentityRow, firmwareBootstrapRow10,
         finalFirmwarePacket](const uint8_t* payload, const uint8_t len) {
            this->nrfIsInRxMode = false;
            this->rxReady       = false;
            this->activePid     = HmPacketId::FirmwareDownload;

            const uint8_t* txAddr            = reinterpret_cast<const uint8_t*>(&iv->info.radioId.u64);
            const bool continueFirmwareBurst = this->nrf24.isTxActive(mRfChLst[this->txChannelIndex], txAddr);

            if (!continueFirmwareBurst)
                this->nrf24.setPower(iv->getPowerLevel() & 0x03);

            const bool encryptedFirmwareEntry = iv->encryptionEnabled;
            if (!continueFirmwareBurst) {
                if ((firstFirmwareIdentityRow || firmwareBootstrapRow10) && !encryptedFirmwareEntry) {
                    this->firmware->hopActive = false;
                    this->txChannelIndex      = 2; // CH40 legacy bootstrap
                } else if (!this->firmware->hopActive) {
                    this->firmware->hopActive = true;
                    this->txChannelIndex      = this->getFirmwareNextTxChannelIndex();
                } else {
                    this->txChannelIndex = this->getFirmwareNextTxChannelIndex();
                }
            }

            lastFwNrfTxChannel = mRfChLst[this->txChannelIndex];

            if (this->serialDebug) {
                char msg[300];
                uint8_t pos = snprintf(msg, 300, "(#%d) FirmwareUpdate TX %d CH %2d | ", iv->getIndex(), len,
                                       mRfChLst[this->txChannelIndex]);
                if (this->printWholeTrace)
                    Util::dumpPayload(&msg[pos], 300 - pos, payload, len,
                                      ((this->privacyMode) ? Util::DumpMode::PrivateSerial : Util::DumpMode::Serial));
                else
                    snprintf(&msg[pos], 300 - pos, "%02X %02X", payload[0], payload[9]);
                Log.debug(DebugPrint::Function::Inverter, msg);
            }

            this->firmware->txInProgress = true;

            if (!continueFirmwareBurst) {
                this->nrf24.stop();
                if ((firstFirmwareIdentityRow || firmwareBootstrapRow10) && !encryptedFirmwareEntry) {
                    this->nrf24.setRetries(3, 9);
                } else {
                    const uint8_t ard = (len >= 22U) ? 5U : 6U;
                    this->nrf24.setRetries(ard, 15);
                }
            }

            const bool keepCeHigh    = !finalFirmwarePacket;
            const bool txOk          = continueFirmwareBurst
                                           ? this->nrf24.transmitFastBlocking(payload, len, 60000, keepCeHigh)
                                           : this->nrf24.transmitBlocking(mRfChLst[this->txChannelIndex], txAddr, payload, len,
                                                                          60000, false, keepCeHigh);
            this->firmware->lastTxOk = txOk;
            const uint8_t arc        = this->nrf24.getRetransmits();
            this->irqRcvd            = false;

            this->lastIv   = iv;
            this->txMillis = millis();

            if (finalFirmwarePacket || !txOk) {
                this->nrf24.setRetries(0, 0);
                if ((firstFirmwareIdentityRow || firmwareBootstrapRow10) && !encryptedFirmwareEntry) {
                    this->nrf24.listen(mRfChLst[this->txChannelIndex]);
                    this->firmware->hopChannelIndex = this->txChannelIndex;
                    this->rxChannelIndex            = this->txChannelIndex;
                    this->tempRxChannelIndex        = this->txChannelIndex;
                } else {
                    this->switchFirmwareRxChannel(true);
                    this->rxChannelIndex     = this->firmware->hopChannelIndex;
                    this->tempRxChannelIndex = this->firmware->hopChannelIndex;
                }
                this->nrfIsInRxMode          = true;
                this->timeslotStart          = millis();
                this->innerLoopTimeout       = 1;
                this->firmware->txInProgress = false;
            } else {
                this->nrfIsInRxMode = false;
            }

            if (this->serialDebug && !txOk) {
                Log.debug(DebugPrint::Function::Inverter, "(#%d) FirmwareUpdate NRF TX result=FAIL arc=%u RX CH %u",
                          iv->getIndex(), static_cast<unsigned>(arc),
                          static_cast<unsigned>(mRfChLst[this->firmware->hopChannelIndex]));
            }

            iv->mDtuTxCnt++;
            prepared = true;
        });
    return prepared;
}

uint8_t NrfRadio::getFirmwareNextTxChannelIndex() {
    const uint32_t nowMicros   = micros();
    const uint32_t diffMicros  = nowMicros - this->firmware->hopRefMicros;
    const uint32_t addChannels = (diffMicros / FirmwareChannelHoppingMicros) + 1U;

    this->firmware->hopRefMicros += addChannels * FirmwareChannelHoppingMicros;
    const uint32_t delayMicros = this->firmware->hopRefMicros - nowMicros;
    if (delayMicros < FirmwareChannelHoppingMicros)
        delayMicroseconds(delayMicros);

    this->firmware->hopChannelIndex =
        static_cast<uint8_t>((this->firmware->hopChannelIndex + addChannels) % RfChannels);
    return this->firmware->hopChannelIndex;
}

void NrfRadio::switchFirmwareRxChannel(bool immediately) {
    const uint32_t nowMicros  = micros();
    const uint32_t diffMicros = nowMicros - this->firmware->hopRefMicros;
    if ((diffMicros < FirmwareChannelHoppingMicros) && !immediately)
        return;

    const uint32_t addChannels = diffMicros / FirmwareChannelHoppingMicros;
    this->firmware->hopRefMicros += addChannels * FirmwareChannelHoppingMicros;
    this->firmware->hopChannelIndex =
        static_cast<uint8_t>((this->firmware->hopChannelIndex + addChannels) % RfChannels);

    this->nrf24.listen(mRfChLst[this->firmware->hopChannelIndex]);
    this->tempRxChannelIndex = this->firmware->hopChannelIndex;
}

#endif // ENABLE_IV_FIRMWARE_UPDATE
