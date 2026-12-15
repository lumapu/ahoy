//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "hm/Communication.hpp"
#include "utils/Scheduler.hpp"
#include "utils/Util.hpp"

#include "hm/AhoyAlarmParser.hpp"

Communication::Communication(IApp& app, HmSystem& sys)
    : CommQueue()
    , Component(Type::Communication)

    , app {app}
    , sys {sys}

    , state {States::Idle}
    , el {}

    , inverterProcessor {}

    , privacyMode {true}
    , serialDebug {false}
    , printWholeTrace {false}

    , inverterIntervalId {Scheduler::InvalidTimerId}
    , radioWaitTimeId {Scheduler::InvalidTimerId}
    , localPayloadBuffer {}
    , firstTry {false}
    , completeRetry {false}
    , isRetransmit {false}
    , maxFragmentId {0}
    , lastFragmentReceived {false}
    , payload {}
    , cbPayload {nullptr}
    , cbApcLimitAck {nullptr}
    , cbPwrPowerAck {nullptr}
    , cbPwrRebootAck {nullptr}
    , lastEmptyQueueMillis {0}
    , pauseRequested {false}
    , paused {false}
    , printSequenceDuration {false} {}

void Communication::setup(uint16_t sendInterval, bool serialDebug, bool privacyMode, bool printWholeTrace,
                          bool alarmFilterEnabled, const uint16_t* alarmFilterCodes, uint8_t alarmFilterCount,
                          Listener cbApcAck, Listener cbPowerAck, Listener cbRebootAck) {
    this->privacyMode     = privacyMode;
    this->serialDebug     = serialDebug;
    this->printWholeTrace = printWholeTrace;

    Timer.cancelTimer(this->inverterIntervalId);
    this->inverterIntervalId = Timer.every([this]() { getInverterRequests(); }, sendInterval, "Inverter Loop");

    inverterProcessor.setup(serialDebug, alarmFilterEnabled, alarmFilterCodes, alarmFilterCount);

    this->cbApcLimitAck  = cbApcAck;
    this->cbPwrPowerAck  = cbPowerAck;
    this->cbPwrRebootAck = cbRebootAck;

    if (this->radioWaitTimeId == Scheduler::InvalidTimerId)
        this->radioWaitTimeId = Timer.registerMsTimer(0);
}

void Communication::requestPause(bool pause) {
    if (this->pauseRequested == pause)
        return;

    this->pauseRequested = pause;
    Log.info(DebugPrint::Function::Inverter, "FW communication pause request=%d state=%u pending=%u", pause ? 1 : 0,
             static_cast<unsigned>(this->state), static_cast<unsigned>(this->getPendingCount()));
    if (!pause) {
        this->paused = false;
        Log.info(DebugPrint::Function::Inverter, "FW communication resumed");
    }
}

bool Communication::isPaused() const { return this->paused; }

uint32_t Communication::loop() {
    if (this->pauseRequested && States::Idle == this->state) {
        if (!this->paused)
            Log.info(DebugPrint::Function::Inverter, "FW communication paused pending=%u",
                     static_cast<unsigned>(this->getPendingCount()));
        this->paused = true;
        return 0;
    }
    this->paused = false;
    if (States::Idle == this->state) {
        if (!hasPending()) {
            if (this->printSequenceDuration) {
                this->printSequenceDuration = false;
                Log.info(DebugPrint::Function::Inverter, "communication loop duration: %dms",
                         millis() - this->lastEmptyQueueMillis);
            }
            return 0;
        }
        get([this](QueueElement* q) {
            el          = std::move(*q);
            this->state = States::Init;
            if (!this->printSequenceDuration) // entry was added to the queue
                this->lastEmptyQueueMillis = millis();
            this->printSequenceDuration = true;
        });
    }

    if (nullptr != el.iv) {
        if (el.nextTryTs != 0) {
            if (millis() < el.nextTryTs) {
                cmdReset(&el);
                this->state = States::Idle;
                return 0;
            } else
                el.nextTryTs = 0;
        }
        innerLoop(&el);
    }
    return 0;
}

void Communication::getInverterRequests() {
    if (this->pauseRequested)
        return;

    uint8_t pendingCount = getPendingCount();
    uint8_t size         = getQueueSize();
    if (size == pendingCount)
        Log.warn(DebugPrint::Function::Inverter, "send queue overflow!");

    this->sys.loopThroughInverters([this](Inverter* iv) {
        // Update the day/night communication state before deciding whether this polling cycle may be queued.
        iv->checkNightTime(this->app.getSunriseSunSetWithOffset());
        requestInverter(iv);
    });
}

