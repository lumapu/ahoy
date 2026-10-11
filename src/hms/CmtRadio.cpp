//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "hms/CmtRadio.hpp"

#include "../utils/Util.hpp"

CmtRadio::CmtRadio(SettingCmt* cfg)
    : Radio {}
    , cfg {cfg}
    , cmt {}
    , frequencyIndex {0}
    , cmtAvail {false}
    , rqstGetRx {false}
    , sendMillis {0}
    , hoppingMillis {0}
    , hoppingExpectedFrames {0}
    , hoppingSteps {0}
    , catchForceChannel {false}
    , hoppingActive {false}
    , channelHoppingPosition {nullptr}
    , channelHoppingPattern {0, 0, 0} {
    this->type = Component::Type::CmtRadio;
}

void CmtRadio::setup(uint8_t region) {
    if (!cfg->enabled)
        return;

    this->cmt.setup(cfg->pinSclk, cfg->pinSdio, cfg->pinCsb, cfg->pinFcsb);
    reset(static_cast<RegionCfg>(region));
}

uint32_t  CmtRadio::loop() {
    if (!this->cfg->enabled)
        return 0;

    if (!this->cmt.hasPendingTx() && this->multiFrameInverter && !this->hoppingActive && !this->irqRcvd &&
        !this->rqstGetRx)
        return 0;

#if defined(ENABLE_COMPONENT_TIMER)
    uint32_t startTimeUs = micros();
#endif
    this->cmt.loop();

    if (this->multiFrameInverter && this->cmt.isTxReady()) {
        Inverter* iv = multiFrameInverter;
        if (!iv->multiFrame.isElapsed())
            iv->send(iv->multiFrame.pid, 0);
        else
            this->multiFrameInverter = nullptr;
    }

    if (this->hoppingActive && this->cmt.isTxReady()) {
        if (this->hoppingMillis < millis()) {
            if (nullptr != this->channelHoppingPosition) {
                this->cmt.switchChannelImmediately(this->channelHoppingPattern[*this->channelHoppingPosition]);
                *this->channelHoppingPosition = (*this->channelHoppingPosition + 1) % 3;
                this->hoppingMillis += 50;

                // Stop after the expected receive slots for this request.
                // Otherwise a missing last frame can keep hopping through the
                // timeout reserve and into the following request.
                if (++this->hoppingSteps >= this->hoppingExpectedFrames) {
                    this->hoppingActive          = false;
                    this->channelHoppingPosition = nullptr;
                }
            }
        }
    }

    if ((!this->irqRcvd) && (!this->rqstGetRx)) {
#if defined(ENABLE_COMPONENT_TIMER)
        this->updateTimeInfo(micros() - startTimeUs);
#endif
        return 0;
    }

    getRx();

    if (CmtStatus::Success == this->cmt.goRx()) {
        this->irqRcvd   = false;
        this->rqstGetRx = false;
    }
#if defined(ENABLE_COMPONENT_TIMER)
    this->updateTimeInfo(micros() - startTimeUs);
#endif
    return 0;
}

Radio::Type CmtRadio::getRadioType() const { return Type::CMT; }

bool CmtRadio::isSupported(Generation generation) const {
    return (generation == Generation::HMS) || (generation == Generation::HMT) || (generation == Generation::MIT);
}

bool CmtRadio::isChipConnected(void) const { return this->cmtAvail; }

void CmtRadio::setExpectedRxFrames(uint8_t frames) { this->hoppingExpectedFrames = frames; }

