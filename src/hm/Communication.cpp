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
            #if defined(GENERATION_MI_SUPPORT)
            q->iv->mCmd = q->cmd;
            if((AhoyLib::Generation::MI == q->iv->info.generation) && ((q->cmd == MI_REQ_CH1) || (q->cmd == MI_REQ_4CH)))
                q->incrAttempt(q->iv->info.numCh); // 2 more attempts for 2ch, 4 more for 4ch
            #endif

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
                    #if defined(GENERATION_MI_SUPPORT)
                    else if(AhoyLib::Generation::MI == q->iv->info.generation) {
                        parseMiFrame(p, q);
                    }
                    #endif
                } //else -> serial does not match

                buffer.pop();
                yield();
            }

            if(AhoyLib::Generation::MI != q->iv->info.generation) {
                this->state = States::CHECK_PACKAGE;
            }
            #if defined(GENERATION_MI_SUPPORT)
            else {
                if(q->iv->miMultiParts < 6) {
                    this->state = States::WAIT;
                    if(q->iv->isRadioTimeout() && q->attempts) {
                        miRepeatRequest(q);
                        return;
                    }
                } else {
                    this->heuristic.evalTxChQuality(q->iv, true, (q->attemptsMax - 1 - q->attempts));
                    if(((q->cmd == 0x39) && (q->iv->info.getType() == AhoyLib::AhoyInverterInfo::Type::INV_TYPE_4CH))
                        || ((q->cmd == MI_REQ_CH2) && (q->iv->info.getType() == AhoyLib::AhoyInverterInfo::Type::INV_TYPE_2CH))
                        || ((q->cmd == MI_REQ_CH1) && (q->iv->info.getType() == AhoyLib::AhoyInverterInfo::Type::INV_TYPE_1CH))) {
                        miComplete(q->iv);
                    }
                    if(this->serialDebug) {
                        Log.info(DebugPrint::Function::Inverter, "(#%d) Payload (MI got all)", q->iv->getIndex());
                    }
                    closeRequest(q, true);
                }
            }
            #endif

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
    #if defined(GENERATION_MI_SUPPORT)
    else {  //MI
        switch (q->cmd) {
            case MI_REQ_CH1:
            case MI_REQ_CH2:
                return 2;
            case 0x0f: return 3;
            default:   return 1;
        }
    }
    #else
    return 1;
    #endif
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
    #if defined(GENERATION_MI_SUPPORT)
    q->iv->miMultiParts = 0;
    #endif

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

#if defined(GENERATION_MI_SUPPORT)
inline void Communication::parseMiFrame(packet_t *p, QueueElement *q) {
    if((!this->isRetransmit && p->packet[9] == 0x00) && (p->millis < LIMIT_FAST_IV_MI)) //first frame is fast?
        this->heuristic.setIvRetriesGood(q->iv,p->millis < LIMIT_VERYFAST_IV_MI);
    if ((p->packet[0] == MI_REQ_CH1 + ALL_FRAMES)
        || (p->packet[0] == MI_REQ_CH2 + ALL_FRAMES)
        || ((p->packet[0] >= (MI_REQ_4CH + ALL_FRAMES))
            && (p->packet[0] < (0x39 + SINGLE_FRAME))
            )) {
        // small MI or MI 1500 data responses to 0x09, 0x11, 0x36, 0x37, 0x38 and 0x39
        miDataDecode(p, q);
    } else if (p->packet[0] == (0x0f + ALL_FRAMES)) {
        miHwDecode(p, q);
    } else if (p->packet[0] == ( 0x10 + ALL_FRAMES)) {
        // MI response from get Grid Profile information request
        miGPFDecode(p, q);
    }

    else if ((p->packet[0] == 0x88) || (p->packet[0] == 0x92)) {
        record_t *rec = q->iv->getRecordStruct(RealTimeRunData_Debug);  // choose the record structure
        rec->ts = q->ts;
        miStsConsolidate(q, ((p->packet[0] == 0x88) ? 1 : 2), rec, p->packet[10], p->packet[12], p->packet[9], p->packet[11]);
    }
}