void Communication::requestInverter(Inverter* iv) {
    if (iv->enable) {
        if (!iv->wasZeroed || iv->evtZeroRealtime) {
            zeroInverterData(iv);
        }

        if (!iv->commEnabled) {
            Log.info(DebugPrint::Function::Inverter, "(#%d) no communication to the inverter (night time)",
                     iv->getIndex());
            if (InverterStatus::Off != iv->getStatus())
                iv->checkProducing(); // update status
        } else {
            iv->checkProducing(); // update status

            // Complete 0x35/0x36 before normal encrypted traffic
            if (iv->encryptionEnabled && !iv->encryption.canUseSession()) {
                const HmPacketId handshakePid = iv->encryption.getHandshakePacketId();
                if (HmPacketId::Undefined != handshakePid)
                    addPriorityCommand(iv, handshakePid, 0);
                return;
            }

            auto queueCommand = [this, iv](const TxAction& action) {
                const auto& [pid, sub] = action;
                if (pid == HmPacketId::Undefined)
                    return;

                if (pid == HmPacketId::ControlCommand)
                    addPriorityCommand(iv, pid, sub);
                else
                    addCommand(iv, pid, sub);
            };

            auto [action0, action1] = iv->getNextRequests();
            queueCommand(action0);
            queueCommand(action1);
        }
    }
}

bool Communication::setControlRequest(Inverter* iv, HmSubControlCmd cmd) {
    if (iv->setDevControlRequest(cmd)) {
        if (HmSubControlCmd::ActivePowerContr == cmd)
            iv->stats.activePowerLimit.second = false;
        requestInverter(iv);
        return true;
    }

    return false;
}

void Communication::zeroInverterData(Inverter* iv) {
    // initialize data class with empty data
    Log.debug(DebugPrint::Function::Inverter, "zero inverter (#%d)", iv->getIndex());
    payload.fill(0);

    const HmPacketId pid = HmPacketId::StatusAndCommand;

    if (!iv->wasZeroed) { // only once after boot of Ahoy
        iv->wasZeroed = true;
        inverterProcessor.processPayload(iv, pid, HmSubCmd::InverterDevInform_Simple, payload.data(),
                                         iv->getParser(pid, HmSubCmd::InverterDevInform_Simple).pyldLen, 0, 0);
        inverterProcessor.processPayload(iv, pid, HmSubCmd::InverterDevInform_All, payload.data(),
                                         iv->getParser(pid, HmSubCmd::InverterDevInform_All).pyldLen, 0, 0);
        inverterProcessor.processPayload(iv, pid, HmSubCmd::SystemConfigPara, payload.data(),
                                         iv->getParser(pid, HmSubCmd::SystemConfigPara).pyldLen, 0, 0);
        Data.setInverterData(iv->getIndex(), AhoyLib::InverterCategory::Status, AhoyLib::InverterField::PowerState, 0,
                             0);
    }

    iv->reset();
    inverterProcessor.processPayload(iv, pid, HmSubCmd::RealTimeRunData_Debug, payload.data(),
                                     iv->getParser(pid, HmSubCmd::RealTimeRunData_Debug).pyldLen, 0, 0);

    iv->evtZeroRealtime = false;
}

#if defined(ENABLE_SIMULATOR)
bool Communication::processPayload(Inverter* iv, const uint8_t cmd, const uint8_t* payload, const uint8_t len) {
    return inverterProcessor.processPayload(iv, cmd, payload, len, -67, Timer.getTimestamp());
}
#endif

inline void Communication::innerLoop(QueueElement* q) {
    switch (this->state) {
        default: // States::Idle:
            break;

        case States::Init:
            stateInit(q);
            break;

        case States::Start:
            stateStart(q);
            break;

        case States::Wait:
            if (!Timer.isMsTimerElapsed(this->radioWaitTimeId))
                return;
            this->state = States::CheckFrames;
            break;

        case States::CheckFrames:
            stateCheckFrames(q);
            break;

        case States::CheckPackage:
            stateCheckPackage(q);
            break;
    }
}

void Communication::stateInit(QueueElement* q) {
    if (!Timer.isMsTimerElapsed(this->radioWaitTimeId))
        return;

    if (this->serialDebug)
        q->iv->printHeuristicsStatus();
    q->iv->heuristics.setNextTxChannel();
    q->iv->resetCommunicationRegisters();
    q->iv->radioStatistics.txCnt++;
    reset(q->iv);

    // allow immediate retry for encryption protocol
    const bool encryptionHandshake = (q->pid == HmPacketId::SeedExchange) || (q->pid == HmPacketId::ConfigExchange);
    this->firstTry                 = q->iv->isRadioType(Radio::Type::NRF) &&
                     (q->iv->isNotOff() || (q->iv->encryptionEnabled && encryptionHandshake));
    this->state = States::Start;
}

