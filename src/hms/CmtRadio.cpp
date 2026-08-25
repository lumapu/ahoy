//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "hms/CmtRadio.hpp"

#include "../utils/Util.hpp"

CmtRadio::CmtRadio(SettingCmt *cfg)
    : Radio { }
    , cfg {cfg}
    , cmt {}
    , frequencyIndex {0}
    , cmtAvail {false}
    , rqstGetRx {false}
    , sendMillis {0}
    , hoppingMillis {0}
    , catchIv {nullptr}
    , catchIvCh {0}
    , catchIvToCh {0}
    , catchForceChannel {false}
    , hoppingActive {false}
    , channelHoppingPosition {nullptr}
    , channelHoppingPattern {0,0,0}
{
    this->type = Component::Type::CmtRadio;
}

void CmtRadio::setup(uint8_t region) {
    if(!cfg->enabled)
        return;

    this->cmt.setup(cfg->pinSclk, cfg->pinSdio, cfg->pinCsb, cfg->pinFcsb);
    reset(static_cast<RegionCfg>(region));
}

void CmtRadio::loop() {
    if(!this->cfg->enabled)
        return;

    if(!this->cmt.hasPendingTx()
        //&& !this->isMultiFrameActive()
        && !this->hoppingActive
        && (nullptr == this->catchIv)
        && !this->irqRcvd
        && !this->rqstGetRx)
        return;

    #if defined(ENABLE_COMPONENT_TIMER)
    uint32_t startTimeUs = micros();
    #endif
    this->cmt.loop();

    /*if(this->isMultiFrameActive() && this->cmt.isTxReady()) {
        this->continueMultiFramePacket();
        #if defined(ENABLE_COMPONENT_TIMER)
        this->updateTimeInfo(micros() - startTimeUs);
        #endif
        return;
    }*/

    if(this->hoppingActive && this->cmt.isTxReady()) {
        if(this->hoppingMillis < millis()) {
            if(nullptr != this->channelHoppingPosition) {
                this->cmt.switchChannelImmediately(this->channelHoppingPattern[*this->channelHoppingPosition]);
                *this->channelHoppingPosition = (*this->channelHoppingPosition + 1) % 3;
                this->hoppingMillis += 50;
            }
        }
    }

    if(nullptr != this->catchIv) {
        if(this->cmt.isTxReady())
            catchInverterLoop();
    }

    if((!this->irqRcvd) && (!this->rqstGetRx)) {
        #if defined(ENABLE_COMPONENT_TIMER)
        this->updateTimeInfo(micros() - startTimeUs);
        #endif
        return;
    }

    getRx();

    if(CmtStatus::Success == this->cmt.goRx()) {
        this->irqRcvd   = false;
        this->rqstGetRx = false;
    }
    #if defined(ENABLE_COMPONENT_TIMER)
    this->updateTimeInfo(micros() - startTimeUs);
    #endif
}

Radio::Type CmtRadio::getRadioType() const {
    return Type::CMT;
}

bool CmtRadio::isSupported(Generation generation) const {
    return (generation == Generation::HMS) || (generation == Generation::HMT) || (generation == Generation::MIT);
}

bool CmtRadio::isChipConnected(void) const {
    return this->cmtAvail;
}

void CmtRadio::send(Inverter *iv, const HmPacketId pid, const uint8_t sub, const uint32_t sub2 = 0) {
    uint8_t* sn = iv->info.serial.b;

    this->request.begin(sn, pid, sub, sub2, [this, iv, pid](const uint8_t* payload, const uint8_t len) {
        // inverters have maybe different settings regarding frequency, switch only while not searching for inverter
        if((nullptr == this->catchIv) && !this->catchForceChannel)
            this->cmt.switchChannel(iv->getCmtFrequencyIndex());

        this->catchForceChannel = false;

        if(this->serialDebug) {
            char msg[300];
            uint8_t pos = snprintf(msg, 300, "(#%d) TX %.2fMhz | %d ret. | ", iv->getIndex(), this->cmt.getFreqKhz()/1000.0f, this->txRetriesNext);

            if(this->printWholeTrace)
                Util::dumpPayload(&msg[pos], 300 - pos, payload, len, ((this->privacyMode) ? Util::DumpMode::PrivateSerial : Util::DumpMode::Serial));
            else
                snprintf(&msg[pos], 300 - pos, "%02X %02X %02X", payload[0], payload[10], payload[9]);

            Log.info(DebugPrint::Function::Inverter, msg);
        }

        if(iv->hasChannelHopping) {
            this->hoppingMillis = millis() + 40;
            this->channelHoppingPosition = &iv->channelHoppingPosition; // get pointer to position index of inverter
            channelHoppingPattern[0] = iv->getCmtFrequencyIndex() - 1;
            channelHoppingPattern[1] = iv->getCmtFrequencyIndex();
            channelHoppingPattern[2] = iv->getCmtFrequencyIndex() + 1;
        } else
            this->hoppingMillis = 0xffffffff;
        this->hoppingActive = iv->hasChannelHopping;

        uint8_t txPowerLevel = iv->getPowerLevel();
        if (txPowerLevel > 30)
            txPowerLevel = 10;
        this->cmt.setPaLevel(static_cast<int8_t>(txPowerLevel) - 10);

        CmtStatus status = this->cmt.tx(payload, len);
        this->sendMillis = millis();
        if(CmtStatus::Success != status) {
            Log.error(DebugPrint::Function::Inverter, "CMT TX failed, code: %d", static_cast<uint8_t>(status));
            if(CmtStatus::ErrorRxInFifo == status)
                this->irqRcvd = true;
        }
        this->rqstGetRx = true;

        // IvRssi is not included in the inverter GetLossRate receive counter, so it must not increase the DTU TX interval either
        if(pid != HmPacketId::IvRssi)
            iv->mDtuTxCnt++;
    });
}

