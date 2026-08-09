//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "Communication.hpp"
#include "utils/Scheduler.hpp"

#include "AhoyAlarmParser.hpp"

Communication::Communication()
    : CommQueue()
    , Component(Type::Communication)

    , state {States::IDLE}
    , el {}

    , inverterProcessor {}

    , privacyMode {true}
    , serialDebug {false}
    , printWholeTrace {false}

    , waitTime {TimeMonitor(0, true)} // start as expired (due to code in RESET state)
    , localPayloadBuffer {}
    , firstTry {false}
    , completeRetry {false}
    , isRetransmit {false}
    , maxFragmentId {0}
    , lastFragmentReceived {false}
    , payload {}
    , cbPayload {nullptr}
    , cbPwrAck {nullptr}
    , cbPwrPowerAck {nullptr}
    , cbPwrRebootAck {nullptr}
    , lastEmptyQueueMillis {0}
    , printSequenceDuration {false}
{}

void Communication::setup(bool serialDebug, bool privacyMode, bool printWholeTrace, bool alarmFilterEnabled, const uint16_t* alarmFilterCodes, uint8_t alarmFilterCount) {
    this->privacyMode = privacyMode;
    this->serialDebug = serialDebug;
    this->printWholeTrace = printWholeTrace;

    inverterProcessor.setup(serialDebug, alarmFilterEnabled, alarmFilterCodes, alarmFilterCount);
}

void Communication::setPowerLimitAckListener(Listener cb) {
    this->cbPwrAck = cb;
}

void Communication::setPowerPowerAckListener(Listener cb) {
    this->cbPwrPowerAck = cb;
}

void Communication::setPowerRebootAckListener(Listener cb) {
    this->cbPwrRebootAck = cb;
}

void Communication::loop() {
    if(States::IDLE == this->state) {
        get([this](bool valid, QueueElement *q) {
            if(!valid) {
                if(this->printSequenceDuration) {
                    this->printSequenceDuration = false;
                    Log.info(DebugPrint::Function::Inverter, "communication loop duration: %dms", millis() - this->lastEmptyQueueMillis);
                }
                return; // empty
            }

            el = std::move(*q);
            this->state = States::INIT;
            if(!this->printSequenceDuration) // entry was added to the queue
                this->lastEmptyQueueMillis = millis();
            this->printSequenceDuration = true;
        });
    }

    if(nullptr != el.iv) {
        if(el.nextTryTs != 0) {
            if(millis() < el.nextTryTs) {
                cmdReset(&el);
                this->state = States::IDLE;
                return;
            } else
                el.nextTryTs = 0;
        }
        innerLoop(&el);
    }
}

void Communication::zeroInverterData(Inverter* iv) {
    // initialize data class with empty data
    Log.debug(DebugPrint::Function::Inverter, "zero inverter (#%d)", iv->getIndex());
    payload.fill(0);

    if(!iv->wasZeroed) { // only once after boot of Ahoy
        iv->wasZeroed = true;
        inverterProcessor.processPayload(iv, InverterDevInform_Simple, payload.data(), iv->getParser(InverterDevInform_Simple).pyldLen, 0, 0);
        inverterProcessor.processPayload(iv, InverterDevInform_All, payload.data(), iv->getParser(InverterDevInform_All).pyldLen, 0, 0);
        inverterProcessor.processPayload(iv, SystemConfigPara, payload.data(), iv->getParser(SystemConfigPara).pyldLen, 0, 0);
        Data.setInverterData(iv->getIndex(), AhoyLib::InverterCategory::Status, AhoyLib::InverterField::PowerState, 0, 0);
    }

    iv->reset();
    inverterProcessor.processPayload(iv, RealTimeRunData_Debug, payload.data(), iv->getParser(RealTimeRunData_Debug).pyldLen, 0, 0);

    iv->evtZeroRealtime = false;
}

#if defined(ENABLE_SIMULATOR)
bool Communication::processPayload(Inverter* iv, const uint8_t cmd, const uint8_t* payload, const uint8_t len) {
    return inverterProcessor.processPayload(iv, cmd, payload, len, -67, Timer.getTimestamp());
}
#endif