inline void Communication::miHwDecode(packet_t *p, QueueElement *q) {
    record_t *rec = q->iv->getRecordStruct(InverterDevInform_All);  // choose the record structure
    rec->ts = q->ts;
    /*
    Polling the device software and hardware version number command
    start byte  Command word     routing address                 target address              User data   check   end byte
    byte[0]  byte[1]     byte[2]     byte[3]     byte[4]     byte[5]     byte[6]     byte[7]     byte[8]     byte[9]     byte[10]    byte[11]    byte[12]
    0x7e     0x0f    xx  xx  xx  xx  YY  YY  YY  YY  0x00    CRC     0x7f
    Command Receipt - First Frame
    start byte  Command word     target address              routing address                 Multi-frame marking     User data   User data   User data   User data   User data   User data   User data   User data   User data   User data   User data   User data   User data   User data   User data   User data   check   end byte
    byte[0]  byte[1]     byte[2]     byte[3]     byte[4]     byte[5]     byte[6]     byte[7]     byte[8]     byte[9]     byte[10]    byte[11]    byte[12]    byte[13]    byte[14]    byte[15]    byte[16]    byte[17]    byte[18]    byte[19]    byte[20]    byte[21]    byte[22]    byte[23]    byte[24]    byte[25]    byte[26]    byte[27]    byte[28]
    0x7e     0x8f    YY  YY  YY  YY  xx  xx  xx  xx  0x00    USFWBuild_VER       APPFWBuild_VER      APPFWBuild_YYYY         APPFWBuild_MMDD         APPFWBuild_HHMM         APPFW_PN                HW_VER      CRC     0x7f
    Command Receipt - Second Frame
    start byte  Command word     target address              routing address                 Multi-frame marking     User data   User data   User data   User data   User data   User data   User data   User data   User data   User data   User data   User data   User data   User data   User data   User data   check   end byte
    byte[0]  byte[1]     byte[2]     byte[3]     byte[4]     byte[5]     byte[6]     byte[7]     byte[8]     byte[9]     byte[10]    byte[11]    byte[12]    byte[13]    byte[14]    byte[15]    byte[16]    byte[17]    byte[18]    byte[19]    byte[20]    byte[21]    byte[22]    byte[23]    byte[24]    byte[25]    byte[26]    byte[27]    byte[28]
    0x7e     0x8f    YY  YY  YY  YY  xx  xx  xx  xx  0x01    HW_PN               HW_FB_TLmValue      HW_FB_ReSPRT        HW_GridSamp_ResValule       HW_ECapValue        Matching_APPFW_PN               CRC     0x7f
    Command receipt - third frame
    start byte  Command word     target address              routing address                 Multi-frame marking     User data   User data   User data   User data   User data   User data   User data   User data   check   end byte
    byte[0]  byte[1]     byte[2]     byte[3]     byte[4]     byte[5]     byte[6]     byte[7]     byte[8]     byte[9]     byte[10]    byte[11]    byte[12]    byte[13]    byte[14]    byte[15]    byte[16]    byte[15]    byte[16]    byte[17]    byte[18]
    0x7e     0x8f    YY  YY  YY  YY  xx  xx  xx  xx  0x12    APPFW_MINVER        HWInfoAddr      PNInfoCRC_gusv      PNInfoCRC_gusv      CRC     0x7f
    */

    /*
    case InverterDevInform_All:
                rec->length  = (uint8_t)(HMINFO_LIST_LEN);
                rec->assign  = (byteAssign_t *)InfoAssignment;
                rec->pyldLen = HMINFO_PAYLOAD_LEN;
                break;
    const byteAssign_t InfoAssignment[] = {
    { FLD_FW_VERSION,           UNIT_NONE,   CH0,  0, 2, 1 },
    { FLD_FW_BUILD_YEAR,        UNIT_NONE,   CH0,  2, 2, 1 },
    { FLD_FW_BUILD_MONTH_DAY,   UNIT_NONE,   CH0,  4, 2, 1 },
    { FLD_FW_BUILD_HOUR_MINUTE, UNIT_NONE,   CH0,  6, 2, 1 },
    { FLD_BOOTLOADER_VER,       UNIT_NONE,   CH0,  8, 2, 1 }
    };
    */

    if ( p->packet[9] == 0x00 ) { //first frame
        //FLD_FW_VERSION
        for (uint8_t i = 0; i < 5; i++) {
            q->iv->setValue(i, rec, (float) ((p->packet[(12+2*i)] << 8) + p->packet[(13+2*i)])/1);
        }
        if(this->serialDebug) {
            Log.info(DebugPrint::Function::Inverter, "(#%d)", q->iv->getIndex());
            Log.info(DebugPrint::Function::Inverter, "HW_VER is %d", (p->packet[24] << 8) + p->packet[25]);
        }
        rec = q->iv->getRecordStruct(InverterDevInform_Simple);  // choose the record structure
        rec->ts = q->ts;
        q->iv->setValue(1, rec, (uint32_t) ((p->packet[24] << 8) + p->packet[25])/1);
        q->iv->miMultiParts +=4;
        rec->mqttSentStatus = MqttSentStatus::NEW_DATA;

    } else if ( p->packet[9] == 0x01 || p->packet[9] == 0x10 ) {//second frame for MI, 3rd gen. answers in 0x10
        Log.info(DebugPrint::Function::Inverter, "(#%d)", q->iv->getIndex());
        if ( p->packet[9] == 0x01 ) {
            Log.info(DebugPrint::Function::Inverter, "got 2nd frame (hw info)");
            /* according to xlsx (different start byte -1!)
            byte[11] to	 byte[14] HW_PN
            byte[15]	 byte[16] HW_FB_TLmValue
            byte[17]	 byte[18] HW_FB_ReSPRT
            byte[19]	 byte[20] HW_GridSamp_ResValule
            byte[21]	 byte[22] HW_ECapValue
            byte[23] to	 byte[26] Matching_APPFW_PN*/
            Log.info(DebugPrint::Function::Inverter, "HW_PartNo 0x%08X", (uint32_t) (((p->packet[10] << 8) | p->packet[11]) << 8 | p->packet[12]) << 8 | p->packet[13]);
            rec = q->iv->getRecordStruct(InverterDevInform_Simple);  // choose the record structure
            rec->ts = q->ts;
            q->iv->setValue(0, rec, (uint32_t) ((((p->packet[10] << 8) | p->packet[11]) << 8 | p->packet[12]) << 8 | p->packet[13])/1);
            rec->mqttSentStatus = MqttSentStatus::NEW_DATA;

            if(this->serialDebug) {
                Log.info(DebugPrint::Function::Inverter, "HW_FB_TLmValue %d", (p->packet[14] << 8) + p->packet[15]);
                Log.info(DebugPrint::Function::Inverter, "HW_FB_ReSPRT %d", (p->packet[16] << 8) + p->packet[17]);
                Log.info(DebugPrint::Function::Inverter, "HW_GridSamp_ResValule %d", (p->packet[18] << 8) + p->packet[19]);
                Log.info(DebugPrint::Function::Inverter, "HW_ECapValue %d", (p->packet[20] << 8) + p->packet[21]);
                Log.info(DebugPrint::Function::Inverter, "Matching_APPFW_PN %d", ((uint32_t) (((p->packet[22] << 8) | p->packet[23]) << 8 | p->packet[24]) << 8 | p->packet[25]));
            }
            if(NULL != this->cbPayload)
                (this->cbPayload)(InverterDevInform_All, q->iv);
            q->iv->miMultiParts +=2;

        } else {
            Log.info(DebugPrint::Function::Inverter, "3rd gen. inverter!");
        }

    } else if ( p->packet[9] == 0x12 ) {//3rd frame
        Log.info(DebugPrint::Function::Inverter, "(#%d) got 3rd frame (hw info)", q->iv->getIndex());
        /* according to xlsx (different start byte -1!)
            byte[11]	 byte[12] APPFW_MINVER
            byte[13]	 byte[14] HWInfoAddr
            byte[15]	 byte[16] PNInfoCRC_gusv
            byte[15]	 byte[16] PNInfoCRC_gusv (this really is double mentionned in xlsx...)
        */
        if(this->serialDebug) {
            Log.info(DebugPrint::Function::Inverter, "APPFW_MINVER %d", (p->packet[10] << 8) + p->packet[11]);
            Log.info(DebugPrint::Function::Inverter, "HWInfoAddr %d", (p->packet[12] << 8) + p->packet[13]);
            Log.info(DebugPrint::Function::Inverter, "PNInfoCRC_gusv %d", (p->packet[14] << 8) + p->packet[15]);
        }
        if(NULL != this->cbPayload)
            (this->cbPayload)(InverterDevInform_Simple, q->iv);
        q->iv->miMultiParts++;
    }
}

