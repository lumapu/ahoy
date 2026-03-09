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
    , radioId { .b = {0x01, this->info.serial.b[3], this->info.serial.b[2], this->info.serial.b[1], this->info.serial.b[0]}}
    , commEnabled {true}
    , disableNightCommunication {false}
    , restartAtMidnight {false}
    , hasChannelHopping {false}
    , channelName {"", "", "", "", "", ""}
    , alarmMesIndex {0}
    , heuristics {*this, (this->info.generation == Generation::HM || this->info.generation == Generation::MI)}
    , index {NoIndex}
    , status {InverterStatus::OFF}
    , onStateChange {nullptr}
    , radio {nullptr}

    , mOffYD {nullptr}
    , mLastYD {nullptr}

    , gridLen {0}
{
    yieldCorrection.fill(0);
    channelMaxPower.fill(0);

    this->mOffYD = new float[this->info.numCh];
    this->mLastYD = new float[this->info.numCh];

    initAssignment(&recordMeas, RealTimeRunData_Debug);
    initAssignment(&recordInfo, InverterDevInform_All);
    initAssignment(&recordHwInfo, InverterDevInform_Simple);
    initAssignment(&recordConfig, SystemConfigPara);
    initAssignment(&recordAlarm, AlarmData);
    toRadioId();
    reset(true);
}

Inverter::~Inverter() {
    delete[] this->mOffYD;
    delete[] this->mLastYD;
}

