//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "hm/HmInverter.hpp"
#include "hms/CmtRadio.hpp"
#include "utils/Scheduler.hpp"

Inverter::Inverter(const AhoyLib::HmSerial& serial)
    : enable {false}
    , name {""}
    , commEnabled {true}
    , disableNightCommunication {false}
    , restartAtMidnight {false}
    , encryptionEnabled {false}
    , hasChannelHopping {false}
    , channelHoppingPosition {0}
    , channelName {"", "", "", "", "", ""}

    , info {serial}
    , stats {}

    , alarmLastReceivedIndex {0}
    , alarmLastProcessedIndex {0}
    , alarmCnt {0}

    , powerLimitSetPoint {0, AbsolutNonPersistent}
    , devControlCmd {static_cast<uint8_t>(HmSubCmd::InitDataState)}

    , heuristics {*this, (this->info.generation == AhoyLib::Generation::HM ||
                          this->info.generation == AhoyLib::Generation::MI)}

    , mDtuRxCnt {0}
    , mDtuTxCnt {0}
    , mGetLossInterval {0}
    , mIvRxCnt {0}
    , mIvTxCnt {0}
    , mAckCount {0}

    , lastHeartbeat {0}
    , wasZeroed {false}
    , evtZeroRealtime {false}
    , midnightRestartPending {false}
    , firmwareLoaderActive {false}

    , index {NoIndex}
    , powerLevel {0}
    , status {InverterStatus::Off}
    , radio {}

    , mDevControlRequest {false}
    , gridLen {0}
    , writeGridRequest {false}
    , gridProfileWriteResult {GridProfileWriteResult::None}

    , mAlarmNxtWrPos {0}
    , isProducing {false} {
    if (AhoyLib::Generation::MIT == this->info.generation)
        this->hasChannelHopping = true;

    this->yieldTotalCorrection.fill(0);
    this->channelMaxPower.fill(0);

    initRealtimeDataParser();
    initSystemConfigParser();
    reset();
}

void Inverter::reset() {
    resetRadioStatistics();

    lastAlarm.fill({0, 0, 0, 0});
    alarmCnt                = 0;
    mAlarmNxtWrPos          = 0;
    alarmLastProcessedIndex = 0;

    this->yieldDayOffset.fill(0.0);
    this->yieldDayLast.fill(0.0);

    channelHoppingPosition = 0;

    powerLimitSetPoint = {0, AbsolutNonPersistent};

    stats.clear();

    this->status               = InverterStatus::Off;
    this->firmwareLoaderActive = false;
}

void Inverter::resetRadioStatistics() { memset(&radioStatistics, 0, sizeof(statistics_t)); }

Inverter::TxActionPair Inverter::getNextRequests() {
    auto r = getRadio();
    if (!r)
        return {NoAction, NoAction};

    if (mDevControlRequest) {
        mDevControlRequest = false;
        if (InverterStatus::Off != status) {
            uint8_t cmd   = devControlCmd;
            devControlCmd = static_cast<uint8_t>(HmSubCmd::InitDataState);
            return {{HmPacketId::ControlCommand, cmd}, NoAction};
        }
        if (InverterStatus::Standby != status) {
            Log.warn(DebugPrint::Function::Inverter, "Inverter is not avail");
        }
        return {NoAction, NoAction};
    }

    if (this->writeGridRequest) {
        this->writeGridRequest = false;
        return {WriteGrid, NoAction};
    }

    mGetLossInterval++;

    if (r->isSupported(AhoyLib::Generation::HM) && !heuristics.isTxAtMax()) {
        // train heuristic with live data
        return {LiveData, NoAction};
    }

    if (isRadioType(Radio::Type::CMT) && this->cmtSearch.active)
        return {{HmPacketId::ChannelChange, this->cmtSearch.getChannel()}, NoAction};

    const uint8_t initDataState = static_cast<uint8_t>(HmSubCmd::InitDataState);

    if (0 == info.radioHardwareVersion)
        return {GetRfVersion, LiveData};

    if (0 == info.firmwareVersion)
        return {DevInformAll, LiveData};

    if (stats.activePowerLimit.first == 0xffff)
        return {SystemConfigPara, LiveData};

    if (initDataState != devControlCmd) {
        uint8_t cmd      = devControlCmd;
        devControlCmd    = initDataState;
        mGetLossInterval = 1;
        return {{HmPacketId::ControlCommand, cmd}, NoAction};
    }
    if ((alarmLastProcessedIndex != alarmLastReceivedIndex) && (alarmLastReceivedIndex != 0))
        return {AlarmData, LiveData};

    if (0 == info.hardwareVersion)
        return {DevInformSimple, LiveData};

    if ((0 == this->gridLen) && this->readGrid)
        return {GetGrid, LiveData};

    if (mGetLossInterval > GetLossRateInterval) {
        mGetLossInterval = 1;
        TxAction second  = NoAction;
        if (info.radioFirmwareVersion != RfFwNoIvRssi) // RF FW 0.176.1.10 does not answer the IvRssi request
            second = GetIvRssi;

        return {GetLoss, second};
    }

    return {LiveData, NoAction};
}