inline void Communication::miGPFDecode(packet_t *p, QueueElement *q) {
    record_t *rec = q->iv->getRecordStruct(InverterDevInform_Simple);  // choose the record structure
    rec->ts = q->ts;
    rec->mqttSentStatus = MqttSentStatus::NEW_DATA;

    q->iv->setValue(2, rec, (uint32_t) (((p->packet[10] << 8) | p->packet[11]))); //FLD_GRID_PROFILE_CODE
    q->iv->setValue(3, rec, (uint32_t) (((p->packet[12] << 8) | p->packet[13]))); //FLD_GRID_PROFILE_VERSION

    /* according to xlsx (different start byte -1!)
        Polling Grid-connected Protection Parameter File Command - Receipt
        byte[10]               ST1 indicates the status of the grid-connected protection file. ST1=1 indicates the default grid-connected protection file, ST=2 indicates that the grid-connected protection file is configured and normal, ST=3 indicates that the grid-connected protection file cannot be recognized, ST=4 indicates that the grid-connected protection file is damaged
        byte[11]	 byte[12]   CountryStd variable indicates the national standard code of the grid-connected protection file
        byte[13]	 byte[14]   Version indicates the version of the grid-connected protection file
        byte[15]	 byte[16]
    */
    /*if(this->serialDebug) {
        DPRINT(DBG_INFO,F("ST1 "));
        DBGPRINTLN(String(p->packet[9]));
        DPRINT(DBG_INFO,F("CountryStd "));
        DBGPRINTLN(String((p->packet[10] << 8) + p->packet[11]));
        DPRINT(DBG_INFO,F("Version "));
        DBGPRINTLN(String((p->packet[12] << 8) + p->packet[13]));
    }*/
    q->iv->miMultiParts = 7; // indicate we are ready
}

