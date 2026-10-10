//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "hm/NrfRadio.hpp"

#include "../utils/Util.hpp"

NrfRadio::NrfRadio()
    : Radio {}
    , dtuRadioId {0LL}
    , taskHandle {nullptr}

    , txChannelIndex {0}
    , rxChannelIndex {0}
    , tempRxChannelIndex {0}

    , isRxInit {true}
    , rxPendular {false}
    , rxOffset {3}

    , txMillis {0}
    , rxReady {0}
    , timeslotStart {0}
    , lastIrqTime {0}

#if defined(GENERATION_MI_SUPPORT)
    , nrfLoopChannels {false}
#endif
    , nrfIsInRxMode {false}

    , innerLoopTimeout {DURATION_LISTEN_MIN}
    , activePid {HmPacketId::Undefined}
    , irqPin {-1}
#if defined(ENABLE_HM_FIRMWARE_UPDATE_EXPERIMENTAL)
    , firmware {nullptr}
#endif

    , nrf24 {}
    , lastIv {nullptr} {
    this->type = Component::Type::NrfRadio;
    this->dtuRadioId = ((uint64_t)(((this->dtuSn >> 24) & 0xFF) | ((this->dtuSn >> 8) & 0xFF00) |
                                   ((this->dtuSn << 8) & 0xFF0000) | ((this->dtuSn << 24) & 0xFF000000))
                        << 8) |
                       0x01;
}

NrfRadio::~NrfRadio() {
    if (this->taskHandle != nullptr) {
        vTaskDelete(this->taskHandle);
        this->taskHandle = nullptr;
    }
#if defined(ENABLE_HM_FIRMWARE_UPDATE_EXPERIMENTAL)
    this->destroyFirmwareRadio();
#endif
}

void NrfRadio::setup(uint8_t pinMosi, uint8_t pinMiso, uint8_t pinSclk, uint8_t pinCe, uint8_t pinCs, uint8_t pinIrq) {
    Log.verbose(DebugPrint::Function::Inverter, "NrfRadio::setup");

    pinMode(pinIrq, INPUT_PULLUP);
    this->irqPin = static_cast<int8_t>(pinIrq);

    if (!this->nrf24.isInitialized())
        this->nrf24.init(pinMosi, pinMiso, pinSclk, pinCs, pinCe, SpiSpeed);
    if (this->nrf24.begin(reinterpret_cast<uint8_t*>(&this->dtuRadioId)))
        Log.info(DebugPrint::Function::Inverter, "Radio Config:");
    else
        Log.warn(DebugPrint::Function::Inverter, "WARNING! your NRF24 module can't be reached, check the wiring");

#if defined(ENABLE_HM_FIRMWARE_UPDATE_EXPERIMENTAL)
    this->initFirmwareRadio();
#endif

    xTaskCreatePinnedToCore((TaskFunction_t)startLoop, "nrf", 4096, this, TaskPriority, &this->taskHandle,
                            TaskCoreNumber);
}

uint32_t NrfRadio::loop(void) {
    return 0;
}

void NrfRadio::handleIntr() {
    Radio::handleIntr();
    if (nullptr == this->taskHandle)
        return;

    BaseType_t woken = pdFALSE;
    vTaskNotifyGiveFromISR(this->taskHandle, &woken);
    if (pdTRUE == woken)
        portYIELD_FROM_ISR();
}