void Inverter::checkNightTime(const std::pair<uint32_t, uint32_t> sunEvents) {
    const auto [sunrise, sunset] = sunEvents;
    const uint32_t timestamp     = Timer.getTimestamp();

    // Night communication disabled in the settings: keep polling all day
    // start communication if time is not set
    if (!disableNightCommunication || !timestamp || !sunrise || !sunset) {
        commEnabled = true;
        return;
    }

    // Normal daytime window
    if ((timestamp > sunrise) && (timestamp < sunset)) {
        commEnabled = true;
        return;
    }

    // After sunset, keep communicating as long as the inverter still answers.
    // This gives it enough time to send its natural final 0 W values. Once no
    // heartbeat has been received for StatusOffThresholdSeconds, polling stops
    if ((lastHeartbeat != 0) && ((timestamp - lastHeartbeat) <= StatusOffThresholdSeconds)) {
        commEnabled = true;
        return;
    }

    // No valid answer for the complete offline timeout outside daytime
    commEnabled = false;
}

AhoyLib::Generation Inverter::getGeneration() { return this->info.generation; }

std::shared_ptr<Radio> Inverter::getRadio() const {
    std::lock_guard<std::mutex> lock(this->radioMutex);
    return radio.lock();
}

void Inverter::enableEncryption(bool enable) {
    this->encryptionEnabled = enable;
    encryption.setEnabled(enable);
}

void Inverter::setRadio(const std::shared_ptr<Radio>& r) {
    std::lock_guard<std::mutex> lock(this->radioMutex);
    this->radio = r;
}

Radio::Type Inverter::getRadioType() {
    auto r = getRadio();
    return (r) ? r->getRadioType() : Radio::Type::UNKNOWN;
}

bool Inverter::isRadioType(Radio::Type type) const {
    auto r = getRadio();
    if (!r)
        return false;
    return (r->getRadioType() == type);
}

const AhoyLib::HmSerial& Inverter::getRadioId() const { return this->info.radioId; }

void Inverter::printHeuristicsStatus() const {
    this->heuristics.printStatus(this->index);

    uint8_t powerLevel = this->powerLevel;
    auto r             = getRadio();
    if (!r)
        return;
    if (r->isSupported(AhoyLib::Generation::HMS))
        powerLevel -= 10;

    Log.info(DebugPrint::Function::Inverter, "(#%d) Radio infos: t: %d, s: %d, f: %d, n: %d | p: %d", this->index,
             this->radioStatistics.txCnt, this->radioStatistics.rxSuccess, this->radioStatistics.rxFail,
             this->radioStatistics.rxFailNoAnswer, powerLevel);
}

