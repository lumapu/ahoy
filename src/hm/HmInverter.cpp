//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "HmInverter.hpp"
#include "../hms/CmtRadio.hpp"
#include "../utils/Scheduler.hpp"

Inverter::Inverter(const HmSerial &serial)
    : enable {false}
    , name {""}
    , info {serial}
    , stats {}
    , commEnabled {true}
    , disableNightCommunication {false}
    , channelName {"", "", "", "", "", ""}
    , alarmLastReceivedIndex {0}
    , alarmLastProcessedIndex {0}
    , heuristics {*this, (this->info.generation == Generation::HM || this->info.generation == Generation::MI)}
    , index {NoIndex}
    , status {InverterStatus::OFF}
    , onStateChange {nullptr}
    , radio {nullptr}

    , gridLen {0}

    , lastHeartbeat { 0 }
    , isProducing { false }
{
    this->yieldTotalCorrection.fill(0);
    this->channelMaxPower.fill(0);

    initRealtimeDataParser();
    reset(true);
}

void Inverter::reset(bool clearTs) {
    memset(&radioStatistics, 0, sizeof(statistics_t));

    lastAlarm.fill({0, 0, 0});
    mAlarmNxtWrPos = 0;
    alarmCnt = 0;
    alarmLastProcessedIndex = 0;

    this->yieldDayOffset.fill(0.0);
    this->yieldDayLast.fill(0.0);

    /*record_t *rec = getRecordStruct(RealTimeRunData_Debug);
    setValue(getPosByChFld(CH0, FLD_MT, rec), rec, -50.0);
    setValue(getPosByChFld(CH0, FLD_T, rec), rec, -50.0);
    rec = getRecordStruct(SystemConfigPara);
    setValue(getPosByChFld(CH0, FLD_ACT_ACTIVE_PWR_LIMIT, rec), rec, -1.0);*/

    powerLimit[0] = 0xffff;
    powerLimit[1] = AbsolutNonPersistent;

    stats.clear();

    if(clearTs) {
        uint32_t timestamp = Timer.getTimestamp();
        tsMaxAcPower = timestamp;
        tsMaxTemperature = timestamp;
    }

    this->status = InverterStatus::OFF;
}

void Inverter::tickSend(std::function<void(uint8_t cmd, bool isDevControl)> cb) {
    if(!this->radio)
        return;

    if(mDevControlRequest) {
        mDevControlRequest = false;
        if(InverterStatus::OFF != status) {
            cb(devControlCmd, true);
            devControlCmd = InitDataState;
        } else if(InverterStatus::STANDBY != status)
            Log.warn("Inverter is not avail");
    } else if (Generation::MI != info.generation) { // HM / HMS / HMT
        mGetLossInterval++;
        if(this->radio->isSupported(Generation::HM)) {
            // get live data until quality reaches maximum
            if(!heuristics.isTxAtMax()) {
                cb(RealTimeRunData_Debug, false);    // get live data
                return;
            }
        }

        if(0 == info.firmwareVersion) {
            cb(InverterDevInform_All, false);    // get firmware version
        } else if(stats.activePowerLimit.first == 0xffff) {     // firmware version has to be read first to determine the payload length
            cb(SystemConfigPara, false);         // power limit info
        } else if(InitDataState != devControlCmd) {
            cb(devControlCmd, false);            // custom command which was received by API
            devControlCmd = InitDataState;
            mGetLossInterval = 1;
            return;
        } else if((alarmLastProcessedIndex != alarmLastReceivedIndex) && (alarmLastReceivedIndex != 0)) {
            cb(AlarmData, false);                // get last alarms
        }  else if(0 == info.hardwareVersion) {
            cb(InverterDevInform_Simple, false); // get hardware version
        } else if((0 == this->gridLen) && this->readGrid) { // read grid profile
            cb(GridOnProFilePara, false);
        } else if (mGetLossInterval > GetLossRateInterval) { // get loss rate
            mGetLossInterval = 1;
            cb(RealTimeRunData_Debug, false); // get live data
            cb(GetLossRate, false);
            return;
        }

        cb(RealTimeRunData_Debug, false); // get live data
    }
    #if defined(GENERATION_MI_SUPPORT)
    else { // MI
        cb(((info.getType() == AhoyInverterInfo::Type::INV_TYPE_4CH) ? MI_REQ_4CH : MI_REQ_CH1), false);
        mGetLossInterval++;
        if (info.getType() != AhoyInverterInfo::Type::INV_TYPE_4CH)
            mIvRxCnt++;  // statistics workaround...
        if(isAvailable()) {
            if(0 == getFwVersion()) {
                mIvRxCnt +=2;
                cb(0x0f, false);    // get firmware version; for MI, this makes part of polling the device software and hardware version number
            } else {
                record_t *rec = getRecordStruct(InverterDevInform_Simple);
                if (getChannelFieldValue(CH0, FLD_PART_NUM, rec) == 0) {
                    cb(0x0f, false); // hard- and firmware version for missing HW part nr, delivered by frame 1
                    mIvRxCnt +=2;
                } else if((getChannelFieldValue(CH0, FLD_GRID_PROFILE_CODE, rec) == 0) && this->readGrid) // read grid profile
                    cb(0x10, false); // legacy GPF command
            }
        }
    }
    #endif
}