void Communication::stateStart(QueueElement* q) {
    q->setTs(Timer.getTimestamp());
    q->expectedFrames              = getFramesExpected(q);
    const std::shared_ptr<Radio> r = q->iv->getRadio();
    r->setLastFrameCallback([this](uint8_t frameNumber) { lastFrameCallback(frameNumber); });
    uint16_t timeout = DurationTxFrame + q->expectedFrames * DurationRxFrame + DurationReserve;
    if (q->pid == HmPacketId::WriteGridProfile)
        timeout += 2500;
    Log.debug(DebugPrint::Function::Inverter, "(#%d) frames expected: %d, set tmt: %d", q->iv->getIndex(),
              getFramesExpected(q), timeout);
    Timer.startMsTimer(this->radioWaitTimeId, timeout);
    r->setExpectedRxFrames(q->expectedFrames);
    q->iv->send(q->pid, q->sub);

    if ((!this->isRetransmit) && ((q->sub == static_cast<uint8_t>(HmSubCmd::AlarmData)) ||
                                  (q->sub == static_cast<uint8_t>(HmSubCmd::GridOnProFilePara))))
        q->incrAttempt((q->sub == static_cast<uint8_t>(HmSubCmd::AlarmData)) ? CommQueue::MoreAttemptsAlarmData
                                                                             : CommQueue::MoreAttemptsGridProfile);

    this->isRetransmit = false;
    q->setAttempt();
    this->state = States::Wait;
}

void Communication::stateCheckFrames(QueueElement* q) {
    std::queue<packet_t> buffer = q->iv->getRadio()->takeReceivedFrames();

    if ((buffer.empty() && !this->isRetransmit)) {
        if (q->pid == HmPacketId::WriteGridProfile)
            q->iv->setGridProfileWriteResult(Inverter::GridProfileWriteResult::Error);
        if (this->serialDebug)
            Log.warn(DebugPrint::Function::Inverter, "(#%d) request timeout", q->iv->getIndex());

        if (!q->iv->hasFragment()) {
            if (q->iv->isRadioType(Radio::Type::CMT)) {
                if (!q->iv->cmtSearch.active) {
                    if (++q->iv->autoCatch > 5) {
                        uint8_t toChannel = q->iv->getCmtFrequencyIndex();

                        if (q->iv->autoCatch == 6) {
                            Log.info(DebugPrint::Function::Inverter, "switch: boot");
                            if (!q->iv->getRadio()->switchFrequencyFromBootCh(q->iv, toChannel))
                                Log.error(DebugPrint::Function::Inverter, "(#%d) switch frequency failed!",
                                          q->iv->getIndex());
                        } else {
                            // send the command on the current channel, too
                            Log.info(DebugPrint::Function::Inverter, "switch: %d, auto: %d", toChannel,
                                     q->iv->autoCatch);
                            if (q->iv->getRadio()->switchFrequencyCh(q->iv, toChannel, toChannel))
                                q->iv->autoCatch = 0;
                        }
                    }
                } else {
                    // add next search channel, to speed up -> the normal intervall can be quite slow
                    requestInverter(q->iv);
                }
            } else {
                q->iv->heuristics.setRetriesBad();

                if (this->firstTry) {
                    if (q->attempts < 3 || !(InverterStatus::Producing != q->iv->getStatus()))
                        this->firstTry = false;
                    q->iv->heuristics.evalTxChQuality(false, 0);
                    q->iv->heuristics.setNextTxChannel();
                    q->iv->radioStatistics.retransmits++;
                    Timer.stopMsTimer(this->radioWaitTimeId, true);
                    this->state = States::Start;
                    return;
                }
            }
        }
        closeRequest(q, false);
        return;
    }
    this->firstTry = false; // for correct reset
    if (0 == q->attempts)
        this->isRetransmit = false;

    while (!buffer.empty()) {
        packet_t* p      = &buffer.front();
        q->iv->autoCatch = 0; // reset because submission was successful

        if (validateIvSerial(&p->packet[1], q->iv)) {
            if (q->iv->encryptionEnabled) {
                if (!q->iv->encryption.prepareRx(p->packet, p->len, q->ts)) {
                    Log.warn(DebugPrint::Function::Inverter,
                             "(#%d) encrypted frame validation/decrypt failed (cmd %02X)", q->iv->getIndex(),
                             p->packet[0]);
                    buffer.pop();
                    continue;
                }
            }

            if (this->serialDebug)
                printRxInfo(q, p);
            q->iv->radioStatistics.frmCnt++;

            if (q->pid != HmPacketId::IvRssi) // IvRssi is not part of the inverter GetLossRate counters -> exclude it
                                              // from the DTU RX count
                q->iv->mDtuRxCnt++;

            bool stopLoop = false;
            for (const auto& entry : responseHandlers) {
                if (entry.cmd == p->packet[0]) {
                    stopLoop = (this->*entry.handler)(p, q);
                    break; // only run one function
                }
            }

            if (stopLoop)
                return; // don't wait for empty buffer
        } // else -> serial does not match

        buffer.pop();
        yield();
    }

    this->state = States::CheckPackage;
}