void Inverter::send(const HmPacketId pid, const uint8_t sub) {
    auto r = getRadio();
    if (r) {
        HmPacket::PacketArgs args;

        auto doMultiFrame = [this, &args]() {
            uint8_t remaining = this->multiFrame.len - this->multiFrame.offset;
            uint8_t chunkLen  = (remaining > HmPacket::ChunkSize) ? HmPacket::ChunkSize : remaining;

            bool lastFrame = (chunkLen + this->multiFrame.offset) >= this->multiFrame.len;
            if (lastFrame) {
                if (chunkLen <= 14) // only last frame if payload is small enough to fit CRC16
                    this->multiFrame.frameId |= ALL_FRAMES;
                else
                    lastFrame = false;
            }

            args = HmPacket::WriteMultiFrameArgs {.frameId = this->multiFrame.frameId,
                                                  .payload = &this->multiFrame.payload[this->multiFrame.offset],
                                                  .len     = chunkLen};
            this->multiFrame.frameId++;
            this->multiFrame.offset += chunkLen;
            if (lastFrame)
                this->multiFrame.finish();
        };

        if (HmPacketId::StatusAndCommand == pid) {
            args = HmPacket::StatusCommandArgs {
                .sub     = sub,
                .alarmId = static_cast<uint32_t>((static_cast<uint8_t>(HmSubCmd::RealTimeRunData_Debug) == sub)
                                                     ? this->alarmLastProcessedIndex
                                                     : 0)};
        } else if (HmPacketId::ControlCommand == pid) {
            args =
                HmPacket::ControlCommandArgs {.cmd     = sub,
                                              .control = static_cast<uint32_t>((this->powerLimitSetPoint.first << 16) |
                                                                               (this->powerLimitSetPoint.second))};
        } else if (HmPacketId::ChannelChange == pid) {
            r->switchChannel(sub, true); // change send channel
            // set channel to target for the payload
            args = HmPacket::ChannelChangeArgs {.channel = getCmtFrequencyIndex()};
        } else if (HmPacketId::WriteGridProfile == pid) {
            if (!this->multiFrame.active)
                this->multiFrame.start(this->gridProfile.data(), this->gridLen, pid, 3000);

            doMultiFrame();
        }

        r->send(this, pid, args);
    }
}

void Inverter::setChannelHoppingMode(bool enable) { this->hasChannelHopping = enable; }

bool Inverter::hasIndex() const { return this->index == NoIndex; }

uint8_t Inverter::getIndex() const { return this->index; }

void Inverter::setIndex(uint8_t index) { this->index = index; }

uint8_t Inverter::getPowerLevel() { return this->powerLevel; }

void Inverter::setPowerLevel(uint8_t powerLevel) { this->powerLevel = powerLevel; }

bool Inverter::setDevControlRequest(HmSubControlCmd cmd) {
    if (InverterStatus::Off == this->status)
        return false;

    mDevControlRequest = true;
    devControlCmd      = static_cast<uint8_t>(cmd);

    if (HmSubControlCmd::Restart == cmd) {
        // do not reset if the restart was triggered on midnight
        if (!this->midnightRestartPending)
            reset();
    } else if (HmSubControlCmd::TurnOff == cmd) {
        this->status = InverterStatus::Standby;
        Data.setInverterData(this->index, AhoyLib::InverterCategory::Status, AhoyLib::InverterField::PowerState,
                             static_cast<uint8_t>(this->status), 0);
    } else if ((HmSubControlCmd::TurnOn == cmd) && (InverterStatus::Standby == this->status)) {
        this->status               = InverterStatus::Off;
        this->firmwareLoaderActive = false;
        stats.activePowerLimit     = {0xffff, false};
        Data.setInverterData(this->index, AhoyLib::InverterCategory::Status, AhoyLib::InverterField::PowerState,
                             static_cast<uint8_t>(this->status), 0);
    } else { // power limit
        if (info.firmwareVersion >= 10112) {
            if (powerLimitSetPoint.second == AbsolutPersistent)
                powerLimitSetPoint.second = AbsolutPersistentPDL;
            else if (powerLimitSetPoint.second == RelativPersistent)
                powerLimitSetPoint.second = RelativPersistentPDL;
        }
    }

    return true;
}

bool Inverter::setDevCommand(uint8_t cmd) {
    bool retval = (InverterStatus::Off != this->status);
    if (retval)
        devControlCmd = cmd;
    return retval;
}

Inverter::InverterStatus& Inverter::setHeartbeat(uint32_t timestamp) {
    this->lastHeartbeat = timestamp;
    checkProducing();
    return this->status;
}