void Inverter::reset(bool clearTs) {
    memset(&radioStatistics, 0, sizeof(statistics_t));

    lastAlarm.fill({0, 0, 0});
    mAlarmNxtWrPos = 0;
    alarmCnt = 0;
    alarmLastId = 0;

    for(uint8_t i = 0; i < this->info.numCh; i++) {
        mOffYD[i] = 0;
        mLastYD[i] = 0;
    }
    record_t *rec = getRecordStruct(RealTimeRunData_Debug);
    setValue(getPosByChFld(CH0, FLD_MT, rec), rec, -50.0);
    setValue(getPosByChFld(CH0, FLD_T, rec), rec, -50.0);
    rec = getRecordStruct(SystemConfigPara);
    setValue(getPosByChFld(CH0, FLD_ACT_ACTIVE_PWR_LIMIT, rec), rec, -1.0);

    powerLimit[0] = 0xffff;
    powerLimit[1] = AbsolutNonPersistent;
    actPowerLimit = 0xffff;
    powerLimitAck = false;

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
    } else if (AhoyLib::Generation::MI != info.generation) { // HM / HMS / HMT
        mGetLossInterval++;
        if(this->radio->isSupported(AhoyLib::Generation::HM)) {
            // get live data until quality reaches maximum
            if(!heuristics.isTxAtMax()) {
                cb(RealTimeRunData_Debug, false);    // get live data
                return;
            }
        }

        if(0 == getFwVersion()) {
            cb(InverterDevInform_All, false);    // get firmware version
        } else if(actPowerLimit == 0xffff) {     // firmware version has to be read first to determine the payload length
            cb(SystemConfigPara, false);         // power limit info
        } else if(InitDataState != devControlCmd) {
            cb(devControlCmd, false);            // custom command which was received by API
            devControlCmd = InitDataState;
            mGetLossInterval = 1;
            return;
        } else if((alarmLastId != alarmMesIndex) && (alarmMesIndex != 0)) {
            cb(AlarmData, false);                // get last alarms
        }  else if(0 == getHwVersion()) {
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

AhoyLib::Generation Inverter::getGeneration() {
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

const AhoyLib::HmSerial& Inverter::getRadioId() const {
    return this->radioId;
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
        this->powerLimitAck = false;

    if(this->radio)
        this->radio->sendControlPacket(this, cmd, this->powerLimit, isRetransmit, timeout);
}

void Inverter::prepareDevInformCmd(uint8_t cmd, uint32_t ts, bool isRetransmit, uint16_t timeout, uint8_t reqfld) {
    if(this->radio)
        this->radio->prepareDevInformCmd(this, cmd, ts, this->alarmLastId, isRetransmit, timeout, reqfld);
}

void Inverter::setChannelHoppingMode(bool enable) {
    this->hasChannelHopping = enable;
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

uint8_t Inverter::getPosByChFld(uint8_t channel, uint8_t fieldId, record_t *rec) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:getPosByChFld");
    if(nullptr == rec)
        return 0xff;

    uint8_t pos = 0;
    for(; pos < rec->length; pos++) {
        if((rec->assign[pos].ch == channel) && (rec->assign[pos].fieldId == fieldId))
            break;
    }
    return (pos >= rec->length) ? 0xff : pos;
}

byteAssign_t* Inverter::getByteAssign(uint8_t pos, record_t *rec) {
    return &rec->assign[pos];
}

const char* Inverter::getFieldName(uint8_t pos, record_t *rec) {
    if(NULL != rec)
        return fields[rec->assign[pos].fieldId];
    return notAvail;
}

const char* Inverter::getUnit(uint8_t pos, record_t *rec) {
    if(NULL != rec)
        return units[rec->assign[pos].unitId];
    return notAvail;
}

uint8_t Inverter::getChannel(uint8_t pos, record_t *rec) {
    if(NULL != rec)
        return rec->assign[pos].ch;
    return 0;
}

bool Inverter::setDevControlRequest(uint8_t cmd) {
    if(InverterStatus::OFF != this->status) {
        mDevControlRequest = true;
        devControlCmd = cmd;
        if(getFwVersion() >= 10112) {
            if(powerLimit[1] == AbsolutPersistent)
                powerLimit[1] = AbsolutPersistentPDL;
            else if(powerLimit[1] == RelativPersistent)
                powerLimit[1] = RelativPersistentPDL;
        }
        assert(App);
        App->triggerTickSend(this->index);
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

void Inverter::addValue(uint8_t pos, const uint8_t buf[], record_t *rec) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:addValue");

    if(NULL != rec) {
        uint8_t  ptr = rec->assign[pos].start;
        uint8_t  end = ptr + rec->assign[pos].num;
        uint16_t div = rec->assign[pos].div;

        if(CMD_CALC != div) {
            uint32_t val = 0;
            do {
                val <<= 8;
                val |= buf[ptr];
            } while(++ptr != end);

            if ((FLD_T == rec->assign[pos].fieldId) || (FLD_Q == rec->assign[pos].fieldId) || (FLD_PF == rec->assign[pos].fieldId)) {
                // temperature, Qvar, and power factor are a signed values
                rec->record[pos] = ((float)((int16_t)val)) / (float)(div);
            } else if (FLD_YT == rec->assign[pos].fieldId) {
                rec->record[pos] = ((float)(val) / (float)(div)) + ((float)this->yieldCorrection[rec->assign[pos].ch-1]);
            } else if (FLD_YD == rec->assign[pos].fieldId) {
                float actYD = (float)(val) / (float)(div);
                uint8_t idx = rec->assign[pos].ch - 1;
                if (mLastYD[idx] > actYD)
                    mOffYD[idx] += mLastYD[idx];
                mLastYD[idx] = actYD;
                rec->record[pos] = mOffYD[idx] + actYD;
            } else {
                if ((float)(div) > 1)
                    rec->record[pos] = (float)(val) / (float)(div);
                else
                    rec->record[pos] = (float)(val);
            }
        }

        if(rec == &recordMeas) {
            Log.verbose(DebugPrint::Function::Inverter, "add real time");
            // get last alarm message index and save it in the inverter object
            if (getPosByChFld(0, FLD_EVT, rec) == pos) {
                if (alarmMesIndex < rec->record[pos]) {
                    alarmMesIndex = rec->record[pos];
                    Log.info("alarm ID incremented to %d", alarmMesIndex);
                }
            }
        } else {
            if (rec->assign == InfoAssignment) {
                Log.debug(DebugPrint::Function::Inverter, "add info");
                // eg. fw version ...
                if(getFwVersion() >= 20000) // new inverters require a different payload length
                    getRecordStruct(SystemConfigPara)->pyldLen = HMSYSTEM_NEW_PAYLOAD_LEN;
            } else if (rec->assign == SimpleInfoAssignment) {
                Log.debug(DebugPrint::Function::Inverter, "add simple info");
                // eg. hw version ...
            } else if (rec->assign == SystemConfigParaAssignment) {
                Log.debug(DebugPrint::Function::Inverter, "add config");
                if (getPosByChFld(0, FLD_ACT_ACTIVE_PWR_LIMIT, rec) == pos) {
                    actPowerLimit = rec->record[pos];
                    Log.info("(#%d) Inverter actual power limit: %d (read back)", this->index, actPowerLimit);
                }
            } else if (rec->assign == AlarmDataAssignment) {
                Log.debug(DebugPrint::Function::Inverter, "add alarm");
            } else
                Log.warn("add with unknown assignment");
        }
    } else
        Log.error("(#%d) addValue: assignment not found", this->index);

    // update status state-machine
    checkProducing();
}

bool Inverter::setValue(uint8_t pos, record_t *rec, float val) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:setValue");
    if(nullptr == rec)
        return false;
    if(pos > rec->length)
        return false;
    rec->record[pos] = val;
    return true;
}

float Inverter::getChannelFieldValue(uint8_t channel, uint8_t fieldId, record_t *rec) {
    if(NULL != rec) {
        uint8_t pos = 0;
        for(; pos < rec->length; pos++) {
            if((rec->assign[pos].ch == channel) && (rec->assign[pos].fieldId == fieldId))
                break;
        }

        if(pos >= rec->length)
            return 0;

        return rec->record[pos];
    } else
        return 0;
}

uint32_t Inverter::getChannelFieldValueInt(uint8_t channel, uint8_t fieldId, record_t *rec) {
    return (uint32_t) getChannelFieldValue(channel, fieldId, rec);
}

float Inverter::getValue(uint8_t pos, record_t *rec) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:getValue");
    if(NULL == rec)
        return 0;
    if(pos > rec->length)
        return 0;
    return rec->record[pos];
}

void Inverter::doCalculations() {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:doCalculations");
    record_t *rec = getRecordStruct(RealTimeRunData_Debug);
    for(uint8_t i = 0; i < rec->length; i++) {
        if(CMD_CALC == rec->assign[i].div) {
            rec->record[i] = calcFunctions[rec->assign[i].start].func(this, rec->assign[i].num);
        }
        yield();
    }
}

bool Inverter::checkAvailable() {
    bool avail = false;
    uint32_t timeDiff = Timer.getTimestamp() - recordMeas.ts;

    InverterStatus newState = this->status;

    if(recordMeas.ts == 0)
        return avail;

    if(timeDiff < InactiveThresholdSeconds)
        avail = true;

    if(avail) {
        if(this->status < InverterStatus::PRODUCING)
            newState = InverterStatus::STARTING;
    } else {
        if(timeDiff > StatusOffThresholdSeconds) {
            if(this->status != InverterStatus::OFF) {
                newState = InverterStatus::OFF;
                actPowerLimit = 0xffff; // power limit will be read once inverter becomes available
                alarmMesIndex = 0;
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
    bool producing = false;

    if(InverterStatus::STANDBY == this->status)
        return producing;

    bool avail = checkAvailable();
    InverterStatus newState = this->status; // needs to be behind "checkAvailable()"

    if(avail) {
        producing = (getChannelFieldValue(CH0, FLD_PAC, &recordMeas) > InactivePowerthresholdWatt);

        if(producing)
            newState = InverterStatus::PRODUCING;
        else if(InverterStatus::PRODUCING == this->status)
            newState = InverterStatus::WAS_PRODUCING;
    }

    if(newState != this->status) {
        if(nullptr != this->onStateChange)
            this->onStateChange(this, this->status, newState);
        this->status = newState;
    }

    return producing;
}

Inverter::InverterStatus Inverter::getStatus() {
    return this->status;
}

bool Inverter::isNotOff() {
    return InverterStatus::OFF != this->status;
}

uint16_t Inverter::getFwVersion() {
    record_t *rec = getRecordStruct(InverterDevInform_All);
    return getChannelFieldValue(CH0, FLD_FW_VERSION, rec);
}

uint16_t Inverter::getHwVersion() {
    record_t *rec = getRecordStruct(InverterDevInform_Simple);
    return getChannelFieldValue(CH0, FLD_HW_VERSION, rec);
}

uint16_t Inverter::getMaxPower() {
    record_t *rec = getRecordStruct(InverterDevInform_Simple);
    if(0 == getChannelFieldValue(CH0, FLD_HW_VERSION, rec))
        return 0;

    for(uint8_t i = 0; i < sizeof(devInfo) / sizeof(devInfo_t); i++) {
        if(devInfo[i].hwPart == (getChannelFieldValueInt(CH0, FLD_PART_NUM, rec) >> 8))
            return devInfo[i].maxPower;
    }
    return 0;
}

uint32_t Inverter::getLastTs(record_t *rec) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:getLastTs");
    return rec->ts;
}

record_t* Inverter::getRecordStruct(uint8_t cmd) {
    switch (cmd) {
        case RealTimeRunData_Debug:    return &recordMeas;   // 11 = 0x0b
        case InverterDevInform_Simple: return &recordHwInfo; //  0 = 0x00
        case InverterDevInform_All:    return &recordInfo;   //  1 = 0x01
        case SystemConfigPara:         return &recordConfig; //  5 = 0x05
        case AlarmData:                return &recordAlarm;  // 17 = 0x11
        default:                       break;
    }
    return NULL;
}

void Inverter::initAssignment(record_t *rec, uint8_t cmd) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:initAssignment");
    rec->ts     = 0;
    rec->length = 0;
    switch (cmd) {
        case RealTimeRunData_Debug:
            if (AhoyInverterInfo::Type::INV_TYPE_1CH == info.getType()) {
                if((AhoyLib::Generation::HM == info.generation) || (AhoyLib::Generation::MI == info.generation)) {
                    rec->length  = (uint8_t)(HM1CH_LIST_LEN);
                    rec->assign  = reinterpret_cast<byteAssign_t*>(const_cast<byteAssign_t*>(hm1chAssignment));
                    rec->pyldLen = HM1CH_PAYLOAD_LEN;
                } else if(AhoyLib::Generation::HMS == info.generation) {
                    rec->length  = (uint8_t)(HMS1CH_LIST_LEN);
                    rec->assign  = reinterpret_cast<byteAssign_t*>(const_cast<byteAssign_t*>(hms1chAssignment));
                    rec->pyldLen = HMS1CH_PAYLOAD_LEN;
                }
            }
            else if (AhoyInverterInfo::Type::INV_TYPE_2CH == info.getType()) {
                if((AhoyLib::Generation::HM == info.generation) || (AhoyLib::Generation::MI == info.generation)) {
                    rec->length  = (uint8_t)(HM2CH_LIST_LEN);
                    rec->assign  = reinterpret_cast<byteAssign_t*>(const_cast<byteAssign_t*>(hm2chAssignment));
                    rec->pyldLen = HM2CH_PAYLOAD_LEN;
                } else if(AhoyLib::Generation::HMS == info.generation) {
                    rec->length  = (uint8_t)(HMS2CH_LIST_LEN);
                    rec->assign  = reinterpret_cast<byteAssign_t*>(const_cast<byteAssign_t*>(hms2chAssignment));
                    rec->pyldLen = HMS2CH_PAYLOAD_LEN;
                }
            }
            else if (AhoyInverterInfo::Type::INV_TYPE_4CH == info.getType()) {
                if((AhoyLib::Generation::HM == info.generation) || (AhoyLib::Generation::MI == info.generation)) {
                    rec->length  = (uint8_t)(HM4CH_LIST_LEN);
                    rec->assign  = reinterpret_cast<byteAssign_t*>(const_cast<byteAssign_t*>(hm4chAssignment));
                    rec->pyldLen = HM4CH_PAYLOAD_LEN;
                } else if(AhoyLib::Generation::HMS == info.generation) {
                    rec->length  = (uint8_t)(HMS4CH_LIST_LEN);
                    rec->assign  = reinterpret_cast<byteAssign_t*>(const_cast<byteAssign_t*>(hms4chAssignment));
                    rec->pyldLen = HMS4CH_PAYLOAD_LEN;
                } else if(AhoyLib::Generation::HMT == info.generation){
                    rec->length  = (uint8_t)(HMT4CH_LIST_LEN);
                    rec->assign  = reinterpret_cast<byteAssign_t*>(const_cast<byteAssign_t*>(hmt4chAssignment));
                    rec->pyldLen = HMT4CH_PAYLOAD_LEN;
                }
            }
            else if (AhoyInverterInfo::Type::INV_TYPE_6CH == info.getType()) {
                rec->length  = (uint8_t)(HMT6CH_LIST_LEN);
                rec->assign  = reinterpret_cast<byteAssign_t*>(const_cast<byteAssign_t*>(hmt6chAssignment));
                rec->pyldLen = HMT6CH_PAYLOAD_LEN;
            }
            else {
                rec->length  = 0;
                rec->assign  = NULL;
                rec->pyldLen = 0;
            }
            break;
        case InverterDevInform_All:
            rec->length  = (uint8_t)(HMINFO_LIST_LEN);
            rec->assign  = reinterpret_cast<byteAssign_t*>(const_cast<byteAssign_t*>(InfoAssignment));
            rec->pyldLen = HMINFO_PAYLOAD_LEN;
            break;
        case InverterDevInform_Simple:
            rec->length  = (uint8_t)(HMSIMPLE_INFO_LIST_LEN);
            rec->assign  = reinterpret_cast<byteAssign_t*>(const_cast<byteAssign_t*>(SimpleInfoAssignment));
            rec->pyldLen = HMSIMPLE_INFO_PAYLOAD_LEN;
            break;
        case SystemConfigPara:
            rec->length  = (uint8_t)(HMSYSTEM_LIST_LEN);
            rec->assign  = reinterpret_cast<byteAssign_t*>(const_cast<byteAssign_t*>(SystemConfigParaAssignment));
            rec->pyldLen = HMSYSTEM_PAYLOAD_LEN;
            break;
        case AlarmData:
            rec->length  = (uint8_t)(HMALARMDATA_LIST_LEN);
            rec->assign  = reinterpret_cast<byteAssign_t*>(const_cast<byteAssign_t*>(AlarmDataAssignment));
            rec->pyldLen = HMALARMDATA_PAYLOAD_LEN;
            break;
        default:
            Log.info("initAssignment: Parser not implemented");
            break;
    }

    if(0 != rec->length) {
        if(nullptr != rec->record)
            delete[] rec->record;

        rec->record = new float[rec->length];
        memset(rec->record, 0, sizeof(float) * rec->length);
    }
}

bool Inverter::parseGetLossRate(const uint8_t pyld[], uint8_t len) {
    if (len == HMGETLOSSRATE_PAYLOAD_LEN) {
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

void Inverter::addGridProfile(uint8_t buf[], uint8_t length) {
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
    this->alarmLastId = this->alarmMesIndex;
}

void Inverter::toRadioId(void) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:toRadioId");
    radioId.u64  = 0ULL;
    radioId.b[4] = this->info.serial.b[0];
    radioId.b[3] = this->info.serial.b[1];
    radioId.b[2] = this->info.serial.b[2];
    radioId.b[1] = this->info.serial.b[3];
    radioId.b[0] = 0x01;
}










bool Inverter::readGrid {0};
IApp* Inverter::App {nullptr};


/**
 * To calculate values which are not transmitted by the unit there is a generic
 * list of functions which can be linked to the assignment.
 * The special command 0xff (CMDFF) must be used.
 */

float calcYieldTotalCh0(Inverter *iv, uint8_t arg0) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcYieldTotalCh0");
    if(NULL != iv) {
        record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
        float yield = 0;
        for(uint8_t i = 1; i <= iv->info.numCh; i++) {
            yield += iv->getChannelFieldValue(i, FLD_YT, rec);
        }
        return yield;
    }
    return 0.0;
}

float calcYieldDayCh0(Inverter *iv, uint8_t arg0) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcYieldDayCh0");
    if(NULL != iv) {
        record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
        float yield = 0;
        for(uint8_t i = 1; i <= iv->info.numCh; i++) {
            yield += iv->getChannelFieldValue(i, FLD_YD, rec);
        }
        return yield;
    }
    return 0.0;
}

float calcUdcCh(Inverter *iv, uint8_t arg0) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcUdcCh");
    // arg0 = channel of source
    record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
    for(uint8_t i = 0; i < rec->length; i++) {
        if((FLD_UDC == rec->assign[i].fieldId) && (arg0 == rec->assign[i].ch)) {
            return iv->getValue(i, rec);
        }
    }

    return 0.0;
}

float calcPowerDcCh0(Inverter *iv, uint8_t arg0) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcPowerDcCh0");
    if(NULL != iv) {
        record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
        float dcPower = 0;
        for(uint8_t i = 1; i <= iv->info.numCh; i++) {
            dcPower += iv->getChannelFieldValue(i, FLD_PDC, rec);
        }
        return dcPower;
    }
    return 0.0;
}