inline void Communication::innerLoop(QueueElement *q) {
    switch(this->state) {
        default:
        case States::IDLE:
            break;

        case States::INIT:
            if (!this->waitTime.isTimeout())
                return;

            if(this->serialDebug)
                q->iv->printHeuristicsStatus();
            q->iv->heuristics.setNextTxChannel();
            q->iv->resetCommunicationRegisters();
            q->iv->radioStatistics.txCnt++;
            reset(q->iv);

            this->firstTry = (q->iv->isRadioType(Radio::Type::NRF) && q->iv->isNotOff());
            this->state = States::START;
            break;

        case States::START: {
            q->setTs(Timer.getTimestamp());

            uint16_t timeout = DURATION_TXFRAME + getFramesExpected(q) * DURATION_ONEFRAME + DurationReserve[(int)q->iv->getRadioType()];
            if(q->isDevControl)
                q->iv->sendControlPacket(q->cmd, false, timeout);
            else if(q->cmd == SetGridProfile) {
                uint8_t gpLen = 0;
                const uint8_t *gpBuf = q->iv->getGridProfileWriteBuffer(&gpLen);
                uint8_t frameCnt = (gpLen + Radio::MultiFrameRequest::ChunkSize - 1) / Radio::MultiFrameRequest::ChunkSize;
                timeout += frameCnt * DURATION_TXFRAME + 2500;
                q->iv->getRadio()->startMultiFramePacket(q->iv, TX_REQ_SET_GRID_PROFILE, gpBuf, gpLen, timeout);
            } else if(q->cmd == GetRFVersion)
                q->iv->prepareDevInformCmd(0x00, q->ts, false, timeout, GetRFVersion);
            else
                q->iv->prepareDevInformCmd(q->cmd, q->ts, false, timeout);

            if((!this->isRetransmit) && ((q->cmd == AlarmData) || (q->cmd == GridOnProFilePara)))
                q->incrAttempt((q->cmd == AlarmData) ? CommQueue::MoreAttemptsAlarmData : CommQueue::MoreAttemptsGridProfile);

            this->isRetransmit = false;
            q->setAttempt();
            this->state = States::WAIT;
            }
            break;

        case States::WAIT:
            if (!q->iv->isRadioTimeout())
                return;
            this->state = States::CHECK_FRAMES;
            break;

        case States::CHECK_FRAMES: {
            std::queue<packet_t> buffer;
            std::swap(q->iv->getRadio()->mBufCtrl, buffer);

            if((buffer.empty() && !this->isRetransmit) ) {
                if(this->serialDebug)
                    Log.warn(DebugPrint::Function::Inverter, "(#%d) request timeout", q->iv->getIndex());

                if(!q->iv->hasFragment()) {
                    if(q->iv->isRadioType(Radio::Type::CMT)) {
                        #if defined(ESP32)
                        if(q->iv->autoCatch++ > 5) {
                            q->iv->autoCatch = 0;
                            if(!q->iv->getRadio()->switchFrequencyFromBootCh(q->iv, q->iv->getCmtFrequencyIndex()))
                                Log.error(DebugPrint::Function::Inverter, "(#%d) switch frequency failed!", q->iv->getIndex());
                            // send the command on the current channel, too
                            q->iv->getRadio()->switchFrequencyCh(q->iv, q->iv->getCmtFrequencyIndex(), q->iv->getCmtFrequencyIndex());
                        }

                        this->waitTime.startTimeMonitor(1000);
                        #endif
                    } else {
                        q->iv->heuristics.setRetriesBad();
                        if(AhoyLib::Generation::MI == q->iv->info.generation)
                            q->iv->mIvTxCnt++;

                        if(this->firstTry) {
                            if(q->attempts < 3 || !(InverterStatus::Producing != q->iv->getStatus()))
                                this->firstTry = false;
                            q->iv->heuristics.evalTxChQuality(false, 0);
                            q->iv->heuristics.setNextTxChannel();
                            q->iv->radioStatistics.retransmits++;
                            //q->iv->getRadio()->mRadioWaitTime.stopTimeMonitor();
                            this->state = States::START;
                            return;
                        }
                    }
                }
                closeRequest(q, false);
                break;
            }
            this->firstTry = false; // for correct reset
            if((AhoyLib::Generation::MI != q->iv->info.generation) || (0 == q->attempts))
                this->isRetransmit = false;

            while(!buffer.empty()) {
                packet_t *p = &buffer.front();
                q->iv->autoCatch = 0; // reset because submission was successful

                if(validateIvSerial(&p->packet[1], q->iv)) {
                    if(this->serialDebug)
                        printRxInfo(q, p);
                    q->iv->radioStatistics.frmCnt++;
                    q->iv->mDtuRxCnt++;

                    if (p->packet[0] == (TX_REQ_INFO + ALL_FRAMES)) {  // response from get information command
                        if(parseFrame(q, p)) {
                            if(!this->isRetransmit && ((p->packet[9] == 0x02) || (p->packet[9] == 0x82)) && (p->millis < LIMIT_FAST_IV))
                                q->iv->heuristics.setRetriesGood(p->millis < LIMIT_VERYFAST_IV);
                        }
                    } else if (p->packet[0] == (TX_REQ_DEVCONTROL + ALL_FRAMES)) { // response from dev control command
                        buffer.pop();
                        if(parseDevCtrl(p, q))
                            closeRequest(q, true);
                        else
                            closeRequest(q, false);
                        return; // don't wait for empty buffer
                    } else if(p->packet[0] == (TX_GET_RF_VERSION + ALL_FRAMES)) {
                        buffer.pop();
                        parseRfVersion(p, q);
                        closeRequest(q, true);
                        return;
                    } else if(p->packet[0] == (TX_REQ_SET_GRID_PROFILE + ALL_FRAMES)) {
                        buffer.pop();
                        closeRequest(q, parseGridProfileAck(p, q));
                        return; // don't wait for empty buffer
                    }
                } //else -> serial does not match

                buffer.pop();
                yield();
            }

            if(AhoyLib::Generation::MI != q->iv->info.generation) {
                this->state = States::CHECK_PACKAGE;
            }
            }
            break;

        case States::CHECK_PACKAGE:
            uint8_t fragmentNr = 0;
            if(0 != this->maxFragmentId) {
                uint8_t i = 0;
                while(i < MaxPayloadEntries) {
                    if(this->localPayloadBuffer[i].len == 0) {
                        fragmentNr = i+1;
                        break;
                    }
                    i++;
                }
            }

            // no gaps in received fragments
            if(this->maxFragmentId == (fragmentNr - 1))
                fragmentNr = 0;

            // check last fragment
            if(!this->lastFragmentReceived && (fragmentNr == 0)) {
                if(this->serialDebug)
                    Log.warn(DebugPrint::Function::Inverter, "(#%d) last fragment not received, request retransmit", q->iv->getIndex());

                fragmentNr = this->maxFragmentId + 1;
            }

            if(fragmentNr) {
                if(0 == q->attempts) {
                    Log.info(DebugPrint::Function::Inverter, "(#%d) timeout, no attempts left", q->iv->getIndex());
                    closeRequest(q, false);
                    return;
                }
                //count missing frames
                if(!q->iv->hasSingleFragmentMissingRequest() && (Radio::Type::NRF == q->iv->getRadioType())) {  // already checked?
                    uint8_t missedFrames = 0;
                    for(uint8_t i = 0; i < q->iv->getRadio()->getExpectedFrames(); i++) {
                        if(this->localPayloadBuffer[i].len == 0)
                            missedFrames++;
                    }
                    if(missedFrames > 3 || (q->cmd == RealTimeRunData_Debug && missedFrames > 1) || ((missedFrames > 1) && ((missedFrames + 2) > q->attempts))) {
                        if(this->serialDebug)
                            Log.info(DebugPrint::Function::Inverter, "(#%d) %d frames missing -> complete retransmit", q->iv->getIndex(), missedFrames);

                        q->iv->heuristics.evalTxChQuality(false, (q->attemptsMax - 1 - q->attempts), true);
                        q->iv->radioStatistics.txCnt--;
                        q->iv->radioStatistics.retransmits++;
                        this->completeRetry = true;
                        this->state = States::IDLE;

                        // Re-run the complete request without restoring the
                        // retry counter. cmdReset() would set it back to five
                        // and could keep a request alive indefinitely when the
                        // radio link repeatedly loses several fragments.
                        cmdRequeue(q);

                        if(this->serialDebug)
                            Log.info(DebugPrint::Function::Inverter, "-----");
                        return;
                    }
                }

                q->setAttempt();

                if(this->serialDebug)
                    Log.warn(DebugPrint::Function::Inverter, "(#%d) frame %d missing: request retransmit (%d attempts left)", q->iv->getIndex(), fragmentNr, q->attempts);

                if (!this->isRetransmit)
                    q->iv->registerSingleFragmentMissingRequest();

                sendRetransmit(q, (fragmentNr-1));
                this->isRetransmit = true;
                return;
            }

            if(this->maxFragmentId) {
                if(compilePayload(q)) {
                    if((NULL != this->cbPayload) && (GridOnProFilePara != q->cmd) && (GetLossRate != q->cmd))
                        (this->cbPayload)(q->cmd, q->iv);

                    closeRequest(q, true);
                } else
                    closeRequest(q, false);
            } else {
                Log.info(DebugPrint::Function::Inverter, "(#%d) timeout, nothing received", q->iv->getIndex());
                closeRequest(q, false);
            }

            break;
    }
}