bool Inverter::checkAvailable() {
    bool avail        = false;
    uint32_t timeDiff = Timer.getTimestamp() - this->lastHeartbeat;

    InverterStatus newState = this->status;

    if (this->lastHeartbeat == 0)
        return avail; // why?!

    if (timeDiff < InactiveThresholdSeconds)
        avail = true;

    if (avail) {
        if (this->status < InverterStatus::Producing)
            newState = InverterStatus::Starting;
    } else {
        if (timeDiff > StatusOffThresholdSeconds) {
            if (this->status != InverterStatus::Off) {
                newState = InverterStatus::Off;

                // Clear stale realtime DC values once the inverter is definitely
                // offline. Do not use evtZeroRealtime here, because that path also
                // resets other realtime values such as YieldDay.
                const uint32_t zeroTimestamp = Timer.getTimestamp();
                for (uint8_t channel = 1; channel <= info.numCh; channel++) {
                    Data.setInverterData(this->index, static_cast<AhoyLib::InverterCategory>(channel),
                                         AhoyLib::InverterField::Power, 0.0f, zeroTimestamp);
                }
                // Also clear stale AC power. If the inverter disappears without
                // sending a final 0 W frame, the last AC value would otherwise stay
                // visible and published through MQTT overnight.
                Data.setInverterData(this->index, AhoyLib::InverterCategory::AcChannel, AhoyLib::InverterField::Power,
                                     0.0f, zeroTimestamp);
                Data.setInverterData(this->index, AhoyLib::InverterCategory::Total, AhoyLib::InverterField::PowerDc,
                                     0.0f, zeroTimestamp);
                Data.setInverterData(this->index, AhoyLib::InverterCategory::Status, AhoyLib::InverterField::Efficiency,
                                     0.0f, zeroTimestamp);

                // Flush the synthetic zero values immediately. MQTT batches inverter
                // updates until PayloadComplete is received; without this marker,
                // the last non-zero DC value can remain published overnight.
                Data.setInverterData(this->index, AhoyLib::InverterCategory::Status,
                                     AhoyLib::InverterField::PayloadComplete, 1.0f, zeroTimestamp);

                stats.activePowerLimit = {0xffff, false}; // power limit will be read once inverter becomes available
                alarmLastReceivedIndex = 0;
                auto r                 = getRadio();
                if (r) {
                    if (r->isSupported(this->info.generation))
                        heuristics.clear();
                }
            }
        } else
            newState = InverterStatus::WasOn;
    }

    if (newState != this->status) {
        this->status = newState;
        Data.setInverterData(this->index, AhoyLib::InverterCategory::Status, AhoyLib::InverterField::PowerState,
                             static_cast<uint8_t>(this->status), this->lastHeartbeat);
    }

    return avail;
}

bool Inverter::checkProducing() {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:isProducing");

    if (InverterStatus::Standby == this->status)
        return false;

    bool avail              = checkAvailable();
    InverterStatus newState = this->status; // needs to be behind "checkAvailable()"

    if (avail) {
        if (this->isProducing)
            newState = InverterStatus::Producing;
        else if (InverterStatus::Producing == this->status)
            newState = InverterStatus::WasProducing;
    }

    if (newState != this->status) {
        this->status = newState;
        Data.setInverterData(this->index, AhoyLib::InverterCategory::Status, AhoyLib::InverterField::PowerState,
                             static_cast<uint8_t>(this->status), this->lastHeartbeat);
    }

    return this->isProducing;
}

Inverter::InverterStatus Inverter::getStatus() { return this->status; }

void Inverter::setStatusStandby() {
    this->status = InverterStatus::Standby;
    Data.setInverterData(this->index, AhoyLib::InverterCategory::Status, AhoyLib::InverterField::PowerState,
                         static_cast<uint8_t>(this->status), this->lastHeartbeat);
}

bool Inverter::isNotOff() { return InverterStatus::Off != this->status; }