void NrfRadio::innerLoop() {
#if defined(ENABLE_HM_FIRMWARE_UPDATE_EXPERIMENTAL)
    if (this->handleFirmwareRadioLoop())
        return;
#endif

    // IRQ is active low and level driven, recover an edge the ISR missed
    if (!this->irqRcvd && (this->irqPin >= 0) && (0 == gpio_get_level(static_cast<gpio_num_t>(this->irqPin))))
        this->irqRcvd = true;

    if (!this->irqRcvd && !this->nrfIsInRxMode)
        return; // first quick check => nothing to do at all here (idle or TX in flight)

    if (nullptr == this->lastIv) // prevent reading on NULL object!
        return;

#if defined(ENABLE_COMPONENT_TIMER)
    uint32_t startTimeUs = micros();
#endif
    if (!this->irqRcvd) { // no news from nRF, check timers
        if ((millis() - this->timeslotStart) < this->innerLoopTimeout)
            return; // nothing to do, still waiting

        // otherwise switch to next RX channel
        this->timeslotStart = millis();
#if defined(GENERATION_MI_SUPPORT)
        if (!this->nrfLoopChannels &&
            ((this->timeslotStart - this->lastIrqTime) > (DURATION_TXFRAME))) //(DURATION_TXFRAME+DURATION_ONEFRAME)))
            this->nrfLoopChannels = true;
#endif

        this->innerLoopTimeout = DURATION_LISTEN_MIN;

        if (HmPacketId::GetIvRFVersion == this->activePid) {
            this->tempRxChannelIndex = (this->tempRxChannelIndex + 1) % RfChannels;
        } else {
            this->rxPendular         = !this->rxPendular;
            this->tempRxChannelIndex = (this->rxChannelIndex + this->rxPendular * 4) % RfChannels;
        }

        this->nrf24.setChannel(mRfChLst[this->tempRxChannelIndex]);
        this->isRxInit = false;

        // communicating, but changed RX channel
    } else {
        // here we got news from the nRF
        this->irqRcvd      = false;
        const uint8_t irq  = this->nrf24.clearIrq(); // resets the IRQ pin to HIGH
        const bool tx_ok   = (irq & Nrf24::IrqTxDs) != 0;
        const bool tx_fail = (irq & Nrf24::IrqMaxRt) != 0;
        this->rxReady      = (irq & Nrf24::IrqRxDr) != 0;
        this->lastIrqTime  = millis();

        if (tx_ok || tx_fail) {     // tx related interrupt, basically we should start listening
            this->nrf24.flushTx(); // empty TX FIFO

            if (this->nrfIsInRxMode) {
                Log.warn(DebugPrint::Function::Inverter, "unexpected tx irq!");
#if defined(ENABLE_COMPONENT_TIMER)
                this->updateTimeInfo(micros() - startTimeUs);
#endif
                return;
            }

            if (this->multiFrameInverter) {
                Inverter* iv = this->multiFrameInverter;
                if (iv->multiFrame.isElapsed()) {
                    iv->multiFrame.active    = false;
                    this->multiFrameInverter = nullptr;
                } else {
                    iv->send(iv->multiFrame.pid, 0);
#if defined(ENABLE_COMPONENT_TIMER)
                    this->updateTimeInfo(micros() - startTimeUs);
#endif
                    return; // next frame is already in TX; do not enter RX yet
                }
            }

            this->nrfIsInRxMode  = true;
            this->rxOffset       = this->lastIv->info.generation == AhoyLib::Generation::HM
                                       ? 3
                                       : 2; // holds the default channel offset between tx and rx channel (nRF only)
            this->rxChannelIndex = (this->txChannelIndex + this->rxOffset) % RfChannels;
            this->nrf24.listen(mRfChLst[this->rxChannelIndex]);
            this->timeslotStart      = millis();
            this->tempRxChannelIndex = this->rxChannelIndex; // might be better to start off with one channel less?
            this->rxPendular         = false;
#if defined(GENERATION_MI_SUPPORT)
            this->nrfLoopChannels = (this->lastIv->mCmd == MI_REQ_CH1 || this->lastIv->mCmd == MI_REQ_CH2);
#endif
            this->innerLoopTimeout = DURATION_LISTEN_MIN;

            // RX is already running, now the slow part
            const uint8_t hwAttempts = tx_ok ? std::min<uint8_t>(this->nrf24.getRetransmits() + 1, 16) : 16;
            if (tx_ok) {
                this->lastIv->mAckCount++;
                Log.info(DebugPrint::Function::Inverter, "(#%d) ACK received | ATT=%u/16 CH=%02u",
                         this->lastIv->getIndex(), hwAttempts, mRfChLst[this->txChannelIndex]);
            } else {
                Log.warn(DebugPrint::Function::Inverter, "(#%d) ACK missing | ATT=%u/16 CH=%02u",
                         this->lastIv->getIndex(), hwAttempts, mRfChLst[this->txChannelIndex]);
            }
        }

        if (this->rxReady) {
            if (getReceived()) { // check what we got, returns true for last package or success for single frame request
                this->nrfIsInRxMode = false;
                // this->radioWaitTime.startTimeMonitor(DURATION_PAUSE_LASTFR); // let the inverter first end his
                // transmissions
                this->nrf24.stop();
            } else {
                this->innerLoopTimeout = DURATION_LISTEN_MIN;
                this->timeslotStart    = millis();

#if defined(GENERATION_MI_SUPPORT)
                if (!this->nrfLoopChannels)
#endif
                {
                    if (this->isRxInit) {
                        this->isRxInit           = false;
                        this->tempRxChannelIndex = (this->rxChannelIndex + 4) % RfChannels;
                        this->nrf24.setChannel(mRfChLst[this->tempRxChannelIndex]);
                    } else
                        this->rxChannelIndex = this->tempRxChannelIndex;
                }
            }
            this->rxReady = false; // reset
        }
    }
#if defined(ENABLE_COMPONENT_TIMER)
    this->updateTimeInfo(micros() - startTimeUs);
#endif
}

Radio::Type NrfRadio::getRadioType() const { return Type::NRF; }

bool NrfRadio::isSupported(Generation generation) const {
    return (generation == Generation::MI) || (generation == Generation::HM);
}

bool NrfRadio::isChipConnected(void) const { return this->nrf24.isConnected(); }