void Communication::reset(Inverter* iv) {
    std::queue<packet_t> empty;
    std::swap(iv->getRadio()->mBufCtrl, empty);

    this->maxFragmentId = 0;
    this->lastFragmentReceived = false;
    this->isRetransmit = false;
    for(uint8_t i = 0; i < MaxPayloadEntries; i++) {
        this->localPayloadBuffer[i].clear();
    }
}

inline void Communication::printRxInfo(QueueElement *q, packet_t *p) {
    char msg[300];
    uint8_t pos = 0;


    if(Radio::Type::NRF == q->iv->getRadioType())
        pos = snprintf(msg, 300, "(#%d) RX  %3dms | %d CH %02d | ", q->iv->getIndex(), p->millis, p->len, p->ch);
    else {
        auto r = q->iv->getRadio();
        if(r && r->getRadioType() == Radio::Type::CMT) {
            auto cmt = static_cast<CmtRadio*>(r.get());
            pos = snprintf(msg, 300, "(#%d) RX %.2fMHz %3dms | %d %ddBm | ", q->iv->getIndex(), cmt->channel2FreqMHz(p->ch),  p->millis, p->len, p->rssi);
        }
    }

    if(this->printWholeTrace) {
        if(this->privacyMode)
            ah::dumpBuf(&msg[pos], 300 - pos, p->packet, p->len, 1, 8);
        else
            ah::dumpBuf(&msg[pos], 300 - pos, p->packet, p->len);
    } else
        pos += snprintf(&msg[pos], 300 - pos, "%02X %02x", p->packet[0], p->packet[9]);
    Log.info(DebugPrint::Function::Inverter, msg);
}