const AhoyLib::Parser& Inverter::getParser(const HmPacketId pid, const HmSubCmd cmd) const {
    if (HmPacketId::StatusAndCommand == pid) {
        switch (cmd) {
            case HmSubCmd::RealTimeRunData_Debug:
                return parserRealtimeDebug; // 11 = 0x0b
            case HmSubCmd::InverterDevInform_Simple:
                return parserSimpleInfo; //  0 = 0x00
            case HmSubCmd::InverterDevInform_All:
                return parserInfo; //  1 = 0x01
            case HmSubCmd::SystemConfigPara:
                return parserConfig; //  5 = 0x05
            case HmSubCmd::AlarmData:
                return parserAlarm; // 17 = 0x11
            default:
                return parserEmtpy;
        }
    } else if (HmPacketId::GetIvRFVersion == pid) {
        return parserRfVersion;
    } else if (HmPacketId::IvRssi == pid) {
        return parserRssi;
    }

    return parserEmtpy;
}

void Inverter::refreshFirmwareDependentParsers() {
    initSystemConfigParser();
    initRealtimeDataParser();
}

void Inverter::initSystemConfigParser() {
    parserConfig.length = AhoyLib::SystemConfigParaAssignmentListLength;
    parserConfig.assign = (AhoyLib::DataAssignment*)AhoyLib::SystemConfigParaAssignment;

    if ((AhoyLib::Generation::MIT == this->info.generation) && (this->info.firmwareVersion >= 10400)) {
        // MIT firmware versions >= 1.04.00 require the extended payload
        parserConfig.pyldLen = AhoyLib::SystemConfigParaAssignmentPayloadLengthNew;
    } else if ((AhoyLib::Generation::HMS == this->info.generation) && (this->info.firmwareVersion >= 20000)) {
        // HMS firmware versions >= 2.00.00 require the extended payload
        parserConfig.pyldLen = AhoyLib::SystemConfigParaAssignmentPayloadLengthNew;
    } else {
        parserConfig.pyldLen = AhoyLib::SystemConfigParaAssignmentPayloadLength;
    }
}

void Inverter::initRealtimeDataParser() {
    if (AhoyLib::AhoyInverterInfo::Type::INV_TYPE_1CH == info.getType()) {
        if ((AhoyLib::Generation::HM == info.generation) || (AhoyLib::Generation::HMS == info.generation) ||
            (AhoyLib::Generation::MI == info.generation)) {
            parserRealtimeDebug.length  = AhoyLib::Inverter1InputAssignmentListLength;
            parserRealtimeDebug.assign  = (AhoyLib::DataAssignment*)AhoyLib::Inverter1InputAssignment;
            parserRealtimeDebug.pyldLen = AhoyLib::Inverter1InputAssignmentPayloadLength;
        }
    } else if (AhoyLib::AhoyInverterInfo::Type::INV_TYPE_2CH == info.getType()) {
        if ((AhoyLib::Generation::HM == info.generation) || (AhoyLib::Generation::MI == info.generation)) {
            parserRealtimeDebug.length  = AhoyLib::HmSeries2InputAssignmentListLength;
            parserRealtimeDebug.assign  = (AhoyLib::DataAssignment*)AhoyLib::HmSeries2InputAssignment;
            parserRealtimeDebug.pyldLen = AhoyLib::HmSeries2InputAssignmentPayloadLength;
        } else if (AhoyLib::Generation::HMS == info.generation) {
            parserRealtimeDebug.length  = AhoyLib::HmsSeries2InputAssignmentListLength;
            parserRealtimeDebug.assign  = (AhoyLib::DataAssignment*)AhoyLib::HmsSeries2InputAssignment;
            parserRealtimeDebug.pyldLen = AhoyLib::HmsSeries2InputAssignmentPayloadLength;
        }
    } else if (AhoyLib::AhoyInverterInfo::Type::INV_TYPE_4CH == info.getType()) {
        if ((AhoyLib::Generation::HM == info.generation) || (AhoyLib::Generation::MI == info.generation)) {
            parserRealtimeDebug.length  = AhoyLib::HmSeries4InputAssignmentListLength;
            parserRealtimeDebug.assign  = (AhoyLib::DataAssignment*)AhoyLib::HmSeries4InputAssignment;
            parserRealtimeDebug.pyldLen = AhoyLib::HmSeries4InputAssignmentPayloadLength;
        } else if (AhoyLib::Generation::HMS == info.generation) {
            parserRealtimeDebug.length  = AhoyLib::HmsSeries4InputAssignmentListLength;
            parserRealtimeDebug.assign  = (AhoyLib::DataAssignment*)AhoyLib::HmsSeries4InputAssignment;
            parserRealtimeDebug.pyldLen = AhoyLib::HmsSeries4InputAssignmentPayloadLength;
        } else if (AhoyLib::Generation::HMT == info.generation) {
            parserRealtimeDebug.length  = AhoyLib::HmtSeries4InputAssignmentListLength;
            parserRealtimeDebug.assign  = (AhoyLib::DataAssignment*)AhoyLib::HmtSeries4InputAssignment;
            parserRealtimeDebug.pyldLen = AhoyLib::HmtSeries4InputAssignmentPayloadLength;
        } else if (AhoyLib::Generation::MIT == info.generation) {
            parserRealtimeDebug.length = AhoyLib::MitSeries4InputAssignmentListLength;
            parserRealtimeDebug.assign = (AhoyLib::DataAssignment*)AhoyLib::MitSeries4InputAssignment;

            // MIT firmware versions >= 1.04.00 use the extended realtime payload
            if (info.firmwareVersion >= 10400)
                parserRealtimeDebug.pyldLen = AhoyLib::MitSeries4InputAssignmentPayloadLengthNew;
            else
                parserRealtimeDebug.pyldLen = AhoyLib::MitSeries4InputAssignmentPayloadLength;
        }
    } else if (AhoyLib::AhoyInverterInfo::Type::INV_TYPE_6CH == info.getType()) {
        parserRealtimeDebug.length  = AhoyLib::HmtSeries6InputAssignmentListLength;
        parserRealtimeDebug.assign  = (AhoyLib::DataAssignment*)AhoyLib::HmtSeries6InputAssignment;
        parserRealtimeDebug.pyldLen = AhoyLib::HmtSeries6InputAssignmentPayloadLength;
    }
}

