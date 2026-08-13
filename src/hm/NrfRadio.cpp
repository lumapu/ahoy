//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "NrfRadio.hpp"

NrfRadio::NrfRadio()
    : Radio {}
    , dtuRadioId {0LL}
    , taskHandle {nullptr}

    , txChannelIndex {0}
    , rxChannelIndex {0}
    , tempRxChannelIndex {0}

    , isRxInit {true}
    , rxPendular {false}
    , txRetries {15}
    , rxOffset {3}

    , txMillis {0}
    , findIrqMillis { Rf24TestInterruptTriggerMs }
    , rxReady {0}
    , timeslotStart {0}
    , lastIrqTime {0}

    #if defined(GENERATION_MI_SUPPORT)
    , nrfLoopChannels {false}
    #endif
    , nrfIsInRxMode {false}

    , innerLoopTimeout {DURATION_LISTEN_MIN}

    , spi {}
    , nrf24 {}
    #if defined(SPI_HAL)
    , nrfHal {}
    #endif
    , lastIv {nullptr}
{
    this->type = Component::Type::NrfRadio;;
    this->dtuRadioId = ((uint64_t)(((this->dtuSn >> 24) & 0xFF) | ((this->dtuSn >> 8) & 0xFF00) | ((this->dtuSn << 8) & 0xFF0000) | ((this->dtuSn << 24) & 0xFF000000)) << 8) | 0x01;
}

NrfRadio::~NrfRadio() {
    if (this->taskHandle != nullptr) {
        vTaskDelete(this->taskHandle);
        this->taskHandle = nullptr;
    }
}

#if defined(SPI_HAL)
void NrfRadio::setup(uint8_t pinMosi, uint8_t pinMiso, uint8_t pinSclk, uint8_t pinCe, uint8_t pinCs, uint8_t pinIrq)
#else
void NrfRadio::setup(SPIClass *spi, uint8_t pinCe, uint8_t pinCs, uint8_t pinIrq)
#endif
{
    Log.verbose(DebugPrint::Function::Inverter, "NrfRadio::setup");

    pinMode(pinIrq, INPUT_PULLUP);

    #if defined(SPI_HAL)
        if(!this->nrfHal.isInitialized())
            this->nrfHal.init(pinMosi, pinMiso, pinSclk, pinCs, pinCe, SpiSpeed);
        this->nrf24.reset(new RF24(&this->nrfHal));
        this->nrf24->begin();
    #else
        this->mNrf24.reset(new RF24());
        this->nrf24->begin(spi, pinCe, pinCs);
    #endif
    this->nrf24->setRetries(3, 15); // wait 3*250 = 750us, 16 * 250us -> 4000us = 4ms
    this->nrf24->setDataRate(RF24_250KBPS);
    this->nrf24->enableDynamicPayloads();
    this->nrf24->setCRCLength(RF24_CRC_16);
    this->nrf24->setAddressWidth(5);
    this->nrf24->openReadingPipe(1, reinterpret_cast<uint8_t*>(&this->dtuRadioId));
    this->nrf24->maskIRQ(false, false, false); // enable all receiving interrupts
    this->nrf24->setPALevel(1); // low is default

    if(this->nrf24->isChipConnected()) {
        Log.info(DebugPrint::Function::Inverter, "Radio Config:");
        //this->nrf24->printPrettyDetails();
        //Log.info(DebugPrint::Function::Inverter, "DTU_SN: 0x%08X", this->dtuSn);
    } else
        Log.warn(DebugPrint::Function::Inverter, "WARNING! your NRF24 module can't be reached, check the wiring");


    xTaskCreatePinnedToCore(
        (TaskFunction_t)startLoop,
        "nrf",
        4096,
        this,
        TaskPriority,
        &this->taskHandle,
        TaskCoreNumber
    );
}

void NrfRadio::loop(void) {}