inline uint8_t Communication::getFramesExpected(QueueElement *q) {
    if(q->isDevControl || q->cmd == SetGridProfile)
        return 1;

    if(AhoyLib::Generation::MI != q->iv->info.generation) {
        if (q->cmd == RealTimeRunData_Debug) {
            uint8_t framecnt[4] = {2, 3, 4, 7};
            return framecnt[(uint8_t)q->iv->info.getType()];
        }

        uint8_t retval = 8;
        switch (q->cmd) {
            case InverterDevInform_All:
                [[fallthrough]];
            case GetLossRate:
                [[fallthrough]];
            case SystemConfigPara:
                retval = 1;
                break;
            case AlarmData:
                retval = 0x0c;
                break;
            case GridOnProFilePara:
                retval = 6;
                break;

            /*HardWareConfig           = 3,  // 0x03
            SimpleCalibrationPara    = 4,  // 0x04
            RealTimeRunData_Reality  = 12, // 0x0c
            RealTimeRunData_A_Phase  = 13, // 0x0d
            RealTimeRunData_B_Phase  = 14, // 0x0e
            RealTimeRunData_C_Phase  = 15, // 0x0f
            AlarmUpdate              = 18, // 0x12, Alarm data - all pending alarms
            RecordData               = 19, // 0x13
            InternalData             = 20, // 0x14
            GetSelfCheckState        = 30, // 0x1e
            */

            default: break; // for the moment, this should result in sth. like a default timeout of 500ms
        }
        return retval;
    }

    return 1;
}

inline bool Communication::validateIvSerial(const uint8_t buf[], Inverter *iv) {
    uint8_t tmp[4];
    CP_U32_BigEndian(tmp, iv->info.radioId.u64 >> 8);
    for(uint8_t i = 0; i < 4; i++) {
        if(tmp[i] != buf[i]) {
            /*DPRINT(DBG_WARN, F("Inverter serial does not match, got: 0x"));
            DHEX(buf[0]);DHEX(buf[1]);DHEX(buf[2]);DHEX(buf[3]);
            DBGPRINT(F(", expected: 0x"));
            DHEX(tmp[0]);DHEX(tmp[1]);DHEX(tmp[2]);DHEX(tmp[3]);
            DBGPRINTLN("");*/
            return false;
        }
    }
    return true;
}