void CmtRadio::send(Inverter* iv, const HmPacketId pid, const PacketArgs& args) {
    uint8_t* sn = iv->info.serial.b;

    this->request.begin(sn, pid, args, &iv->encryption, [&](const uint8_t* payload, const uint8_t len) {
        // inverters have maybe different settings regarding frequency, switch only while not searching for inverter
        if (!this->catchForceChannel)
            this->cmt.switchChannel(iv->getCmtFrequencyIndex());

        this->catchForceChannel  = false;
        this->multiFrameInverter = (iv->multiFrame.active) ? iv : nullptr;

        if (this->serialDebug) {
            char msg[130];
            uint32_t freqKhz = this->cmt.getFreqKhz();
            uint32_t mhz     = freqKhz / 1000;
            uint32_t khzPart = (freqKhz % 1000) / 10;
            uint8_t pos      = snprintf(msg, 130, "(#%d) TX %u.%02uMHz | %d ret. | ", iv->getIndex(), mhz, khzPart,
                                        this->txRetriesNext);

            if (this->printWholeTrace)
                Util::dumpPayload(&msg[pos], 130 - pos, payload, len,
                                  ((this->privacyMode) ? Util::DumpMode::PrivateSerial : Util::DumpMode::Serial));
            else
                snprintf(&msg[pos], 130 - pos, "%02X %02X %02X", payload[0], payload[10], payload[9]);

            Log.info(DebugPrint::Function::Inverter, msg);
        }

        this->hoppingSteps = 0;
        if (iv->hasChannelHopping && this->hoppingExpectedFrames > 0) {
            this->hoppingMillis          = millis() + 40;
            this->channelHoppingPosition = &iv->channelHoppingPosition; // get pointer to position index of inverter
            channelHoppingPattern[0]     = iv->getCmtFrequencyIndex() - 1;
            channelHoppingPattern[1]     = iv->getCmtFrequencyIndex();
            channelHoppingPattern[2]     = iv->getCmtFrequencyIndex() + 1;
            this->hoppingActive          = true;
        } else {
            this->hoppingMillis          = UINT32_MAX;
            this->hoppingActive          = false;
            this->channelHoppingPosition = nullptr;
        }

        uint8_t txPowerLevel = iv->getPowerLevel();
        if (txPowerLevel > 30)
            txPowerLevel = 10;
        this->cmt.setPaLevel(static_cast<int8_t>(txPowerLevel) - 10);

        CmtStatus status = this->cmt.tx(payload, len);
        this->sendMillis = millis();
        if (CmtStatus::Success != status) {
            Log.error(DebugPrint::Function::Inverter, "CMT TX failed, code: %d", static_cast<uint8_t>(status));
            if (CmtStatus::ErrorRxInFifo == status)
                this->irqRcvd = true;
        }
        this->rqstGetRx = true;

        // IvRssi is not included in the inverter GetLossRate receive counter, so it must not increase the DTU TX
        // interval either
        if (pid != HmPacketId::IvRssi)
            iv->mDtuTxCnt++;
    });
}

bool CmtRadio::switchFrequencyFromBootCh(Inverter* iv, uint8_t toCh) {
    if (!isChipConnected())
        return false;

    if (!this->cmt.isTxReady())
        return false;

    this->catchForceChannel = true;
    this->cmt.switchChannel(this->cmt.getBootCh());
    setExpectedRxFrames(0);
    send(iv, HmPacketId::ChannelChange, HmPacket::ChannelChangeArgs {toCh});
    this->cmt.switchChannel(toCh);

    return true;
}

bool CmtRadio::switchFrequencyCh(Inverter* iv, uint8_t fromCh, uint8_t toCh) {
    if (!this->cmt.isTxReady())
        return false;

    const uint8_t maxCh = this->cmt.getMaxChannels();
    if (fromCh >= maxCh || toCh >= maxCh) {
        Log.error(DebugPrint::Function::Inverter, "Channel %d/%d exceeds max %d", fromCh, toCh, maxCh);
        return false;
    }

    this->catchForceChannel = true;
    this->cmt.switchChannel(fromCh);
    setExpectedRxFrames(0);
    send(iv, HmPacketId::ChannelChange, HmPacket::ChannelChangeArgs {toCh});
    return true;
}

void CmtRadio::switchChannel(uint8_t channel, bool force) {
    const uint8_t maxCh     = this->cmt.getMaxChannels();
    this->catchForceChannel = force;
    this->cmt.switchChannel(std::min(channel, maxCh));
}

std::pair<uint16_t, uint16_t> CmtRadio::getFreqRangeMhz() { return this->cmt.getFreqRangeMhz(); }

std::pair<uint8_t, uint8_t> CmtRadio::getChannelRange() { return {0, this->cmt.getMaxChannels()}; }

void CmtRadio::setRegion(uint8_t region) { reset(static_cast<RegionCfg>(region)); }

String CmtRadio::describeRxChannel(uint8_t ch, int8_t rssi) {
    char buf[22];
    uint32_t freqKhz = this->cmt.getFreqKhz(ch);
    uint32_t mhz     = freqKhz / 1000;
    uint32_t khzPart = (freqKhz % 1000) / 10;
    snprintf(buf, sizeof(buf), "%u.%02uMHz | %ddBm", mhz, khzPart, rssi);

    return String(buf);
};

uint8_t CmtRadio::getBootCh(void) { return this->cmt.getBootCh(); }

void CmtRadio::reset(RegionCfg region) {
    if (!this->cmt.reset(region)) {
        this->cmtAvail = false;
        Log.warn(DebugPrint::Function::Inverter, "Initializing CMT2300A failed!");
    } else {
        this->cmtAvail = true;
        this->cmt.goRx();
    }

    this->irqRcvd   = false;
    this->rqstGetRx = false;
}

void CmtRadio::getRx(void) {
    packet_t p {};

    if (CmtStatus::Success == this->cmt.getRx(p.packet, &p.len, 28, &p.rssi)) {
        p.millis = millis() - this->sendMillis;
        p.ch     = this->cmt.getCurrentChannel();
        this->pushReceivedFrame(p);

        if (p.packet[9] > ALL_FRAMES) { // indicates last frame
            if (this->lastFrameCallback)
                lastFrameCallback(p.packet[9] & ALL_FRAMES);
            this->hoppingActive          = false;
            this->channelHoppingPosition = nullptr;
        }
    }
}