void Inverter::setOnStateChangeListener(OnStateChange onStateChange) {
    this->onStateChange = onStateChange;
}

Generation Inverter::getGeneration() {
    return this->info.generation;
}

bool Inverter::hasRadio() const {
    return this->radio != nullptr;
}

Radio* Inverter::getRadio() const {
    return this->radio;
}

void Inverter::setRadio(Radio *radio) {
    this->radio = radio;
}

Radio::Type Inverter::getRadioType() {
    return this->radio ? this->radio->getRadioType() : Radio::Type::UNKNOWN;
}

bool Inverter::isRadioType(Radio::Type type) const {
    if(!this->radio)
        return false;
    return (this->radio->getRadioType() == type);
}

const HmSerial& Inverter::getRadioId() const {
    return this->info.radioId;
}

bool Inverter::isRadioTimeout() const {
    if(!this->radio)
        return true;
    return this->radio->isTimeout();
}

void Inverter::printHeuristicsStatus() const {
    this->heuristics.printStatus(this->index);

    uint8_t powerLevel = this->powerLevel;
    if(!this->radio)
        return;
    if(this->radio->isSupported(Generation::HMS))
        powerLevel -= 10;

    Log.info("(#%d) Radio infos: t: %d, s: %d, f: %d, n: %d | p: %d", this->index, this->radioStatistics.txCnt, this->radioStatistics.rxSuccess, this->radioStatistics.rxFail, this->radioStatistics.rxFailNoAnswer, powerLevel);
}

void Inverter::sendControlPacket(uint8_t cmd, bool isRetransmit, uint16_t timeout) {
    if(ActivePowerContr == cmd)
        this->stats.activePowerLimit.second = false;

    if(this->radio)
        this->radio->sendControlPacket(this, cmd, this->powerLimit, isRetransmit, timeout);
}

void Inverter::prepareDevInformCmd(uint8_t cmd, uint32_t ts, bool isRetransmit, uint16_t timeout, uint8_t reqfld) {
    if(this->radio)
        this->radio->prepareDevInformCmd(this, cmd, ts, this->alarmLastProcessedIndex, isRetransmit, timeout, reqfld);
}

bool Inverter::hasIndex() const {
    return this->index == NoIndex;
}

uint8_t Inverter::getIndex() const {
    return this->index;
}

void Inverter::setIndex(uint8_t index) {
    this->index = index;
}

uint8_t Inverter::getPowerLevel() {
    return this->powerLevel;
}

void Inverter::setPowerLevel(uint8_t powerLevel) {
    this->powerLevel = powerLevel;
}

bool Inverter::setDevControlRequest(uint8_t cmd) {
    if(InverterStatus::OFF != this->status) {
        mDevControlRequest = true;
        devControlCmd = cmd;
        if(info.firmwareVersion >= 10112) {
            if(powerLimit[1] == AbsolutPersistent)
                powerLimit[1] = AbsolutPersistentPDL;
            else if(powerLimit[1] == RelativPersistent)
                powerLimit[1] = RelativPersistentPDL;
        }

        if(Restart == cmd)
            reset(true);
        else if(TurnOff == cmd) {
            InverterStatus last = this->status;
            this->status = InverterStatus::STANDBY;
            onStateChange(this, last, this->status);
        } else if((TurnOn == cmd) && (InverterStatus::STANDBY == this->status)) {
            this->status = InverterStatus::OFF;
            onStateChange(this, InverterStatus::STANDBY, this->status);
        }

        return true;
    }
    return false;
}

bool Inverter::setDevCommand(uint8_t cmd) {
    bool retval = (InverterStatus::OFF != this->status);
    if(retval)
        devControlCmd = cmd;
    return retval;
}

Inverter::InverterStatus& Inverter::setHeartbeat(uint32_t timestamp) {
    this->lastHeartbeat = timestamp;
    checkProducing();
    return this->status;
}