bool Inverter::parseGetLossRate(const uint8_t pyld[], uint8_t len) {
    if (len == AhoyLib::LossRatePayloadLength) {
        uint16_t rxCnt = (pyld[0] << 8) + pyld[1];
        uint16_t txCnt = (pyld[2] << 8) + pyld[3];

        if (mIvRxCnt || mIvTxCnt) { // there was successful GetLossRate in the past
            radioStatistics.ivSent = mDtuTxCnt;
            if (rxCnt < mIvRxCnt) // overflow
                radioStatistics.ivLoss = radioStatistics.ivSent - (rxCnt + ((uint16_t)65535 - mIvRxCnt) + 1);
            else
                radioStatistics.ivLoss = radioStatistics.ivSent - (rxCnt - mIvRxCnt);

            if (txCnt < mIvTxCnt) // overflow
                radioStatistics.dtuSent = txCnt + ((uint16_t)65535 - mIvTxCnt) + 1;
            else
                radioStatistics.dtuSent = txCnt - mIvTxCnt;

            radioStatistics.dtuLoss = radioStatistics.dtuSent - mDtuRxCnt;

            if ((radioStatistics.ivLoss == 0) && (radioStatistics.dtuLoss == 0)) {
                Log.info(DebugPrint::Function::Inverter, "(#%d) Link OK: Inv loss: 0 of %d, DTU loss: 0 of %d",
                         this->index, radioStatistics.ivSent, radioStatistics.dtuSent);
            } else {
                Log.info(DebugPrint::Function::Inverter, "(#%d) Inv loss: %d of %d, DTU loss: %d of %d", this->index,
                         radioStatistics.ivLoss, radioStatistics.ivSent, radioStatistics.dtuLoss,
                         radioStatistics.dtuSent);
            }

            if (mAckCount) {
                Log.info(DebugPrint::Function::Inverter, "Acks: %d", mAckCount);
                mAckCount = 0;
            }
        }

        mIvRxCnt  = rxCnt;
        mIvTxCnt  = txCnt;
        mDtuRxCnt = 0; // start new interval
        mDtuTxCnt = 0; // start new interval
        return true;
    }

    return false;
}

void Inverter::addGridProfile(const uint8_t* buf, uint8_t length) {
    this->gridLen = (length > MaxGridArrayLength) ? MaxGridArrayLength : length;
    std::copy(buf, &buf[this->gridLen], this->gridProfile.data());
}

