//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "CmtRadio.hpp"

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
    mTxBuf.fill(0);

    this->cmt.setup(cfg->pinSclk, cfg->pinSdio, cfg->pinCsb, cfg->pinFcsb);
    reset(static_cast<RegionCfg>(region));
}

void CmtRadio::loop() {
    if(!this->cfg->enabled)
        return;

    if(!this->cmt.hasPendingTx()
        && !this->isMultiFrameActive()
        && !this->hoppingActive
        && (nullptr == this->catchIv)
        && !this->irqRcvd
        && !this->rqstGetRx)
        return;

    #if defined(ENABLE_COMPONENT_TIMER)
    uint32_t startTimeUs = micros();
    #endif
    this->cmt.loop();

    if(this->isMultiFrameActive() && this->cmt.isTxReady()) {
        this->continueMultiFramePacket();
        #if defined(ENABLE_COMPONENT_TIMER)
        this->updateTimeInfo(micros() - startTimeUs);
        #endif
        return;
    }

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

    if(CmtStatus::SUCCESS == this->cmt.goRx()) {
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

void CmtRadio::sendControlPacket(Inverter *iv, uint8_t cmd, uint16_t *data, bool isRetransmit, uint16_t timeout) {
    if(!this->cfg->enabled)
        return;

    this->radioWaitTime.startTimeMonitor(timeout);
    initPacket(iv->info.radioId.u64, TX_REQ_DEVCONTROL, SINGLE_FRAME);
    uint8_t cnt = 10;

    mTxBuf[cnt++] = cmd; // cmd -> 0 on, 1 off, 2 restart, 11 active power, 12 reactive power, 13 power factor
    mTxBuf[cnt++] = 0x00;
    if(cmd >= ActivePowerContr && cmd <= PFSet) { // ActivePowerContr, ReactivePowerContr, PFSet
        mTxBuf[cnt++] = (data[0] >> 8) & 0xff; // power limit, multiplied by 10 (because of fraction)
        mTxBuf[cnt++] = (data[0]     ) & 0xff; // power limit
        mTxBuf[cnt++] = (data[1] >> 8) & 0xff; // setting for persistens handlings
        mTxBuf[cnt++] = (data[1]     ) & 0xff; // setting for persistens handling

        Log.info(DebugPrint::Function::Inverter, "(#%d) sendControlPacket cmd: 0x%02X, limit: %.1f (type: 0x%04X)", iv->getIndex(), cmd, data[0]/10.0f, data[1]);
    } else
        Log.info(DebugPrint::Function::Inverter, "(#%d) sendControlPacket cmd: 0x%02X", iv->getIndex(), cmd);

    sendPacket(iv, cnt, isRetransmit);
}

bool CmtRadio::switchFrequencyFromBootCh(Inverter *iv, uint8_t toCh) {
    if(!isChipConnected())
        return false;

    this->cmt.switchChannel(this->cmt.getBootCh());
    sendSwitchChCmd(iv, toCh);
    this->cmt.switchChannel(toCh);
    return true;
}

bool CmtRadio::switchFrequencyCh(Inverter *iv, uint8_t fromCh, uint8_t toCh) {
    const uint8_t maxCh = this->cmt.getMaxChannels();
    if(fromCh >= maxCh || toCh >= maxCh) {
        Log.error(DebugPrint::Function::Inverter, "Channel %d/%d exceeds max %d", fromCh, toCh, maxCh);
        return false;
    }

    this->cmt.switchChannel(fromCh);
    sendSwitchChCmd(iv, toCh);
    return true;
}

void CmtRadio::catchInverterFromCh(Inverter *iv, uint8_t fromCh, uint8_t toCh) {
    if(!isChipConnected())
        return;

    Log.info(DebugPrint::Function::Inverter, "from ch: %d, to ch: %d", fromCh, toCh);
    this->catchForceChannel = true; // prevent switching automatically during send
    this->cmt.switchChannel(fromCh);
    sendSwitchChCmd(iv, toCh);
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
    sendSwitchChCmd(iv, toCh);
}

void CmtRadio::catchInverterLoop() {
    const uint8_t scanEnd = this->cmt.getMaxChannels();

    this->cmt.switchChannel(this->catchIvCh);
    sendSwitchChCmd(this->catchIv, this->catchIvToCh);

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

void CmtRadio::sendPacket(Inverter *iv, uint8_t len, bool isRetransmit, bool appendCrc16) {
    // inverters have maybe different settings regarding frequency, only while not searching for inverter
    if((nullptr == this->catchIv) && !this->catchForceChannel)
        this->cmt.switchChannel(iv->getCmtFrequencyIndex());

    this->catchForceChannel = false;

    updateCrcs(&len, appendCrc16);

    if(this->serialDebug) {
        char msg[300];
        uint8_t pos = snprintf(msg, 300, "(#%d) TX %.2fMhz | %d ret. | ", iv->getIndex(), this->cmt.getFreqKhz()/1000.0f, this->txRetriesNext);

        if(this->printWholeTrace) {
            if(this->privacyMode)
                ah::dumpBuf(&msg[pos], 300 - pos, mTxBuf.data(), len, 1, 4);
            else
                ah::dumpBuf(&msg[pos], 300 - pos,mTxBuf.data(), len);
        } else
            snprintf(&msg[pos], 300 - pos, "%02X %02X %02X", mTxBuf[0], mTxBuf[10], mTxBuf[9]);

        Log.info(DebugPrint::Function::Inverter, msg);
    }

    if(iv->hasChannelHopping) {
        this->hoppingMillis = millis() + 40;
        this->channelHoppingPosition = &iv->channelHoppingPosition; // get pointer to position index of inverter
        channelHoppingPattern[0] = iv->getCmtFrequencyIndex() - 1;
        channelHoppingPattern[1] = iv->getCmtFrequencyIndex();
        channelHoppingPattern[2] = iv->getCmtFrequencyIndex()+ 1;
    } else
        this->hoppingMillis = 0xffffffff;
    this->hoppingActive = iv->hasChannelHopping;

    CmtStatus status = this->cmt.tx(mTxBuf.data(), len);
    this->sendMillis = millis();
    if(CmtStatus::SUCCESS != status) {
        Log.error(DebugPrint::Function::Inverter, "CMT TX failed, code: %d", static_cast<uint8_t>(status));
        if(CmtStatus::ERR_RX_IN_FIFO == status)
            this->irqRcvd = true;
    }
    iv->mDtuTxCnt++;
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

void CmtRadio::sendSwitchChCmd(Inverter *iv, uint8_t ch) {
    /** ch:
     * 0x00: 860.00 MHz
     * 0x01: 860.25 MHz
     * 0x02: 860.50 MHz
     * ...
     * 0x14: 865.00 MHz
     * ...
     * 0x28: 870.00 MHz
     * */
    initPacket(iv->info.radioId.u64, 0x56, 0x02);
    mTxBuf[10] = 0x15;
    mTxBuf[11] = 0x21;
    mTxBuf[12] = ch;
    mTxBuf[13] = 0x14;
    sendPacket(iv, 14, false);
    this->rqstGetRx = true;
}

void CmtRadio::getRx(void) {
    packet_t p;

    if(CmtStatus::SUCCESS == this->cmt.getRx(p.packet, &p.len, 28, &p.rssi)) {
        p.millis = millis() - this->sendMillis;
        p.ch = this->cmt.getCurrentChannel();
        this->bufCtrl.push(p);
    }

    if(p.packet[9] > ALL_FRAMES) { // indicates last frame
        setExpectedFrames(p.packet[9] - ALL_FRAMES);
        this->radioWaitTime.startTimeMonitor(2); // let the inverter first get back to rx mode?
        this->hoppingActive = false;
    }
}