bool Inverter::checkAvailable() {
    bool avail = false;
    uint32_t timeDiff = Timer.getTimestamp() - this->lastHeartbeat;

    InverterStatus newState = this->status;

    if(this->lastHeartbeat == 0)
        return avail; // why?!

    if(timeDiff < InactiveThresholdSeconds)
        avail = true;

    if(avail) {
        if(this->status < InverterStatus::PRODUCING)
            newState = InverterStatus::STARTING;
    } else {
        if(timeDiff > StatusOffThresholdSeconds) {
            if(this->status != InverterStatus::OFF) {
                newState = InverterStatus::OFF;
                stats.activePowerLimit.first = 0xffff; // power limit will be read once inverter becomes available
                alarmLastReceivedIndex = 0;
                if(this->radio) {
                    if(this->radio->isSupported(this->info.generation))
                        heuristics.clear();
                }
            }
        } else
            newState = InverterStatus::WAS_ON;
    }

    if(newState != this->status) {
        if(nullptr != this->onStateChange)
            this->onStateChange(this, this->status, newState);
        this->status = newState;
    }

    return avail;
}

bool Inverter::checkProducing() {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:isProducing");

    if(InverterStatus::STANDBY == this->status)
        return false;

    bool avail = checkAvailable();
    InverterStatus newState = this->status; // needs to be behind "checkAvailable()"

    if(avail) {
        if(this->isProducing)
            newState = InverterStatus::PRODUCING;
        else if(InverterStatus::PRODUCING == this->status)
            newState = InverterStatus::WAS_PRODUCING;
    }

    if(newState != this->status) {
        if(nullptr != this->onStateChange)
            this->onStateChange(this, this->status, newState);
        this->status = newState;
    }

    return this->isProducing;
}

Inverter::InverterStatus Inverter::getStatus() {
    return this->status;
}

bool Inverter::isNotOff() {
    return InverterStatus::OFF != this->status;
}

const Parser& Inverter::getParser(uint8_t cmd) const {
    switch (cmd) {
        case RealTimeRunData_Debug:    return parserRealtimeDebug; // 11 = 0x0b
        case InverterDevInform_Simple: return parserSimpleInfo;    //  0 = 0x00
        case InverterDevInform_All:    return parserInfo;          //  1 = 0x01
        case SystemConfigPara:         return parserConfig;        //  5 = 0x05
        case AlarmData:                return parserAlarm;         // 17 = 0x11
        default:                       return parserEmtpy;
    }
}

void Inverter::initRealtimeDataParser() {
    if (AhoyInverterInfo::Type::INV_TYPE_1CH == info.getType()) {
        if((Generation::HM == info.generation) || (Generation::HMS == info.generation) ||  (Generation::MI == info.generation)) {
            parserRealtimeDebug.length  = Inverter1InputAssignmentListLength;
            parserRealtimeDebug.assign  = (DataAssignment*) Inverter1InputAssignment;
            parserRealtimeDebug.pyldLen = Inverter1InputAssignmentPayloadLength;
        }
    } else if (AhoyInverterInfo::Type::INV_TYPE_2CH == info.getType()) {
        if((Generation::HM == info.generation) || (Generation::MI == info.generation)) {
            parserRealtimeDebug.length  = HmSeries2InputAssignmentListLength;
            parserRealtimeDebug.assign  = (DataAssignment*) HmSeries2InputAssignment;
            parserRealtimeDebug.pyldLen = HmSeries2InputAssignmentPayloadLength;
        } else if(Generation::HMS == info.generation) {
            parserRealtimeDebug.length  = HmsSeries2InputAssignmentListLength;
            parserRealtimeDebug.assign  = (DataAssignment*) HmsSeries2InputAssignment;
            parserRealtimeDebug.pyldLen = HmsSeries2InputAssignmentPayloadLength;
        }
    } else if (AhoyInverterInfo::Type::INV_TYPE_4CH == info.getType()) {
        if((Generation::HM == info.generation) || (Generation::MI == info.generation)) {
            parserRealtimeDebug.length  = HmSeries4InputAssignmentListLength;
            parserRealtimeDebug.assign  = (DataAssignment*) HmSeries4InputAssignment;
            parserRealtimeDebug.pyldLen = HmSeries4InputAssignmentPayloadLength;
        } else if(Generation::HMS == info.generation) {
            parserRealtimeDebug.length  = HmsSeries4InputAssignmentListLength;
            parserRealtimeDebug.assign  = (DataAssignment*) HmsSeries4InputAssignment;
            parserRealtimeDebug.pyldLen = HmsSeries4InputAssignmentPayloadLength;
        } else if(Generation::HMT == info.generation){
            parserRealtimeDebug.length  = HmtSeries4InputAssignmentListLength;
            parserRealtimeDebug.assign  = (DataAssignment*) HmtSeries4InputAssignment;
            parserRealtimeDebug.pyldLen = HmtSeries4InputAssignmentPayloadLength;
        }
    } else if (AhoyInverterInfo::Type::INV_TYPE_6CH == info.getType()) {
        parserRealtimeDebug.length  = HmtSeries6InputAssignmentListLength;
        parserRealtimeDebug.assign  = (DataAssignment*) HmtSeries6InputAssignment;
        parserRealtimeDebug.pyldLen = HmtSeries6InputAssignmentPayloadLength;
    }
}