inline void Communication::miDataDecode(packet_t *p, QueueElement *q) {
    record_t *rec = q->iv->getRecordStruct(RealTimeRunData_Debug);  // choose the parser
    rec->ts = q->ts;
    //this->state = States::IDLE;
    if(q->iv->miMultiParts < 6)
        q->iv->miMultiParts += 6;

    uint8_t datachan = ( p->packet[0] == (MI_REQ_CH1 + ALL_FRAMES) || p->packet[0] == (MI_REQ_4CH + ALL_FRAMES) ) ? CH1 :
                    ( p->packet[0] == (MI_REQ_CH2 + ALL_FRAMES) || p->packet[0] == (0x37 + ALL_FRAMES) ) ? CH2 :
                    p->packet[0] == (0x38 + ALL_FRAMES) ? CH3 :
                    CH4;
    // count in RF_communication_protocol.xlsx is with offset = -1
    q->iv->setValue(q->iv->getPosByChFld(datachan, FLD_UDC, rec), rec, (float)((p->packet[9] << 8) + p->packet[10])/10);

    q->iv->setValue(q->iv->getPosByChFld(datachan, FLD_IDC, rec), rec, (float)((p->packet[11] << 8) + p->packet[12])/10);

    q->iv->setValue(q->iv->getPosByChFld(0, FLD_UAC, rec), rec, (float)((p->packet[13] << 8) + p->packet[14])/10);

    q->iv->setValue(q->iv->getPosByChFld(0, FLD_F, rec), rec, (float) ((p->packet[15] << 8) + p->packet[16])/100);
    q->iv->setValue(q->iv->getPosByChFld(datachan, FLD_PDC, rec), rec, (float)((p->packet[17] << 8) + p->packet[18])/10);

    q->iv->setValue(q->iv->getPosByChFld(datachan, FLD_YD, rec), rec, (float)((p->packet[19] << 8) + p->packet[20])/1);

    q->iv->setValue(q->iv->getPosByChFld(0, FLD_T, rec), rec, (float) ((int16_t)(p->packet[21] << 8) + p->packet[22])/10);
    q->iv->setValue(q->iv->getPosByChFld(0, FLD_IRR, rec), rec, (float) (calcIrradiation(q->iv, datachan)));

    if (datachan == 1)
        q->iv->rssi = p->rssi;
    else if(q->iv->rssi > p->rssi)
        q->iv->rssi = p->rssi;

    if (p->packet[0] >= (MI_REQ_4CH + ALL_FRAMES) ) {
        /*For MI1500:
        if (MI1500) {
            STAT = (uint8_t)(p->packet[25] );
            FCNT = (uint8_t)(p->packet[26]);
            FCODE = (uint8_t)(p->packet[27]);
        }*/
        miStsConsolidate(q, datachan, rec, p->packet[23], p->packet[24]);

        if (p->packet[0] < (0x39 + ALL_FRAMES) ) {
            miNextRequest((p->packet[0] - ALL_FRAMES + 1), q);
        } else {
            q->iv->miMultiParts = 7; // indicate we are ready
        }
    } else if((p->packet[0] == (MI_REQ_CH1 + ALL_FRAMES)) && (q->iv->info.getType() == AhoyLib::AhoyInverterInfo::Type::INV_TYPE_2CH)) {
        miNextRequest(MI_REQ_CH2, q);
        q->iv->mIvRxCnt++;        // statistics workaround...

    } else                        // first data msg for 1ch, 2nd for 2ch
        q->iv->miMultiParts += 6; // indicate we are ready
}