void Communication::stateCheckPackage(QueueElement* q) {
    // search for missing fragments, fragmentNr be "maxFragmentId + 1" if all fragments are there
    uint8_t fragmentNr = 0;
    if (0 != this->maxFragmentId) { // some fragments are there
        uint8_t i = 0;
        while (i < MaxPayloadEntries) {
            // search for first empty buffer
            if (!this->localPayloadBuffer[i].received) {
                fragmentNr = i + 1;
                break;
            }
            i++;
        }
    }

    // check last fragment, but have
    if (this->serialDebug && (!this->lastFragmentReceived))
        Log.warn(DebugPrint::Function::Inverter, "(#%d) last fragment not received", q->iv->getIndex());
    else if (this->maxFragmentId == (fragmentNr - 1))
        fragmentNr = 0;

    if (fragmentNr) {
        if (0 == q->attempts) {
            Log.info(DebugPrint::Function::Inverter, "(#%d) timeout, no attempts left", q->iv->getIndex());
            closeRequest(q, false);
            return;
        }

        // count missing frames
        if (!q->iv->hasSingleFragmentMissingRequest() &&
            (Radio::Type::NRF == q->iv->getRadioType())) { // already checked?
            uint8_t missedFrames = 0;
            for (uint8_t i = 0; i < q->expectedFrames; i++) {
                if (!this->localPayloadBuffer[i].received)
                    missedFrames++;
            }
            if (missedFrames > 3 ||
                (q->sub == static_cast<uint8_t>(HmSubCmd::RealTimeRunData_Debug) && missedFrames > 1) ||
                ((missedFrames > 1) && ((missedFrames + 2) > q->attempts))) {
                if (this->serialDebug)
                    Log.info(DebugPrint::Function::Inverter, "(#%d) %d frames missing -> complete retransmit",
                             q->iv->getIndex(), missedFrames);

                q->iv->heuristics.evalTxChQuality(false, (q->attemptsMax - 1 - q->attempts), true);
                q->iv->radioStatistics.txCnt--;
                q->iv->radioStatistics.retransmits++;
                this->completeRetry = true;
                this->state         = States::Idle;

                // Re-run the complete request without restoring the
                // retry counter. cmdReset() would set it back to five
                // and could keep a request alive indefinitely when the
                // radio link repeatedly loses several fragments.
                cmdRequeue(q);

                if (this->serialDebug)
                    Log.info(DebugPrint::Function::Inverter, "-----");
                return;
            }
        }

        q->setAttempt();

        if (this->serialDebug)
            Log.warn(DebugPrint::Function::Inverter, "(#%d) frame %d missing: request retransmit (%d attempts left)",
                     q->iv->getIndex(), fragmentNr, q->attempts);

        if (!this->isRetransmit)
            q->iv->registerSingleFragmentMissingRequest();

        sendRetransmit(q, (fragmentNr - 1));
        this->isRetransmit = true;
        return;
    }

    if (this->maxFragmentId) {
        if (compilePayload(q)) {
            if ((NULL != this->cbPayload) && (static_cast<uint8_t>(HmSubCmd::GridOnProFilePara) != q->sub) &&
                (static_cast<uint8_t>(HmSubCmd::GetLossRate) != q->sub))
                (this->cbPayload)(q->sub, q->iv);

            closeRequest(q, true);
        } else
            closeRequest(q, false);
    } else {
        Log.info(DebugPrint::Function::Inverter, "(#%d) timeout, nothing received", q->iv->getIndex());
        closeRequest(q, false);
    }
}

bool Communication::onHandshakeResponse(packet_t* p, QueueElement* q) {
    (void)p;
    Log.info(DebugPrint::Function::Inverter, "(#%d) encryption %s accepted", q->iv->getIndex(),
             q->pid == HmPacketId::SeedExchange ? "seed" : "config");
    closeRequest(q, true);
    requestInverter(q->iv);
    return true;
}

bool Communication::onGetInfoResponse(packet_t* p, QueueElement* q) {
    if (parseFrame(q, p)) {
        if (!this->isRetransmit && ((p->packet[9] == 0x02) || (p->packet[9] == 0x82)) && (p->millis < LIMIT_FAST_IV))
            q->iv->heuristics.setRetriesGood(p->millis < LIMIT_VERYFAST_IV);
    }
    return false;
}

bool Communication::onDevCtrlResponse(packet_t* p, QueueElement* q) {
    if (q->iv->encryptionEnabled && q->pid == HmPacketId::WriteGridProfile) {
        const bool ok = p->len == 27 && (p->packet[9] & 0x80) && p->packet[10] == 0 && p->packet[11] == 0;
        Log.info(DebugPrint::Function::Inverter, "(#%d) grid profile write %s", q->iv->getIndex(),
                 ok ? "accepted" : "rejected");
        closeRequest(q, ok);
        return true;
    }

    if (q->iv->encryptionEnabled && q->pid != HmPacketId::ControlCommand)
        return false; // delayed D1 for an already closed command

    const bool ok = parseDevCtrl(p, q);
    closeRequest(q, q->iv->encryptionEnabled || ok);
    return true; // don't wait for empty buffer
}

bool Communication::onRfVersionResponse(packet_t* p, QueueElement* q) {
    parseRfVersion(p, q);
    closeRequest(q, true);
    return true; // don't wait for empty buffer
}