bool Inverter::parseGetLossRate(const uint8_t pyld[], uint8_t len) {
    if (len == LossRatePayloadLength) {
        uint16_t rxCnt = (pyld[0] << 8) + pyld[1];
        uint16_t txCnt = (pyld[2] << 8) + pyld[3];

        if (mIvRxCnt || mIvTxCnt) { // there was successful GetLossRate in the past
            radioStatistics.ivSent = mDtuTxCnt;
            if (rxCnt < mIvRxCnt)   // overflow
                radioStatistics.ivLoss = radioStatistics.ivSent - (rxCnt + ((uint16_t)65535 - mIvRxCnt) + 1);
            else
                radioStatistics.ivLoss = radioStatistics.ivSent - (rxCnt - mIvRxCnt);

            if (txCnt < mIvTxCnt)   // overflow
                radioStatistics.dtuSent = txCnt + ((uint16_t)65535 - mIvTxCnt) + 1;
            else
                radioStatistics.dtuSent = txCnt - mIvTxCnt;

            radioStatistics.dtuLoss = radioStatistics.dtuSent - mDtuRxCnt;

            Log.info("(#%d) Inv loss: %d of %d, DTU loss: %d", this->index, radioStatistics.ivLoss, radioStatistics.ivSent, radioStatistics.dtuLoss, radioStatistics.dtuSent);
            if(mAckCount) {
                Log.info("Acks: %d", mAckCount);
                mAckCount = 0;
            }
        }

        mIvRxCnt  = rxCnt;
        mIvTxCnt  = txCnt;
        mDtuRxCnt = 0;  // start new interval
        mDtuTxCnt = 0;  // start new interval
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
    memset(buf, 0, MaxGridArrayLength);
    for(uint8_t i = 0; i < this->gridLen; i++) {
        snprintf(&buf[i*3], 4, "%02X ", this->gridProfile[i]);
    }
    buf[this->gridLen*3] = 0;
    return String(buf);
}

void Inverter::addAlarmEntry(AlarmEntry& alarm) {
    uint8_t i = 0;

    if(alarm.start > alarm.end)
        alarm.end = 0;

    for(; i < MaxAlarmNum; i++) {
        ++mAlarmNxtWrPos;
        mAlarmNxtWrPos = mAlarmNxtWrPos % MaxAlarmNum;

        if(lastAlarm[mAlarmNxtWrPos].code == alarm.code && lastAlarm[mAlarmNxtWrPos].start == alarm.start) {
            // replace with same or update end time
            if(lastAlarm[mAlarmNxtWrPos].end == 0 || lastAlarm[mAlarmNxtWrPos].end == alarm.end) {
                break;
            }
        }
    }

    if(alarmCnt < MaxAlarmNum && alarmCnt <= mAlarmNxtWrPos)
        alarmCnt = mAlarmNxtWrPos + 1;

    lastAlarm[mAlarmNxtWrPos] = std::move(alarm);
    if(++mAlarmNxtWrPos >= MaxAlarmNum) // rolling buffer
        mAlarmNxtWrPos = 0;
}

void Inverter::setAlarmReadFlag() {
    this->alarmLastProcessedIndex = this->alarmLastReceivedIndex;
}

float Inverter::getYieldTotalCorrection(uint8_t channel) {
    return this->yieldTotalCorrection[channel % this->info.numCh];
}

float Inverter::getYieldDayOffset(uint8_t channel) {
    return this->yieldDayOffset[channel % this->info.numCh];
}

void Inverter::addYieldDayOffset(uint8_t channel, float value) {
    this->yieldDayOffset[channel % this->info.numCh] += value;
}

float Inverter::getYieldDayLastValue(uint8_t channel) {
    return this->yieldDayLast[channel % this->info.numCh];
}

void Inverter::setYieldDayLastValue(uint8_t channel, float value) {
    this->yieldDayLast[channel % this->info.numCh] = value;
}

void Inverter::setAcPower(float value) {
    this->isProducing = (value > InactivePowerthresholdWatt);
}


bool Inverter::readGrid {0};