void Communication::miNextRequest(uint8_t cmd, QueueElement *q) {
    this->heuristic.evalTxChQuality(q->iv, true, (q->attemptsMax - 1 - q->attempts));
    this->heuristic.getTxCh(q->iv);
    q->iv->radioStatistics.ivSent++;

    q->iv->getRadio()->setExpectedFrames(getFramesExpected(q));
    q->iv->getRadio()->sendCmdPacket(q->iv, cmd, 0x00, true);

    q->iv->getRadio()->mRadioWaitTime.startTimeMonitor(DURATION_TXFRAME + DURATION_ONEFRAME + DurationReserve[(int)q->iv->getRadioType()]);
    q->iv->miMultiParts = 0;
    q->iv->mGotFragment = 0;
    if(this->serialDebug) {
        Log.info(DebugPrint::Function::Inverter, "(#%d) next: (%d attempts left): 0x%02X", q->iv->getIndex(), q->attempts, cmd);
    }
    this->isRetransmit = true;
    q->changeCmd(cmd);
    //this->state = States::WAIT;
}

void Communication::miRepeatRequest(QueueElement *q) {
    q->setAttempt();    // if function is called, we got something, and we necessarily need more transmissions for MI types...
    q->iv->getRadio()->sendCmdPacket(q->iv, q->cmd, 0x00, true);
    q->iv->radioStatistics.retransmits++;
    q->iv->getRadio()->mRadioWaitTime.startTimeMonitor(DURATION_TXFRAME + DURATION_ONEFRAME + DurationReserve[(int)q->iv->getRadioType()]);
    if(this->serialDebug) {
        Log.info(DebugPrint::Function::Inverter, "(#%d) resend request (%d attempts left): 0x%02X", q->iv->getIndex(), q->attempts, q->cmd);
    }
    //this->isRetransmit = false;
}