inline bool Communication::checkFrameCrc(uint8_t buf[], uint8_t len) {
    return (ah::crc8(buf, len - 1) == buf[len-1]);
}

inline bool Communication::parseFrame(QueueElement *q, packet_t *p) {
    uint8_t *frameId = &p->packet[9];
    if(0x00 == *frameId) {
        Log.warn(DebugPrint::Function::Inverter, "invalid frameId 0x00");
        return false; // skip current packet
    }
    if((*frameId & 0x7f) > MaxPayloadEntries) {
        Log.warn(DebugPrint::Function::Inverter, "local buffer to small for payload fragments");
        return false; // local storage is to small for id
    }

    if(!checkFrameCrc(p->packet, p->len)) {
        Log.warn(DebugPrint::Function::Inverter, "frame CRC is wrong");
        return false; // CRC8 is wrong, frame invalid
    }

    if((*frameId & ALL_FRAMES) == ALL_FRAMES)
        lastFragmentReceived = true;

    this->maxFragmentId = (*frameId & 0x7f);
    if(this->maxFragmentId > 8) // large payloads, e.g. AlarmData
        q->incrAttempt(this->maxFragmentId - 6);

    frame *f = &this->localPayloadBuffer[(*frameId & 0x7f) - 1];
    memcpy(f->buf, &p->packet[10], p->len-11);
    f->len  = p->len - 11;
    f->rssi = p->rssi;

    return true;
}

inline bool Communication::parseDevCtrl(const packet_t *p, QueueElement *q) {
    switch(p->packet[12]) {
        case ActivePowerContr:
            if(p->packet[13] != 0x00)
                return false;
            break;

        case TurnOn: [[fallthrough]];
        case TurnOff: //[[fallthrough]];
            if (NULL != this->cbPwrPowerAck) {
                (this->cbPwrPowerAck)(q->iv);
            }
            return true;
            break;

        case Restart:
            if(q->iv->midnightRestartPending) {
                Log.info(DebugPrint::Function::Inverter, "(#%d) midnight restart ACK: zero realtime data", q->iv->getIndex());
                q->iv->midnightRestartPending = false;
                q->iv->evtZeroRealtime = true;
                q->iv->reset();
            }

            if (NULL != this->cbPwrRebootAck) {
                (this->cbPwrRebootAck)(q->iv);
            }
            return true;
            break;

        default:
            Log.warn(DebugPrint::Function::Inverter, "unknown dev ctrl: 0x%02X", p->packet[12]);
            break;
    }

    bool accepted = true;
    if((p->packet[10] == 0x00 || p->packet[10] == 0x07) && (p->packet[11] == 0x00))
        q->iv->stats.activePowerLimit.second = true;
    else
        accepted = false;

    Log.info(DebugPrint::Function::Inverter, "(#%d) has %s accepted power limit set point %.1f with Active Power Control ", q->iv->getIndex(), ((!accepted) ? "not" : ""), (float)q->iv->powerLimitSetPoint[0]/10.0, q->iv->powerLimitSetPoint[1]);
    q->iv->stats.activePowerLimit.first = 0xffff; // unknown, readback current value
    if (NULL != this->cbPwrAck)
        (this->cbPwrAck)(q->iv);

    return accepted;
}

inline bool Communication::parseRfVersion(const packet_t *p, QueueElement *q) {
    if(p->packet[9] == 0x02)
        return inverterProcessor.processPayload(q->iv, q->cmd, &p->packet[10], 14, -128, q->ts);
    else
        return false;
}

inline bool Communication::parseGridProfileAck(const packet_t *p, QueueElement *q) {
    #warning are the returned 6 bytes an echo of the sent grid profile?
    return true;
}