bool Communication::onChannelChange(packet_t* p, QueueElement* q) {
    closeRequest(q, true);
    q->iv->cmtSearch.stop();
    return true; // don't wait for empty buffer
}

bool Communication::onGridProfileResponse(packet_t* p, QueueElement* q) {
    closeRequest(q, parseGridProfileAck(p, q));
    return true; // don't wait for empty buffer
}

bool Communication::onIvRssiResponse(packet_t* p, QueueElement* q) {
    parseIvRssi(p, q);
    closeRequest(q, true);
    return true; // don't wait for empty buffer
}

void Communication::lastFrameCallback(uint8_t frameNumber) {
    Log.debug(DebugPrint::Function::Inverter, "reduced waiting for %dms",
              Timer.getRemainingTimeMsTimer(this->radioWaitTimeId));
    Timer.stopMsTimer(this->radioWaitTimeId, true);
}

void Communication::reset(Inverter* iv) {
    iv->getRadio()->takeReceivedFrames(); // buffer is swapped with empty one

    this->maxFragmentId        = 0;
    this->lastFragmentReceived = false;
    this->isRetransmit         = false;
    for (uint8_t i = 0; i < MaxPayloadEntries; i++) {
        this->localPayloadBuffer[i].clear();
    }
}

inline void Communication::printRxInfo(QueueElement* q, packet_t* p) {
    char msg[300];
    uint8_t pos = 0;

    pos = snprintf(msg, 300, "(#%d) RX  %3dms | %d | %s | ", q->iv->getIndex(), p->millis, p->len,
                   q->iv->getRadio()->describeRxChannel(p->ch, p->rssi).c_str());

    if (this->printWholeTrace)
        Util::dumpPayload(&msg[pos], 300 - pos, p->packet, p->len,
                          ((this->privacyMode) ? Util::DumpMode::PrivateSerial : Util::DumpMode::Serial));
    else
        pos += snprintf(&msg[pos], 300 - pos, "%02X %02x", p->packet[0], p->packet[9]);
    Log.info(DebugPrint::Function::Inverter, msg);
}

inline uint8_t Communication::getFramesExpected(QueueElement* q) {
    if ((q->pid == HmPacketId::SeedExchange) || (q->pid == HmPacketId::ConfigExchange))
        return 1;

    HmSubCmd sub = static_cast<HmSubCmd>(q->sub);

    // calculate expected frame count
    uint8_t frameCnt = 8;
    uint8_t len      = 138;

    if ((HmPacketId::StatusAndCommand == q->pid) && (HmSubCmd::GridOnProFilePara == sub))
        len = 138;
    else if ((HmPacketId::StatusAndCommand == q->pid) && (HmSubCmd::AlarmData == sub)) {
        len = 8 * PayloadChunkSize;
    } else {
        AhoyLib::Parser parser = q->iv->getParser(q->pid, sub);
        len                    = parser.pyldLen;
    }

    frameCnt = (len + PayloadChunkSize - 1) / PayloadChunkSize;

    return std::max(frameCnt, static_cast<uint8_t>(1)); // return at least 1 frame
}