void NrfRadio::innerLoop() {
    // check interrupt status (also possible without inverter)
    /*if (IrqStatus::Unknown == this->irqOk) {
        if(millis() > this->findIrqMillis) {
            this->findIrqMillis = millis() + Rf24TestInterruptTriggerMs;
            this->nrf24->setChannel(mRfChLst[this->txChannelIndex]);
            this->nrf24->openWritingPipe(reinterpret_cast<uint8_t*>(&this->dtuSn));
            this->nrf24->setRetries(0, 0);
            this->nrf24->startFastWrite(mTxBuf.data(), 1, false, true);
        }
        return;
    } else if(this->findIrqMillis != 0) {
        this->nrf24->flush_tx();
        this->nrf24->flush_rx();
        this->findIrqMillis = 0;
    }*/

    if (!this->irqRcvd && !this->nrfIsInRxMode)
        return; // first quick check => nothing to do at all here

    if(NULL == this->lastIv) // prevent reading on NULL object!
        return;

    #if defined(ENABLE_COMPONENT_TIMER)
    uint32_t startTimeUs = micros();
    #endif
    if(!this->irqRcvd) {     // no news from nRF, check timers
        if ((millis() - this->timeslotStart) < this->innerLoopTimeout)
            return; // nothing to do, still waiting

        if (this->radioWaitTime.isTimeout()) { // timeout reached!
            this->nrfIsInRxMode = false;
            this->rxReady = false;
            #if defined(ENABLE_COMPONENT_TIMER)
            this->updateTimeInfo(micros() - startTimeUs);
            #endif
            return;
        }
        // otherwise switch to next RX channel
        this->timeslotStart = millis();
        #if defined(GENERATION_MI_SUPPORT)
        if(!this->nrfLoopChannels && ((this->timeslotStart - this->lastIrqTime) > (DURATION_TXFRAME))) //(DURATION_TXFRAME+DURATION_ONEFRAME)))
            this->nrfLoopChannels = true;
        #endif

        this->rxPendular = !this->rxPendular;
        this->innerLoopTimeout = DURATION_LISTEN_MIN;

        #if defined(GENERATION_MI_SUPPORT)
        if(this->nrfLoopChannels)
            this->tempRxChannelIndex = (this->tempRxChannelIndex + 4) % RfChannels;
        else
        #endif
        {
            this->tempRxChannelIndex = (this->rxChannelIndex + this->rxPendular*4) % RfChannels;
        }

        this->nrf24->setChannel(mRfChLst[this->tempRxChannelIndex]);
        this->isRxInit = false;

        // communicating, but changed RX channel
    } else {
        // here we got news from the nRF
        this->irqRcvd = false;
        bool tx_ok = false;
        bool tx_fail = false;
        this->nrf24->whatHappened(tx_ok, tx_fail, this->rxReady); // resets the IRQ pin to HIGH
        this->lastIrqTime = millis();

        if(tx_ok || tx_fail) { // tx related interrupt, basically we should start listening
            this->nrf24->flush_tx(); // empty TX FIFO

            if(this->nrfIsInRxMode) {
                Log.warn(DebugPrint::Function::Inverter, "unexpected tx irq!");
                #if defined(ENABLE_COMPONENT_TIMER)
                this->updateTimeInfo(micros() - startTimeUs);
                #endif
                return;
            }

            if(this->isMultiFrameActive()) {
                if(tx_fail) {
                    this->abortMultiFramePacket(); // no per-frame retry, whole request fails -> normal timeout handling takes over
                } else if(!this->continueMultiFramePacket()) {
                    #if defined(ENABLE_COMPONENT_TIMER)
                    this->updateTimeInfo(micros() - startTimeUs);
                    #endif
                    return; // next TX frame just went out, stay in TX-wait, do NOT switch to RX yet
                }
                // terminator ACKed (or aborted) -> fall through into the normal RX-switch below
            }

            this->nrfIsInRxMode = true;
            if(tx_ok)
                this->lastIv->mAckCount++;

            this->rxOffset = this->lastIv->info.generation == AhoyLib::Generation::HM ? 3 : 2; // holds the default channel offset between tx and rx channel (nRF only)
            this->rxChannelIndex = (this->txChannelIndex + this->rxOffset) % RfChannels;
            this->nrf24->setChannel(mRfChLst[this->rxChannelIndex]);
            this->nrf24->startListening();
            this->timeslotStart = millis();
            this->tempRxChannelIndex = this->rxChannelIndex;  // might be better to start off with one channel less?
            this->rxPendular = false;
            #if defined(GENERATION_MI_SUPPORT)
            this->nrfLoopChannels = (this->lastIv->mCmd == MI_REQ_CH1 || this->lastIv->mCmd == MI_REQ_CH2);
            #endif
            this->innerLoopTimeout = DURATION_LISTEN_MIN;
        }

        if(this->rxReady) {
            if (getReceived()) { // check what we got, returns true for last package or success for single frame request
                this->nrfIsInRxMode = false;
                this->radioWaitTime.startTimeMonitor(DURATION_PAUSE_LASTFR); // let the inverter first end his transmissions
                this->nrf24->stopListening();
            } else {
                this->innerLoopTimeout = DURATION_LISTEN_MIN;
                this->timeslotStart = millis();

                #if defined(GENERATION_MI_SUPPORT)
                if (!this->nrfLoopChannels)
                #endif
                {
                    if (this->isRxInit) {
                        this->isRxInit = false;
                        this->tempRxChannelIndex = (this->rxChannelIndex + 4) % RfChannels;
                        this->nrf24->setChannel(mRfChLst[this->tempRxChannelIndex]);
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

Radio::Type NrfRadio::getRadioType() const {
    return Type::NRF;
}

bool NrfRadio::isSupported(Generation generation) const {
    return (generation == Generation::MI) || (generation == Generation::HM);
}

bool NrfRadio::isChipConnected(void) const {
    return this->nrf24->isChipConnected();
}

void NrfRadio::sendControlPacket(Inverter *iv, uint8_t cmd, uint16_t *data, bool isRetransmit, uint16_t timeout) {
    this->radioWaitTime.startTimeMonitor(timeout);
    Log.info(DebugPrint::Function::Inverter, "(#%d) sendControlPacket cmd: 0x%02X", iv->getIndex(), cmd);
    initPacket(iv->info.radioId.u64, TX_REQ_DEVCONTROL, SINGLE_FRAME);
    uint8_t cnt = 10;
    if (AhoyLib::Generation::MI != iv->info.generation) {
        mTxBuf[cnt++] = cmd; // cmd -> 0 on, 1 off, 2 restart, 11 active power, 12 reactive power, 13 power factor
        mTxBuf[cnt++] = 0x00;
        if(cmd >= ActivePowerContr && cmd <= PFSet) { // ActivePowerContr, ReactivePowerContr, PFSet
            mTxBuf[cnt++] = (data[0] >> 8) & 0xff; // power limit, multiplied by 10 (because of fraction)
            mTxBuf[cnt++] = (data[0]     ) & 0xff; // power limit
            mTxBuf[cnt++] = (data[1] >> 8) & 0xff; // setting for persistens handlings
            mTxBuf[cnt++] = (data[1]     ) & 0xff; // setting for persistens handling
        }
    }
    #if defined(GENERATION_MI_SUPPORT)
    else { //MI 2nd gen. specific
        uint16_t powerMax = ((iv->powerLimit[1] == RelativNonPersistent) ? 0 : iv->getMaxPower());
        switch (cmd) {
            case Restart:
            case TurnOn:
                mTxBuf[9]  = DRED_55;
                mTxBuf[10] = DRED_AA;
                break;
            case TurnOff:
                mTxBuf[9]  = DRED_AA;
                mTxBuf[10] = DRED_55;
                break;
            case ActivePowerContr:
                if (data[1]<256) { // non persistent
                    mTxBuf[9]  = DRED_5A;
                    mTxBuf[10] = DRED_5A;
                    //Testing only! Original NRF24_DTUMIesp.ino code #L612-L613:
                    //UsrData[0]=0x5A;UsrData[1]=0x5A;UsrData[2]=100;//0x0a;// 10% limit
                    //UsrData[3]=((Limit*10) >> 8) & 0xFF;   UsrData[4]= (Limit*10)  & 0xFF;   //WR needs 1 dec= zB 100.1 W
                    if (!data[1]) {   //     AbsolutNonPersistent
                        mTxBuf[++cnt] = 100; //10% limit, seems to be necessary to send sth. at all, but for MI-1500 this has no effect
                        //works (if ever!) only for absulute power limits!
                        mTxBuf[++cnt] = ((data[0] * 10) >> 8) & 0xff; // power limit in W
                        mTxBuf[++cnt] = ((data[0] * 10)     ) & 0xff; // power limit in W
                    } else if (powerMax) {       //relative, but 4ch-MI (if ever) only accepts absolute values
                        mTxBuf[++cnt] = data[0]; // simple power limit in %, might be necessary to multiply by 10?
                        mTxBuf[++cnt] = ((data[0] * 10 * powerMax) >> 8) & 0xff; // power limit
                        mTxBuf[++cnt] = ((data[0] * 10 * powerMax)     ) & 0xff; // power limit
                    } else {   // might work for 1/2ch MI (if ever)
                        mTxBuf[++cnt] = data[0]; // simple power limit in %, might be necessary to multiply by 10?
                    }
                } else {       // persistent power limit needs to be translated in DRED command (?)
                    /* DRED instruction
                    Order	 Function
                    0x55AA	 Boot without DRM restrictions
                    0xA5A5	 DRM0 shutdown
                    0x5A5A	 DRM5 power limit 0%
                    0xAA55	 DRM6 power limit 50%
                    0x5A55	 DRM8 unlimited power operation
                    */
                    mTxBuf[0] = TxReqDredControl;

                    if (data[1] == 256UL) {   //     AbsolutPersistent
                        if (data[0] == 0 && !powerMax) {
                            mTxBuf[9]  = DRED_A5;
                            mTxBuf[10] = DRED_A5;
                        } else if (data[0] == 0 || !powerMax || data[0] < powerMax/4 ) {
                            mTxBuf[9]  = DRED_5A;
                            mTxBuf[10] = DRED_5A;
                        } else if (data[0] <=  powerMax/4*3) {
                            mTxBuf[9]  = DRED_AA;
                            mTxBuf[10] = DRED_55;
                        } else if (data[0] <=  powerMax) {
                            mTxBuf[9]  = DRED_5A;
                            mTxBuf[10] = DRED_55;
                        } else if (data[0] > powerMax*2) {
                            mTxBuf[9]  = DRED_55;
                            mTxBuf[10] = DRED_AA;
                        }
                    }
                }
                break;
            default:
                return;
        }
        cnt++;
    }
    #endif

    sendPacket(iv, cnt, isRetransmit, (AhoyLib::Generation::MI != iv->info.generation));
}

uint8_t NrfRadio::getDataRate(void) const {
    if(!isChipConnected())
        return 3; // unknown
    return this->nrf24->getDataRate();
}

bool NrfRadio::isPVariant(void) const {
    if(!isChipConnected())
        return this->nrf24->isPVariant();
    return false;
}

String NrfRadio::describeRxChannel(uint8_t ch, int8_t rssi) {
    char buf[10];
    snprintf(buf, 10, "CH %02d", ch);
    return String(buf);
};

void NrfRadio::setRetriesNext(uint8_t retries) {
    this->txRetriesNext = retries;
}

void NrfRadio::startLoop(NrfRadio* c) {
    for(;;) {
        c->innerLoop();
        vTaskDelay(1);
    }
}

inline bool NrfRadio::getReceived(void) {
    bool isLastPackage = false;
    bool isRetransmitAnswer = false;
    this->rxReady = false; // reset for ACK case

    while(this->nrf24->available()) {
        uint8_t len = this->nrf24->getDynamicPayloadSize(); // payload size > 32 -> corrupt payload

        if (len > 0) {
            packet_t p;
            p.ch   = mRfChLst[this->tempRxChannelIndex];
            p.len  = (len > MAX_RF_PAYLOAD_SIZE) ? MAX_RF_PAYLOAD_SIZE : len;
            p.rssi = this->nrf24->testRPD() ? -63 : -65;
            p.millis = millis() - this->txMillis;
            this->nrf24->read(p.packet, p.len);

            if (p.packet[0] != 0x00) {
                if(!checkIvSerial(p.packet, this->lastIv))
                    Log.warn(DebugPrint::Function::Inverter, "RX other inverter ");
                else {
                    this->lastIv->registerFragment();
                    this->bufCtrl.push(p);

                    if (p.packet[0] == (TX_REQ_INFO + ALL_FRAMES)) {  // response from get information command
                        isLastPackage = (p.packet[9] > ALL_FRAMES); // > ALL_FRAMES indicates last packet received
                        if(this->lastIv->hasSingleFragmentMissingRequest()) // we only expect one frame here...
                            isRetransmitAnswer = true;

                        if(isLastPackage)
                            setExpectedFrames(p.packet[9] - ALL_FRAMES);
                    }

                    #if defined(GENERATION_MI_SUPPORT)
                    if(AhoyLib::Generation::MI == this->lastIv->info.generation) {
                        if (p.packet[0] == (0x0f + ALL_FRAMES))                  // response from MI get information command
                            isLastPackage = (p.packet[9] > 0x10);                // > 0x10 indicates last packet received
                        else if ((p.packet[0] != 0x88) && (p.packet[0] != 0x92)) // ignore MI status messages //#0 was p.packet[0] != 0x00 &&
                            isLastPackage = true;                                // response from dev control command
                    }
                    #endif
                    this->rxReady = true; //reset in case we first read messages from other inverter or ACK zero payloads
                }
            }
        }
        yield();
    }

    return isLastPackage || isRetransmitAnswer;
}

void NrfRadio::sendPacket(Inverter *iv, uint8_t len, bool isRetransmit, bool appendCrc16) {
    this->nrf24->setPALevel(iv->getPowerLevel() & 0x03);
    updateCrcs(&len, appendCrc16);

    // set TX and RX channels
    this->txChannelIndex = iv->heuristics.getRfTxChannelId();

    if(this->serialDebug) {
        /*if(!isRetransmit) {
            DPRINT(DBG_INFO, "last tx setup: ");
            DBGPRINT(String(mTxSetupTime));
            DBGPRINTLN("ms");
        }*/
        char msg[300];
        uint8_t pos = snprintf(msg, 300, "(#%d) TX %d CH %2d, %d ret. | ", iv->getIndex(), len, mRfChLst[this->txChannelIndex], this->txRetriesNext);


        if(this->printWholeTrace) {
            if(this->privacyMode)
                ah::dumpBuf(&msg[pos], 300 - pos, mTxBuf.data(), len, 1, 4);
            else
                ah::dumpBuf(&msg[pos], 300 - pos, mTxBuf.data(), len);
        } else
            snprintf(&msg[pos], 300 - pos, "%02X %02X %02X", mTxBuf[0], mTxBuf[10], mTxBuf[9]);

        Log.info(DebugPrint::Function::Inverter, msg);
    }

    this->nrf24->stopListening();
    this->nrf24->flush_rx();
    if(!isRetransmit && (this->txRetries != this->txRetriesNext)) {
        this->nrf24->setRetries(3, this->txRetriesNext);
        this->txRetries = this->txRetriesNext;
    }
    this->nrf24->setChannel(mRfChLst[this->txChannelIndex]);
    this->nrf24->openWritingPipe(reinterpret_cast<uint8_t*>(&iv->info.radioId.u64));
    this->nrf24->startFastWrite(mTxBuf.data(), len, false, true); // false (3) = request ACK response; true (4) reset CE to high after transmission
    this->txMillis = millis();

    this->lastIv = iv;
    iv->mDtuTxCnt++;
    this->nrfIsInRxMode = false;
}

inline bool NrfRadio::checkIvSerial(const uint8_t buf[], Inverter *iv) {
    for(uint8_t i = 1; i < 5; i++) {
        if(buf[i] != iv->info.radioId.b[i])
            return false;
    }
    return true;
}