bool CmtRadio::switchFrequencyFromBootCh(Inverter *iv, uint8_t toCh) {
    if(!isChipConnected())
        return false;

    this->catchForceChannel = true;
    this->cmt.switchChannel(this->cmt.getBootCh());
    send(iv, HmPacketId::ChannelChange, toCh);
    this->cmt.switchChannel(toCh);
    return true;
}

bool CmtRadio::switchFrequencyCh(Inverter *iv, uint8_t fromCh, uint8_t toCh) {
    const uint8_t maxCh = this->cmt.getMaxChannels();
    if(fromCh >= maxCh || toCh >= maxCh) {
        Log.error(DebugPrint::Function::Inverter, "Channel %d/%d exceeds max %d", fromCh, toCh, maxCh);
        return false;
    }

    this->catchForceChannel = true;
    this->cmt.switchChannel(fromCh);
    send(iv, HmPacketId::ChannelChange, toCh);
    return true;
}

void CmtRadio::catchInverterFromCh(Inverter *iv, uint8_t fromCh, uint8_t toCh) {
    if(!isChipConnected())
        return;

    Log.info(DebugPrint::Function::Inverter, "from ch: %d, to ch: %d", fromCh, toCh);
    this->catchForceChannel = true; // prevent switching automatically during send
    this->cmt.switchChannel(fromCh);
    send(iv, HmPacketId::ChannelChange, toCh);
}

void CmtRadio::catchInverter(Inverter *iv, uint8_t toCh) {
    if(!isChipConnected())
        return;

    this->catchIv = iv;
    this->catchIvCh = 1;
    this->catchIvToCh = toCh;

    Log.info(DebugPrint::Function::Inverter,
        "Catch scan %.2f-%.2f MHz, target %.2f MHz",
        this->cmt.channel2FreqMHz(0),
        this->cmt.channel2FreqMHz(this->cmt.getMaxChannels() - 1),
        this->cmt.channel2FreqMHz(toCh));

    this->cmt.switchChannel(0);
    send(iv, HmPacketId::ChannelChange, toCh);
}

void CmtRadio::catchInverterLoop() {
    const uint8_t scanEnd = this->cmt.getMaxChannels();

    this->cmt.switchChannel(this->catchIvCh);
    send(this->catchIv, HmPacketId::ChannelChange, catchIvToCh);

    if(++this->catchIvCh >= scanEnd) {
        this->cmt.switchChannel(this->catchIvToCh);
        this->catchIv = nullptr;
    }
}

std::pair<uint16_t,uint16_t> CmtRadio::getFreqRangeMhz(void) {
    return this->cmt.getFreqRangeMhz();
}

void CmtRadio::setRegion(uint8_t region) {
    reset(static_cast<RegionCfg>(region));
}

String CmtRadio::describeRxChannel(uint8_t ch, int8_t rssi) {
    char buf[20];
    snprintf(buf, 20, "%.2FMHz | %ddBm", this->cmt.channel2FreqMHz(ch), rssi);

    return String(buf);
};

uint8_t CmtRadio::getBootCh(void) {
    return this->cmt.getBootCh();
}


void CmtRadio::reset(RegionCfg region) {
    if(!this->cmt.reset(region)) {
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
    packet_t p;

    if(CmtStatus::Success == this->cmt.getRx(p.packet, &p.len, 28, &p.rssi)) {
        p.millis = millis() - this->sendMillis;
        p.ch = this->cmt.getCurrentChannel();
        this->bufCtrl.push(p);
    }

    if(p.packet[9] > ALL_FRAMES) { // indicates last frame
        if(this->lastFrameCallback)
            lastFrameCallback(p.packet[9] & ALL_FRAMES);
        this->hoppingActive = false;
    }
}