float calcEffiencyCh0(Inverter *iv, uint8_t arg0) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcEfficiencyCh0");
    if(NULL != iv) {
        record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
        float acPower = iv->getChannelFieldValue(CH0, FLD_PAC, rec);
        float dcPower = 0;
        for(uint8_t i = 1; i <= iv->info.numCh; i++) {
            dcPower += iv->getChannelFieldValue(i, FLD_PDC, rec);
        }
        if(dcPower > 0)
            return acPower / dcPower * 100.0f;
    }
    return 0.0;
}

float calcIrradiation(Inverter *iv, uint8_t arg0) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcIrradiation");
    // arg0 = channel
    if(NULL != iv) {
        record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
        if(iv->channelMaxPower[arg0-1] > 0)
            return iv->getChannelFieldValue(arg0, FLD_PDC, rec) / iv->channelMaxPower[arg0-1] * 100.0f;
    }
    return 0.0;
}

float calcMaxPowerAcCh0(Inverter *iv, uint8_t arg0) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcMaxPowerAcCh0");
    float acMaxPower = 0.0;
    if(NULL != iv) {
        record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
        float acPower = iv->getChannelFieldValue(arg0, FLD_PAC, rec);

        for(uint8_t i = 0; i < rec->length; i++) {
            if((FLD_MP == rec->assign[i].fieldId) && (0 == rec->assign[i].ch)) {
                acMaxPower = iv->getValue(i, rec);
            }
        }
        if(acPower > acMaxPower) {
            iv->tsMaxAcPower = Timer.getTimestamp();
            return acPower;
        }
    }
    return acMaxPower;
}

float calcMaxPowerDc(Inverter *iv, uint8_t arg0) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcMaxPowerDc");
    // arg0 = channel
    float dcMaxPower = 0.0;
    if(NULL != iv) {
        record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
        float dcPower = iv->getChannelFieldValue(arg0, FLD_PDC, rec);

        for(uint8_t i = 0; i < rec->length; i++) {
            if((FLD_MP == rec->assign[i].fieldId) && (arg0 == rec->assign[i].ch)) {
                dcMaxPower = iv->getValue(i, rec);
            }
        }
        if(dcPower > dcMaxPower)
            return dcPower;
    }
    return dcMaxPower;
}

float calcMaxTemperature(Inverter *iv, uint8_t arg0) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcMaxTemperature");
    // arg0 = channel
    if(NULL != iv) {
        record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
        float temp = iv->getChannelFieldValue(arg0, FLD_T, rec);
        float maxTemp = iv->getChannelFieldValue(arg0, FLD_MT, rec);

        if(temp > maxTemp) {
            iv->tsMaxTemperature = Timer.getTimestamp();
            return temp;
        }
        return maxTemp;
    }
    return 0;
}