void Communication::miStsConsolidate(QueueElement *q, uint8_t stschan,  record_t *rec, uint8_t uState, uint8_t uEnum, uint8_t lState = 0, uint8_t lEnum = 0) {
    //uint8_t status  = (p->packet[11] << 8) + p->packet[12];
    uint16_t statusMi = 3; // regular status for MI, change to 1 later?
    if ( uState == 2 ) {
        statusMi = 5050 + stschan; //first approach, needs review!
        if (lState)
            statusMi +=  lState*10;
    } else if ( uState > 3 ) {
        statusMi = uState*1000 + uEnum*10;
        if (lState)
            statusMi +=  lState*100; //needs review, esp. for 4ch-8310 state!
        //if (lEnum)
        statusMi +=  lEnum;
        if (uEnum < 6) {
            statusMi += stschan;
        }
        if (statusMi == 8000)
            statusMi = 8310;       //trick?
    }

    uint16_t prntsts = (statusMi == 3) ? 1 : statusMi;
    bool stsok = true;
    bool changedStatus = false;  //if true, raise alarms and send via mqtt (might affect single channel only)
    uint8_t oldState = rec->record[q->iv->getPosByChFld(0, FLD_EVT, rec)];
    if ( prntsts != oldState ) { // sth.'s changed?
        stsok = false;
        if( (!oldState) || (!q->iv->alarmCnt) ) {          // initial zero value? => just write this channel to main state and raise changed flags
            changedStatus = true;
            q->iv->alarmCnt = 1; // minimum...
        } else {
            //sth is or was wrong?
            if (q->iv->info.getType() == AhoyLib::AhoyInverterInfo::Type::INV_TYPE_1CH) {
                changedStatus = true;
                if(q->iv->alarmCnt == 2) // we had sth. other than "producing" in the past
                    q->iv->lastAlarm[1].end = q->ts;
                else {                   // copy old state and mark as ended
                    q->iv->lastAlarm[1] = alarm_t(q->iv->lastAlarm[0].code, q->iv->lastAlarm[0].start,q->ts);
                    q->iv->alarmCnt = 2;
                }
            } else if((prntsts != 1) || (q->iv->alarmCnt > 1) ) { // we had sth. other than "producing" in the past in at least one channel (2 and 4 ch types)
                if (q->iv->alarmCnt == 1)
                    q->iv->alarmCnt = (q->iv->info.getType() == AhoyLib::AhoyInverterInfo::Type::INV_TYPE_2CH) ? 5 : 9;
                if(q->iv->lastAlarm[stschan].code != prntsts) { // changed?
                    changedStatus = true;
                    if(q->iv->lastAlarm[stschan].code) // copy old data and mark as ended (if any)
                        q->iv->lastAlarm[(stschan + ((q->iv->info.getType() == AhoyLib::AhoyInverterInfo::Type::INV_TYPE_2CH) ? 2 : 4))] = alarm_t(q->iv->lastAlarm[stschan].code, q->iv->lastAlarm[stschan].start,q->ts);
                    q->iv->lastAlarm[stschan] = alarm_t(prntsts, q->ts,0);
                }
                if(changedStatus) {
                    for (uint8_t i = 1; i <= q->iv->info.numCh; i++) { //start with 1
                        if (q->iv->lastAlarm[i].code == 1) {
                            stsok = true;
                            break;
                        }
                    }
                }
            }
        }
    }

    if (!stsok) {
        q->iv->setValue(q->iv->getPosByChFld(0, FLD_EVT, rec), rec, prntsts);
        q->iv->lastAlarm[0] = alarm_t(prntsts, q->ts, 0);
    }
    if (changedStatus || !stsok) {
        rec->ts = q->ts;
        rec->mqttSentStatus = MqttSentStatus::NEW_DATA;
        q->iv->alarmLastId = prntsts; //iv->alarmMesIndex;
        if (NULL != this->cbAlarm)
            (this->cbAlarm)(q->iv);
        if(this->serialDebug) {
            Log.warn(DebugPrint::Function::Inverter, "New state on CH%d (%d); %s", stschan, prntsts, AhoyAlarmParser::getAlarmStr(prntsts, q->iv->getGeneration()).c_str());
        }
    }

    if (q->iv->alarmMesIndex < rec->record[q->iv->getPosByChFld(0, FLD_EVT, rec)]) {
        q->iv->alarmMesIndex = rec->record[q->iv->getPosByChFld(0, FLD_EVT, rec)]; // seems there's no status per channel in 3rd gen. models?!?
        if (this->serialDebug) {
            Log.info(DebugPrint::Function::Inverter, "(#%d) alarm ID incremented to %d", q->iv->getIndex(), q->iv->alarmMesIndex);
        }
    }
    if(!q->iv->miMultiParts)
        q->iv->miMultiParts = 1; // indicate we got status info (1+2 ch types)
}