inline bool Communication::validateIvSerial(const uint8_t buf[], Inverter* iv) {
    uint8_t tmp[4];
    CP_U32_BigEndian(tmp, iv->info.radioId.u64 >> 8);
    for (uint8_t i = 0; i < 4; i++) {
        if (tmp[i] != buf[i]) {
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
    return (Util::crc8(buf, len - 1) == buf[len - 1]);
}

inline bool Communication::parseFrame(QueueElement* q, packet_t* p) {
    const uint8_t frameId = p->packet[9];

    if (0x00 == frameId) {
        Log.warn(DebugPrint::Function::Inverter, "invalid frameId 0x00");
        return false; // skip current packet
    } else if ((frameId & 0x7f) > MaxPayloadEntries) {
        Log.warn(DebugPrint::Function::Inverter, "local buffer to small for payload fragments");
        return false;
    }

    if (!checkFrameCrc(p->packet, p->len)) {
        Log.warn(DebugPrint::Function::Inverter, "frame CRC is wrong");
        return false; // CRC8 is wrong, frame invalid
    }

    uint8_t fragmentId = (frameId & 0x7f);
    if (fragmentId > this->maxFragmentId)
        this->maxFragmentId = fragmentId;

    if ((frameId & ALL_FRAMES) == ALL_FRAMES) {
        lastFragmentReceived = true;
        q->expectedFrames    = fragmentId; // update expected frames
    }

    if (this->maxFragmentId > 8) // large payloads, e.g. AlarmData
        q->incrAttempt(this->maxFragmentId - 6);

    frame* f    = &this->localPayloadBuffer[fragmentId - 1];
    f->received = true;
    if (p->len > 11) {
        memcpy(f->buf, &p->packet[10], p->len - 11);
        f->len = p->len - 11;
    }
    f->rssi = p->rssi;

    return true;
}

inline bool Communication::parseDevCtrl(const packet_t* p, QueueElement* q) {
    const HmSubControlCmd responseCmd =
        q->iv->encryptionEnabled ? static_cast<HmSubControlCmd>(q->sub) : static_cast<HmSubControlCmd>(p->packet[12]);

    switch (responseCmd) {
        case HmSubControlCmd::ActivePowerContr:
            if (!q->iv->encryptionEnabled && (p->packet[13] != 0x00))
                return false;
            break;

        case HmSubControlCmd::TurnOn:
            [[fallthrough]];
        case HmSubControlCmd::TurnOff:
            if (this->cbPwrPowerAck)
                (this->cbPwrPowerAck)(q->iv);

            return true;
            break;

        case HmSubControlCmd::Restart:
            if (q->iv->midnightRestartPending) {
                Log.info(DebugPrint::Function::Inverter, "(#%d) midnight restart ACK: zero realtime data",
                         q->iv->getIndex());
                q->iv->midnightRestartPending = false;
                q->iv->evtZeroRealtime        = true;
                q->iv->reset();
            }

            if (this->cbPwrRebootAck)
                (this->cbPwrRebootAck)(q->iv);

            if (q->iv->encryptionEnabled) {
                Log.info(DebugPrint::Function::Inverter, "(#%d) restart ACK: reset encryption session",
                         q->iv->getIndex());
                q->iv->encryption.resetSession();
            }

            return true;
            break;

        default:
            Log.warn(DebugPrint::Function::Inverter, "unknown dev ctrl: 0x%02X", p->packet[12]);
            break;
    }

    const bool accepted =
        q->iv->encryptionEnabled || ((p->packet[10] == 0x00 || p->packet[10] == 0x07) && (p->packet[11] == 0x00));
    if (accepted)
        q->iv->stats.activePowerLimit.second = true;

    Log.info(DebugPrint::Function::Inverter,
             "(#%d) has %s accepted power limit set point %.1f with Active Power Control ", q->iv->getIndex(),
             ((!accepted) ? "not" : ""), (float)q->iv->powerLimitSetPoint.first / 10.0,
             q->iv->powerLimitSetPoint.second);

    // HMS FW >= 2.00.00: use ACK for volatile limits.
    // For an accepted non-persistent command, use the acknowledged set point as
    // the live power-limit value instead of triggering a misleading readback of
    // the persistent limit. Persistent commands keep the normal readback path.
    const bool hmsFw2 = (AhoyLib::Generation::HMS == q->iv->info.generation) && (q->iv->info.firmwareVersion >= 20000);
    const bool volatileLimit = (AbsolutNonPersistent == q->iv->powerLimitSetPoint.second) ||
                               (RelativNonPersistent == q->iv->powerLimitSetPoint.second);

    if (accepted && hmsFw2 && volatileLimit) {
        float liveLimitPercent = -1.0f;

        if (RelativNonPersistent == q->iv->powerLimitSetPoint.second) {
            liveLimitPercent = static_cast<float>(q->iv->powerLimitSetPoint.first) / 10.0f;
        } else if (0 != q->iv->info.powerCapacity) {
            liveLimitPercent = (static_cast<float>(q->iv->powerLimitSetPoint.first) * 10.0f) /
                               static_cast<float>(q->iv->info.powerCapacity);
        }

        if (liveLimitPercent >= 0.0f) {
            q->iv->stats.activePowerLimit.first = static_cast<uint16_t>(liveLimitPercent + 0.5f);
            Data.setInverterData(q->iv->getIndex(), AhoyLib::InverterCategory::Status,
                                 AhoyLib::InverterField::ActivePowerControl, liveLimitPercent, Timer.getTimestamp());

            Log.info(DebugPrint::Function::Inverter,
                     "(#%d) HMS-%uT FW %u.%02u.%02u volatile power limit: %.1f%% (from ACK set point)",
                     q->iv->getIndex(), static_cast<unsigned>(q->iv->info.numCh),
                     static_cast<unsigned>(q->iv->info.firmwareVersion / 10000),
                     static_cast<unsigned>((q->iv->info.firmwareVersion / 100) % 100),
                     static_cast<unsigned>(q->iv->info.firmwareVersion % 100), liveLimitPercent);
        } else {
            q->iv->stats.activePowerLimit.first = 0xffff; // unknown, readback current value
        }
    } else {
        q->iv->stats.activePowerLimit.first = 0xffff; // unknown, readback current value
    }

    if (accepted && this->cbApcLimitAck)
        (this->cbApcLimitAck)(q->iv);

    return accepted;
}

inline bool Communication::parseRfVersion(const packet_t* p, QueueElement* q) {
    if (p->packet[9] == 0x02)
        return inverterProcessor.processPayload(q->iv, q->pid, static_cast<HmSubCmd>(q->sub), &p->packet[10], 14,
                                                p->rssi, q->ts);
    else
        return false;
}

inline bool Communication::parseIvRssi(const packet_t* p, QueueElement* q) {
    return inverterProcessor.processPayload(q->iv, q->pid, HmSubCmd::InitDataState, &p->packet[9], 2, p->rssi, q->ts);
}

inline bool Communication::parseGridProfileAck(const packet_t* p, QueueElement* q) {
    const uint8_t crc8 = Util::crc8(p->packet, p->len - 1);
    if (crc8 != p->packet[p->len - 1]) {
        return false;
    }

    const uint16_t crc    = Util::crc16(&p->packet[10], 6);
    const uint16_t crcRcv = (static_cast<uint16_t>(p->packet[16]) << 8) | p->packet[17];
    if (crc != crcRcv) {
        return false;
    }

    return true;
}

inline bool Communication::compilePayload(QueueElement* q) {
    // Encrypted 0x95 replies are transported as complete AES-CBC blocks.
    // If the final plaintext fragment is shorter than 16 bytes the inverter
    // uses PKCS#7 padding (e.g. 0C repeated 12 times for a 4-byte tail).
    // The legacy Ahoy payload assembler expects the original variable length
    // with the CRC16 as the final two bytes, so strip valid PKCS#7 padding
    // before running the existing CRC/reassembly code. Full 16-byte tails are
    // left untouched.
    if (q->iv->encryptionEnabled && (q->pid == HmPacketId::StatusAndCommand) && (this->maxFragmentId > 0)) {
        frame* last = &this->localPayloadBuffer[this->maxFragmentId - 1];

        if (last->received && (last->len == 16)) {
            const uint8_t padLen = last->buf[15];

            if ((padLen > 0) && (padLen < 16) && ((16 - padLen) >= 2)) {
                bool paddingOk = true;
                for (uint8_t pos = 16 - padLen; pos < 16; pos++) {
                    if (last->buf[pos] != padLen) {
                        paddingOk = false;
                        break;
                    }
                }

                if (paddingOk) {
                    uint16_t prefixCrc = 0xffff;
                    for (uint8_t i = 0; i < (this->maxFragmentId - 1); i++) {
                        if (this->localPayloadBuffer[i].len == 0)
                            return false;
                        prefixCrc =
                            Util::crc16(this->localPayloadBuffer[i].buf, this->localPayloadBuffer[i].len, prefixCrc);
                    }

                    const uint8_t recoveredLen  = 16 - padLen;
                    const uint16_t candidateCrc = Util::crc16(last->buf, recoveredLen - 2, prefixCrc);
                    const uint16_t candidateRcv =
                        (static_cast<uint16_t>(last->buf[recoveredLen - 2]) << 8) | last->buf[recoveredLen - 1];

                    // Only accept the shorter tail if both the PKCS#7 pattern
                    // and the existing Hoymiles payload CRC16 agree. This also
                    // avoids mistaking an unpadded 16-byte tail for padding.
                    if (candidateCrc == candidateRcv) {
                        Log.debug(DebugPrint::Function::Inverter, "(#%d) encrypted PKCS#7 tail trimmed %u -> %u bytes",
                                  q->iv->getIndex(), last->len, recoveredLen);
                        last->len = recoveredLen;
                    }
                }
            }
        }
    }

    uint16_t crc = 0xffff, crcRcv = 0x0000;
    for (uint8_t i = 0; i < this->maxFragmentId; i++) {
        if (this->localPayloadBuffer[i].len == 0)
            return false; // no payload available

        if (i == (this->maxFragmentId - 1)) {
            crc    = Util::crc16(this->localPayloadBuffer[i].buf, this->localPayloadBuffer[i].len - 2, crc);
            crcRcv = (this->localPayloadBuffer[i].buf[this->localPayloadBuffer[i].len - 2] << 8);
            crcRcv |= this->localPayloadBuffer[i].buf[this->localPayloadBuffer[i].len - 1];
        } else
            crc = Util::crc16(this->localPayloadBuffer[i].buf, this->localPayloadBuffer[i].len, crc);
    }

    if (crc != crcRcv) {
        Log.error(DebugPrint::Function::Inverter, "(#%d) CRC Error %s", q->iv->getIndex(),
                  ((q->attempts == 0) ? "-> Fail" : "-> complete retransmit"));
        this->completeRetry = true;
        this->state         = States::Idle;
        return false;
    }

    this->payload.fill(0);
    int8_t rssi  = -127;
    uint16_t len = 0;

    for (uint8_t i = 0; i < this->maxFragmentId; i++) {
        if (this->localPayloadBuffer[i].len + len > BufferSize) {
            Log.error(DebugPrint::Function::Inverter, "payload buffer to small!");
            return true;
        }
        memcpy(&this->payload[len], this->localPayloadBuffer[i].buf, this->localPayloadBuffer[i].len);
        len += this->localPayloadBuffer[i].len;
        // get worst RSSI (high value is better)
        if (this->localPayloadBuffer[i].rssi > rssi)
            rssi = this->localPayloadBuffer[i].rssi;
    }

    if (q->iv->info.generation == AhoyLib::Generation::HM) {
        // fake rssi
        rssi = ivQuality2RadioRSSI(q->iv->heuristics.getMaxRfQuality());
    }

    len -= 2;

    if (this->serialDebug) {
        char msg[300];
        uint8_t pos = snprintf(msg, 300, "(#%d) Payload, len: %d | ", q->iv->getIndex(), len);
        if (this->printWholeTrace) {
            Util::dumpPayload(&msg[pos], (300 - pos), this->payload.data(), len, Util::DumpMode::Unformated);
        }

        Log.info(DebugPrint::Function::Inverter, msg);
    }

    return inverterProcessor.processPayload(q->iv, q->pid, static_cast<HmSubCmd>(q->sub), payload.data(), len, rssi,
                                            q->ts);
}

void Communication::sendRetransmit(QueueElement* q, uint8_t i) {
    Timer.startMsTimer(this->radioWaitTimeId, DurationTxFrame + DurationRxFrame + DurationReserve);
    q->expectedFrames = 1;
    q->iv->getRadio()->setExpectedRxFrames(1);
    q->iv->send(HmPacketId::StatusAndCommand, (SINGLE_FRAME + i));
    q->iv->radioStatistics.retransmits++;

    this->state = States::Wait;
}

void Communication::closeRequest(QueueElement* q, bool crcPass) {
    // Re-handshake after repeated encrypted request failures.
    if (q->iv->encryptionEnabled &&
        ((q->pid == HmPacketId::StatusAndCommand) || (q->pid == HmPacketId::ControlCommand))) {
        if (crcPass)
            q->iv->encryption.registerRequestSuccess();
        else if (q->iv->encryption.registerRequestFailure())
            Log.warn(DebugPrint::Function::Inverter, "(#%d) encryption session lost, restart handshake",
                     q->iv->getIndex());
    }

    if (q->pid == HmPacketId::WriteGridProfile)
        q->iv->setGridProfileWriteResult(crcPass ? Inverter::GridProfileWriteResult::Ok
                                                 : Inverter::GridProfileWriteResult::Error);

    q->iv->heuristics.evalTxChQuality(crcPass, (q->attemptsMax - 1 - q->attempts));
    if (crcPass)
        q->iv->radioStatistics.rxSuccess++;
    else if (q->iv->hasFragment() || this->completeRetry)
        q->iv->radioStatistics.rxFail++; // got no complete payload
    else
        q->iv->radioStatistics.rxFailNoAnswer++; // got nothing

    bool keep = false;
    if ((q->pid == HmPacketId::ControlCommand) && !crcPass) {
        const uint32_t now           = Timer.getTimestamp();
        const uint32_t lastHeartbeat = q->iv->lastHeartbeat;
        const uint32_t heartbeatAge  = ((lastHeartbeat != 0) && (now >= lastHeartbeat)) ? (now - lastHeartbeat) : 0;
        const bool recentlyAvailable =
            (lastHeartbeat != 0) && ((now < lastHeartbeat) || (heartbeatAge < DevControlCommunicationTimeoutSeconds));

        keep = recentlyAvailable;
        if (!keep) {
            Log.warn(DebugPrint::Function::Inverter,
                     "(#%d) dev control aborted, inverter did not respond for at least %u seconds", q->iv->getIndex(),
                     DevControlCommunicationTimeoutSeconds);
        }
    }

    q->iv->resetCommunicationRegisters();

    if (keep && q->iv->commEnabled)
        cmdReset(q); // q will be zero'ed after that command

    this->completeRetry = false;
    Timer.startMsTimer(this->radioWaitTimeId, InverterGapTime);
    this->state = States::Idle;

    if (this->serialDebug)
        Log.info(DebugPrint::Function::Inverter, "-----");
}

// approximate RSSI in dB by invQuality levels from heuristic function (very unscientific but better than nothing :-) )
int8_t Communication::ivQuality2RadioRSSI(int8_t invQuality) {
    int8_t pseudoRSSIdB;
    switch (invQuality) {
        case 4:
            pseudoRSSIdB = -40;
            break;
        case 3:
            pseudoRSSIdB = -45;
            break;
        case 2:
            pseudoRSSIdB = -50;
            break;
        case 1:
            pseudoRSSIdB = -55;
            break;
        case 0:
            pseudoRSSIdB = -60;
            break;
        case -1:
            pseudoRSSIdB = -65;
            break;
        case -2:
            pseudoRSSIdB = -70;
            break;
        case -3:
            pseudoRSSIdB = -75;
            break;
        case -4:
            pseudoRSSIdB = -80;
            break;
        case -5:
            pseudoRSSIdB = -85;
            break;
        case -6:
            pseudoRSSIdB = -90;
            break;
        default:
            pseudoRSSIdB = -95;
            break;
    }
    return (pseudoRSSIdB);
}