inline bool Communication::compilePayload(QueueElement *q) {
    uint16_t crc = 0xffff, crcRcv = 0x0000;
    for(uint8_t i = 0; i < this->maxFragmentId; i++) {
        if(i == (this->maxFragmentId - 1)) {
            crc = ah::crc16(this->localPayloadBuffer[i].buf, this->localPayloadBuffer[i].len - 2, crc);
            crcRcv = (this->localPayloadBuffer[i].buf[this->localPayloadBuffer[i].len-2] << 8);
            crcRcv |= this->localPayloadBuffer[i].buf[this->localPayloadBuffer[i].len-1];
        } else
            crc = ah::crc16(this->localPayloadBuffer[i].buf, this->localPayloadBuffer[i].len, crc);
    }

    if(crc != crcRcv) {
        Log.error(DebugPrint::Function::Inverter, "(#%d) CRC Error %s", q->iv->getIndex(), ((q->attempts == 0) ? "-> Fail" : "-> complete retransmit"));
        this->completeRetry = true;
        this->state = States::IDLE;
        return false;
    }

    this->payload.fill(0);
    int8_t rssi = -127;
    uint16_t len = 0;

    for(uint8_t i = 0; i < this->maxFragmentId; i++) {
        if(this->localPayloadBuffer[i].len + len > BufferSize) {
            Log.error(DebugPrint::Function::Inverter, "payload buffer to small!");
            return true;
        }
        memcpy(&this->payload[len], this->localPayloadBuffer[i].buf, this->localPayloadBuffer[i].len);
        len += this->localPayloadBuffer[i].len;
        // get worst RSSI (high value is better)
        if(this->localPayloadBuffer[i].rssi > rssi)
            rssi = this->localPayloadBuffer[i].rssi;
    }

    if(q->iv->info.generation == AhoyLib::Generation::HM) {
        // fake rssi
        rssi = ivQuality2RadioRSSI(q->iv->heuristics.getMaxRfQuality());
    }

    len -= 2;

    if(this->serialDebug) {
        char msg[300];
        uint8_t pos = snprintf(msg, 300, "(#%d) Payload, len: %d | ", q->iv->getIndex(), len);
        if(this->printWholeTrace) {
            ah::dumpBuf(&msg[pos], (300 - pos), this->payload.data(), len);
        }
        Log.info(DebugPrint::Function::Inverter, msg);
    }

    return inverterProcessor.processPayload(q->iv, q->cmd, payload.data(), len, rssi, q->ts);
}

void Communication::sendRetransmit(QueueElement *q, uint8_t i) {
    uint16_t timeout = DURATION_TXFRAME + DURATION_ONEFRAME + DurationReserve[(int)q->iv->getRadioType()];
    q->iv->getRadio()->setExpectedFrames(1);
    q->iv->getRadio()->sendCmdPacket(q->iv, TX_REQ_INFO, (SINGLE_FRAME + i), true, timeout);
    q->iv->radioStatistics.retransmits++;

    this->state = States::WAIT;
}

void Communication::closeRequest(QueueElement *q, bool crcPass) {
    q->iv->heuristics.evalTxChQuality(crcPass, (q->attemptsMax - 1 - q->attempts));
    if(crcPass)
        q->iv->radioStatistics.rxSuccess++;
    else if(q->iv->hasFragment() || this->completeRetry)
        q->iv->radioStatistics.rxFail++; // got no complete payload
    else
        q->iv->radioStatistics.rxFailNoAnswer++; // got nothing
    this->waitTime.startTimeMonitor(1); // maybe remove, side effects unknown

    bool keep = false;
    if(q->isDevControl)
        keep = !crcPass;

    q->iv->resetCommunicationRegisters();

    if(keep && q->iv->commEnabled)
        cmdReset(q); // q will be zero'ed after that command

    this->completeRetry = false;
    this->state = States::IDLE;

    if(this->serialDebug)
        Log.info(DebugPrint::Function::Inverter, "-----");
}

// approximate RSSI in dB by invQuality levels from heuristic function (very unscientific but better than nothing :-) )
int8_t Communication::ivQuality2RadioRSSI(int8_t invQuality) {
    int8_t pseudoRSSIdB;
    switch(invQuality) {
        case  4: pseudoRSSIdB = -40; break;
        case  3: pseudoRSSIdB = -45; break;
        case  2: pseudoRSSIdB = -50; break;
        case  1: pseudoRSSIdB = -55; break;
        case  0: pseudoRSSIdB = -60; break;
        case -1: pseudoRSSIdB = -65; break;
        case -2: pseudoRSSIdB = -70; break;
        case -3: pseudoRSSIdB = -75; break;
        case -4: pseudoRSSIdB = -80; break;
        case -5: pseudoRSSIdB = -85; break;
        case -6: pseudoRSSIdB = -90; break;
        default: pseudoRSSIdB = -95; break;
    }
    return (pseudoRSSIdB);
}