void Communication::miComplete(Inverter *iv) {
    if (iv->mGetLossInterval >= AHOY_GET_LOSS_INTERVAL) { // initially mIvRxCnt = mIvTxCnt = 0
        iv->mGetLossInterval = 1;
        iv->radioStatistics.ivSent  = iv->mIvRxCnt + iv->mDtuTxCnt; // iv->mIvRxCnt is the nr. of additional answer frames, default we expect one frame per request
        iv->radioStatistics.ivLoss  = iv->radioStatistics.ivSent - iv->mDtuRxCnt; // this is what we didn't receive
        iv->radioStatistics.dtuLoss = iv->mIvTxCnt; // this is somehow the requests w/o answers in that periode
        iv->radioStatistics.dtuSent = iv->mDtuTxCnt;
        if (this->serialDebug) {
            Log.info(DebugPrint::Function::Inverter, "(#%d) DTU loss: %d/%d frames for %d requests", iv->getIndex(), iv->radioStatistics.ivLoss, iv->radioStatistics.ivSent, iv->radioStatistics.dtuSent);
            if(iv->mAckCount) {
                Log.info(DebugPrint::Function::Inverter, "ACKs: %d", iv->mAckCount);
                iv->mAckCount = 0;
            }
        }
        iv->mIvRxCnt  = 0;  // start new interval, iVRxCnt is abused to collect additional possible frames
        iv->mIvTxCnt  = 0;  // start new interval, iVTxCnt is abused to collect nr. of unanswered requests
        iv->mDtuRxCnt = 0;  // start new interval
        iv->mDtuTxCnt = 0;  // start new interval
    }

    record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
    iv->setValue(iv->getPosByChFld(0, FLD_YD, rec), rec, calcYieldDayCh0(iv,0));

    //preliminary AC calculation...
    float ac_pow = 0;
    if (iv->info.getType() == AhoyLib::AhoyInverterInfo::Type::INV_TYPE_1CH) {
        if ((!iv->lastAlarm[0].code) || (iv->lastAlarm[0].code == 1))
            ac_pow += iv->getValue(iv->getPosByChFld(1, FLD_PDC, rec), rec);
    } else {
        for(uint8_t i = 1; i <= iv->info.numCh; i++) {
            if ((!iv->lastAlarm[i].code) || (iv->lastAlarm[i].code == 1))
                ac_pow += iv->getValue(iv->getPosByChFld(i, FLD_PDC, rec), rec);
        }
    }
    ac_pow = (int) (ac_pow*9.5);
    iv->setValue(iv->getPosByChFld(0, FLD_PAC, rec), rec, (float) ac_pow/10);

    iv->doCalculations();
    rec->mqttSentStatus = MqttSentStatus::NEW_DATA;
    // update status state-machine,
    if (ac_pow)
        iv->isProducing();
    if(NULL != this->cbPayload)
        (this->cbPayload)(RealTimeRunData_Debug, iv);
}
#endif /* defined(GENERATION_MI_SUPPORT)*/