void NrfRadio::send(Inverter* iv, const HmPacketId pid, const PacketArgs& args) {
    uint8_t* sn = iv->info.serial.b;
#if defined(ENABLE_HM_FIRMWARE_UPDATE_EXPERIMENTAL)
    this->endFirmwareSession();
#endif

    this->nrfIsInRxMode      = false;
    this->rxReady            = false;
    this->activePid          = pid;
    this->multiFrameInverter = (iv->multiFrame.active) ? iv : nullptr;
    this->request.begin(sn, pid, args, &iv->encryption, [&](const uint8_t* payload, const uint8_t len) {
        this->txChannelIndex = iv->heuristics.getRfTxChannelId();
        const uint8_t ch     = mRfChLst[this->txChannelIndex];
        const uint8_t* addr  = reinterpret_cast<const uint8_t*>(&iv->info.radioId.u64);

        // retransmits have sub commands greater than 0x80 and of packet type 0x15
        bool isRetransmit = false;
        if (HmPacketId::StatusAndCommand == pid) {
            const auto& p = std::get<HmPacket::StatusCommandArgs>(args);
            isRetransmit  = ((p.sub & ALL_FRAMES) == ALL_FRAMES);
        }

        if (this->nrf24.isTxActive(ch, addr)) {
            this->nrf24.transmitFast(payload, len); // follow-up frame, CE stays high
        } else {
            this->nrf24.stop();
            this->nrf24.setPower(iv->getPowerLevel());
            if (HmPacketId::WriteGridProfile == pid)
                this->nrf24.setRetries(15);
            else if (!isRetransmit)
                this->nrf24.setRetries(this->txRetriesNext);
            this->nrf24.transmit(ch, addr, payload, len);
        }
        this->txMillis = millis();

        this->lastIv        = iv;
        this->nrfIsInRxMode = false;

        // IvRssi is not included in the inverter GetLossRate receive counter, so it must not increase the DTU TX
        // interval either
        if (pid != HmPacketId::IvRssi)
            iv->mDtuTxCnt++;

        if (this->serialDebug) {
            char msg[120];
            uint8_t pos = snprintf(msg, 120, "(#%d) TX %d CH %2d, %d ret. | ", iv->getIndex(), len, ch,
                                   this->txRetriesNext);

            if (this->printWholeTrace)
                Util::dumpPayload(&msg[pos], 120 - pos, payload, len,
                                  ((this->privacyMode) ? Util::DumpMode::PrivateSerial : Util::DumpMode::Serial));
            else
                snprintf(&msg[pos], 120 - pos, "%02X %02X %02X", payload[0], payload[10], payload[9]);

            Log.info(DebugPrint::Function::Inverter, msg);
        }
    });
}

uint8_t NrfRadio::getDataRate(void) const {
    if (!isChipConnected())
        return 3; // unknown
    return this->nrf24.getDataRate();
}

bool NrfRadio::isPVariant(void) const { return 2 == this->getDataRate(); }

String NrfRadio::describeRxChannel(uint8_t ch, int8_t rssi) {
    char buf[10];
    snprintf(buf, 10, "CH %02d", ch);
    return String(buf);
};

void NrfRadio::setRetriesNext(uint8_t retries) { this->txRetriesNext = retries; }

void NrfRadio::startLoop(NrfRadio* c) {
    for (;;) {
        c->innerLoop();
        ulTaskNotifyTake(pdTRUE, 1); // wake up immediately on IRQ, otherwise after one tick
    }
}

inline bool NrfRadio::getReceived(void) {
    bool isLastPackage      = false;
    bool isRetransmitAnswer = false;
    this->rxReady           = false; // reset for ACK case

    while (uint8_t len = this->nrf24.payloadLength()) {
        packet_t p;
        p.ch     = mRfChLst[this->tempRxChannelIndex];
        p.len    = std::min(len, static_cast<uint8_t>(MAX_RF_PAYLOAD_SIZE));
        p.rssi   = this->nrf24.carrierDetect() ? -63 : -65;
        p.millis = millis() - this->txMillis;
        this->nrf24.read(p.packet, p.len);

        if (p.packet[0] != 0x00) {
            if (!checkIvSerial(p.packet, this->lastIv))
                Log.warn(DebugPrint::Function::Inverter, "RX other inverter ");
            else {
                this->lastIv->registerFragment();
                this->pushReceivedFrame(p);

                if (p.packet[0] == (static_cast<uint8_t>(HmPacketId::StatusAndCommand) +
                                    ALL_FRAMES)) {              // response from get information command
                    isLastPackage = (p.packet[9] > ALL_FRAMES); // > ALL_FRAMES indicates last packet received
                    if (this->lastIv->hasSingleFragmentMissingRequest()) // we only expect one frame here...
                        isRetransmitAnswer = true;
                    else if (isLastPackage) {
                        if (this->lastFrameCallback)
                            lastFrameCallback(p.packet[9] & ALL_FRAMES);
                    }
                }

                this->rxReady = true; // reset in case we first read messages from other inverter or ACK zero payloads
            }
        }
        yield();
    }

    return isLastPackage || isRetransmitAnswer;
}

bool NrfRadio::checkIvSerial(const uint8_t buf[], Inverter* iv) {
    for (uint8_t i = 1; i < 5; i++) {
        if (buf[i] != iv->info.radioId.b[i])
            return false;
    }
    return true;
}