String Inverter::getGridProfile(void) {
    char buf[MaxGridArrayLength * 3];
    memset(buf, 0, sizeof(buf));
    for (uint8_t i = 0; i < this->gridLen; i++) {
        snprintf(&buf[i * 3], 4, "%02X ", this->gridProfile[i]);
    }
    buf[this->gridLen * 3] = 0;
    return String(buf);
}

bool Inverter::setGridProfileWriteRequest() {
    if (InverterStatus::Off == this->status)
        return false;

    this->writeGridRequest = true;

    return true;
}

const uint8_t* Inverter::getGridProfileWriteBuffer(uint8_t* length) const {
    *length = this->gridLen;
    return this->gridProfile.data();
}

void Inverter::setGridProfileWriteResult(GridProfileWriteResult result) { this->gridProfileWriteResult = result; }

Inverter::GridProfileWriteResult Inverter::getGridProfileWriteResult() const { return this->gridProfileWriteResult; }

void Inverter::addAlarmEntry(AlarmEntry& alarm) {
    if (alarm.start > alarm.end)
        alarm.end = 0;

    alarm.id = this->alarmCnt;
    this->alarmCnt++;

    Log.debug(DebugPrint::Function::Inverter, "Alarm #%d, code: %d, start: %d, end: %d", alarm.id, alarm.code,
              alarm.start, alarm.end);

    bool duplicateFound = false;
    uint8_t searchPos   = mAlarmNxtWrPos;

    for (uint8_t i = 0; i < MaxAlarmNum; i++) {
        AlarmEntry& previous = lastAlarm[searchPos];
        if (previous.code != 0 && previous.code == alarm.code) {
            const bool sameTime = previous.start == alarm.start;
            const uint32_t timeDifference =
                previous.start > alarm.start ? previous.start - alarm.start : alarm.start - previous.start;
            const bool sameSequence =
                alarm.seqIdx != 0 && previous.seqIdx == alarm.seqIdx && timeDifference <= 12UL * 60UL * 60UL;
            if ((sameSequence || sameTime) && ((previous.end == 0) || (previous.end == alarm.end) || sameSequence)) {
                if (sameSequence)
                    previous.start = alarm.start;
                previous.end = alarm.end;
                if (alarm.seqIdx != 0)
                    previous.seqIdx = alarm.seqIdx;
                this->alarmCnt--;
                duplicateFound = true;
                break;
            }
        }

        if (++searchPos >= MaxAlarmNum)
            searchPos = 0;
    }

    if (!duplicateFound) {
        lastAlarm[mAlarmNxtWrPos] = std::move(alarm);

        if (++mAlarmNxtWrPos >= MaxAlarmNum)
            mAlarmNxtWrPos = 0;
    }
}

void Inverter::setAlarmReadFlag() { this->alarmLastProcessedIndex = this->alarmLastReceivedIndex; }

float Inverter::getYieldTotalCorrection(uint8_t channel) {
    return this->yieldTotalCorrection[channel % this->info.numCh];
}

float Inverter::getYieldDayOffset(uint8_t channel) { return this->yieldDayOffset[channel % this->info.numCh]; }

void Inverter::updateYieldDayOffset(uint8_t channel) {
    this->yieldDayOffset[channel % this->info.numCh] += this->yieldDayLast[channel % this->info.numCh];
}

float Inverter::getYieldDayLastValue(uint8_t channel) { return this->yieldDayLast[channel % this->info.numCh]; }

void Inverter::setYieldDayLastValue(uint8_t channel, float value) {
    this->yieldDayLast[channel % this->info.numCh] = value;
}

void Inverter::setAcPower(float value) {
    bool wasProducing = this->isProducing;
    this->isProducing = (value > InactivePowerthresholdWatt);

    // setHeartbeat() runs before the realtime AC power field is parsed.
    // Re-evaluate the PowerState immediately when production changes, otherwise
    // the DataStore can keep "Producing" until the next payload/timeout.
    if (wasProducing != this->isProducing)
        checkProducing();
}

bool Inverter::readGrid {0};
