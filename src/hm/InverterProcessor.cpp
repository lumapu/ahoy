//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "hm/InverterProcessor.hpp"
#include "hm/common/InverterDataFields.hpp"
#include "hm/common/InverterDeviceInfo.hpp"
#include "hm/common/ParserHelper.hpp"
#include "dataManager/DataStore.hpp"

#if defined(ENABLE_UTIL_RTCMEMORY)
    #include "utils/RTCmemory.h"
#endif

namespace AhoyLib {

InverterProcessor::InverterProcessor()
    : serialDebug {false}
    , alarmFilterEnabled {false}
    , alarmFilterCodes {}
    , alarmFilterCount {0} {}

void InverterProcessor::setup(bool serialDebug, bool alarmFilterEnabled, const uint16_t* alarmFilterCodes,
                              uint8_t alarmFilterCount) {
    this->serialDebug        = serialDebug;
    this->alarmFilterEnabled = alarmFilterEnabled;
    this->alarmFilterCount   = min(alarmFilterCount, MaxAlarmFilterCodes);
    for (uint8_t i = 0; i < this->alarmFilterCount; i++)
        this->alarmFilterCodes[i] = alarmFilterCodes[i];
}

bool InverterProcessor::isAlarmFiltered(uint16_t code) const {
    if (!this->alarmFilterEnabled)
        return false;

    for (uint8_t i = 0; i < this->alarmFilterCount; i++) {
        if (this->alarmFilterCodes[i] == code)
            return true;
    }
    return false;
}

bool InverterProcessor::processPayload(Inverter* iv, const HmPacketId pid, const HmSubCmd cmd, const uint8_t* payload,
                                       const uint8_t len, const int8_t rssi, const uint32_t ts) {
    if (HmSubCmd::GridOnProFilePara == cmd) {
        iv->addGridProfile(payload, len);
        return true; // do not place info in central data class
    } else if (HmSubCmd::GetLossRate == cmd) {
        iv->parseGetLossRate(payload, len);
        return true; // do not place info in central data class
    } else if (HmSubCmd::AlarmData == cmd) {
        bool foundAlarms = false;
        AhoyAlarmParser::parseAlarmLog(payload, len, [this, iv, &foundAlarms](AhoyAlarmParser::AlarmEntry entry) {
            if (this->isAlarmFiltered(entry.code)) {
                if (this->serialDebug)
                    Log.debug(DebugPrint::Function::Inverter, "(#%d) alarm %d hidden by user filter", iv->getIndex(),
                              entry.code);
                if (entry.code == 124 && (entry.end == 0 || entry.start > entry.end))
                    iv->setStatusStandby();
                return;
            }
            iv->addAlarmEntry(entry);
            foundAlarms = true;

            if ((entry.code == 124) && (entry.end == 0)) { // inverter is in standby
                iv->setStatusStandby();
            }
        });

        iv->setAlarmReadFlag();
        if (foundAlarms) {
            Data.set(DataManagement::SubscriptionTopic(
                         static_cast<uint8_t>(DataManagement::SubscriptionTopic::Category::InverterInfo),
                         static_cast<uint8_t>(DataManagement::SubscriptionTopic::ALL), static_cast<uint8_t>(cmd),
                         iv->getIndex()),
                     1.0f);
        }
    }

    Parser parser = iv->getParser(pid, cmd);

    // HMS SysConfig can use either known payload length.
    if ((HmPacketId::StatusAndCommand == pid) && (HmSubCmd::SystemConfigPara == cmd) &&
        (AhoyLib::Generation::HMS == iv->info.generation) &&
        ((SystemConfigParaAssignmentPayloadLength == len) || (SystemConfigParaAssignmentPayloadLengthNew == len)))
        parser.pyldLen = len;
    iv->setHeartbeat(ts);
    Data.setInverterData(iv->getIndex(), InverterCategory::Status, InverterField::LastHeartbeat, 1.0f, ts,
                         DataManagement::DataPoint::Infinity);

    // A HM inverter left in the firmware bootloader after an interrupted RF
    // update answers normal application requests with this short plaintext
    // loader status. Remember it on the inverter so the firmware service can
    // recover without requiring the normal crypto/application handshake.
    if ((HmPacketId::StatusAndCommand == pid) && (4 == len) && (payload[0] == 0x0B) && (payload[1] == 0x00) &&
        (payload[2] == 0x08) && (payload[3] == 0x00)) {
        if (!iv->isFirmwareLoaderActive())
            Log.warn(DebugPrint::Function::Inverter, "(#%d) firmware loader detected (status 0B 00 08 00)",
                     iv->getIndex());
        iv->setFirmwareLoaderActive(true);
        return false;
    }

    if ((parser.pyldLen == len) || (0 == parser.pyldLen))
        iv->setFirmwareLoaderActive(false);

    if ((parser.pyldLen != len) && (0 != parser.pyldLen)) {
        if (this->serialDebug) {
            if ((HmPacketId::StatusAndCommand == pid) && (HmSubCmd::InverterDevInform_All == cmd) &&
                (14 == parser.pyldLen) && (4 == len) && (payload[0] == 0x01) && (payload[1] == 0x00) &&
                (payload[2] == 0x00) && (payload[3] == 0x01))
                Log.info(DebugPrint::Function::Inverter, "(#%d) inverter in bootloader mode", iv->getIndex());
            else
                Log.error(DebugPrint::Function::Inverter, "(#%d) plausibility check failed, expected %d bytes",
                          iv->getIndex(), parser.pyldLen);
        }

        return false;
    }

    if (HmPacketId::StatusAndCommand == pid) {
        if ((HmSubCmd::InverterDevInform_Simple == cmd) || (HmSubCmd::InverterDevInform_All == cmd)) {
            for (uint8_t i = 0; i < parser.length; i++) {
                const DataAssignment& assignment = parser.assign[i];
                uint32_t value;
                if (assignment.length == 2)
                    value = ParserHelper::assignment2Value<uint16_t>(assignment, payload);
                else
                    value = ParserHelper::assignment2Value<uint32_t>(assignment, payload);

                switch (assignment.field) {
                    case InverterField::FirmwareVersion:
                        iv->info.firmwareVersion = value;
                        break;
                    case InverterField::FirmwareBuildYear:
                        iv->info.firmwareBuild[0] = value;
                        break;
                    case InverterField::FirmwareBuildMonthDay:
                        iv->info.firmwareBuild[1] = value;
                        break;
                    case InverterField::FirmwareBuildHourMinute:
                        iv->info.firmwareBuild[2] = value;
                        break;
                    case InverterField::BootloaderVersion:
                        iv->info.bootloaderVersion = value;
                        break;
                    case InverterField::Partnumber:
                        iv->info.partNumber = value;
                        for (uint8_t i = 0; i < sizeof(inverterPowerCapacity) / sizeof(InverterPowerCapacity); i++) {
                            if (inverterPowerCapacity[i].partNumber == (value >> 8)) {
                                iv->info.powerCapacity = inverterPowerCapacity[i].capacity;
#if defined(ENABLE_UTIL_RTCMEMORY)
                                RTCmemory::instance().modify([iv](RTCstorage& data) {
                                    if (iv->getIndex() < MaxRtcStorageInverter)
                                        data.ivMaxCapacity[iv->getIndex()] = iv->info.powerCapacity;
                                });
#endif
                                break;
                            }
                        }

                        break;
                    case InverterField::HardwareVersion:
                        iv->info.hardwareVersion = value;
                        break;
                    case InverterField::GridProfileCode:
                        iv->info.gridProfileCode = value;
                        break;
                    case InverterField::GridProfileVersion:
                        iv->info.gridProfileVersion = value;
                        break;

                    default:
                        break;
                }
            }

            Data.set(DataManagement::SubscriptionTopic(
                         static_cast<uint8_t>(DataManagement::SubscriptionTopic::Category::InverterInfo),
                         static_cast<uint8_t>(DataManagement::SubscriptionTopic::ALL), static_cast<uint8_t>(cmd),
                         iv->getIndex()),
                     1.0f);

            iv->refreshFirmwareDependentParsers(); // firmware version dependent

            return true; // do not place info in central data class
        } else if (HmSubCmd::SystemConfigPara == cmd) {
            const DataAssignment& assignment = parser.assign[0];
            iv->stats.activePowerLimit.first = ParserHelper::assignment2Value<uint16_t>(assignment, payload);

            Data.set(DataManagement::SubscriptionTopic(
                         static_cast<uint8_t>(DataManagement::SubscriptionTopic::Category::InverterInfo),
                         static_cast<uint8_t>(DataManagement::SubscriptionTopic::ALL), static_cast<uint8_t>(cmd),
                         iv->getIndex()),
                     1.0f);

            Log.info(DebugPrint::Function::Inverter, "(#%d) Inverter actual power limit: %d (read back)",
                     iv->getIndex(), iv->stats.activePowerLimit.first);
        }
    } else if ((HmPacketId::GetIvRFVersion == pid) || (HmPacketId::IvRssi == pid)) {
        for (uint8_t i = 0; i < parser.length; i++) {
            const DataAssignment& assignment = parser.assign[i];
            uint32_t value                   = ParserHelper::assignment2Value<uint32_t>(assignment, payload);

            switch (assignment.field) {
                default:
                    [[fallthrough]];
                    // case InverterField::PID:
                    //     iv->info.radioPID = value;
                    //     break;

                case InverterField::RfHwVersion:
                    iv->info.radioHardwareVersion = value;
                    break;

                case InverterField::RfFwVersion:
                    iv->info.radioFirmwareVersion = value;
                    if (value >= 0x02030800)
                        iv->setChannelHoppingMode(true);
                    break;

                case InverterField::RssiIv:
                    iv->info.rssi = static_cast<int8_t>(value);
                    Log.info(DebugPrint::Function::Inverter, "(#%d) Inverter RSSI: %ddBm", iv->getIndex(),
                             iv->info.rssi);
                    break;
            }
        }
    }

    for (uint8_t i = 0; i < parser.length; i++) {
        uint16_t ttl                     = DataManagement::DataRegistry::DefaultTtlInverterData;
        uint32_t tmpTs                   = ts;
        const DataAssignment& assignment = parser.assign[i];
        float value                      = 0.0f;

        if ((HmSubCmd::RealTimeRunData_Debug == cmd) && (assignment.divisor == CommandCalc)) {
            Calculation c = static_cast<Calculation>(assignment.offset);
            std::tie(value, tmpTs, ttl) =
                runCalculation(c, iv, parser, payload, static_cast<InverterCategory>(assignment.length), tmpTs);
        } else {
            value = ParserHelper::assignment2Value<float>(assignment, payload);

            if (HmSubCmd::RealTimeRunData_Debug == cmd) {
                if ((InverterCategory::AcChannel == assignment.category) &&
                    (InverterField::Power == assignment.field)) {
                    iv->setAcPower(value); // used to check whether inverter is producing
                }

                if (InverterField::YieldTotal == assignment.field) {
                    if (iv->evtZeroRealtime)
                        continue; // do not reset yield total

                    if (value != 0) // only correct if inverterdata is available
                        value =
                            ((float)value) + iv->getYieldTotalCorrection(static_cast<uint8_t>(assignment.category) - 1);
                } else if (InverterField::YieldDay == assignment.field) {
                    uint8_t idx = static_cast<uint8_t>(assignment.category) - 1;
                    if (iv->getYieldDayLastValue(idx) > value)
                        iv->updateYieldDayOffset(idx);

                    iv->setYieldDayLastValue(idx, value);
                    value += iv->getYieldDayOffset(idx);
                } else if (InverterField::AlarmId == assignment.field) {
                    iv->alarmLastReceivedIndex = value;
                    // Log.debug(DebugPrint::Function::Inverter, "alarm ID: %d", iv->alarmLastReceivedIndex);
                    value = iv->alarmCnt;
                }
            }
        }

        Data.setInverterData(iv->getIndex(), assignment.category, assignment.field, value, tmpTs, ttl);
    }

    Data.setInverterData(iv->getIndex(), InverterCategory::Status, InverterField::Rssi, rssi, ts);
    Data.setInverterData(iv->getIndex(), InverterCategory::Status, InverterField::PayloadComplete, 1.0f, ts);

    return true;
}

std::tuple<float, uint32_t, uint16_t> InverterProcessor::runCalculation(Calculation c, Inverter* iv, Parser& parser,
                                                                        const uint8_t* payload,
                                                                        InverterCategory category, uint32_t timestamp) {
    for (const auto& e : calcFunctions) {
        if (e.type == c) {
            return (this->*e.func)(iv, parser, payload, category, timestamp);
        }
    }
    return {NAN, timestamp, DataManagement::DataRegistry::DefaultTtlInverterData};
}

std::tuple<float, uint32_t, uint16_t> InverterProcessor::calcYieldTotalAc(Inverter* iv, Parser& parser,
                                                                          const uint8_t* payload,
                                                                          InverterCategory category,
                                                                          uint32_t timestamp) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcYieldTotalAc");
    if (NULL == iv)
        return {0.0, 0, DataManagement::DataRegistry::DefaultTtlInverterData};

    float realYield  = 0;
    float correction = 0;
    for (uint8_t channel = 1; channel <= iv->info.numCh; channel++) {
        realYield +=
            ParserHelper::getValue(parser, InverterField::YieldTotal, static_cast<InverterCategory>(channel), payload);
        correction += iv->getYieldTotalCorrection(channel - 1);
    }

    return {((realYield != 0) ? realYield + correction : 0), timestamp,
            DataManagement::DataRegistry::DefaultTtlInverterData};
}

std::tuple<float, uint32_t, uint16_t> InverterProcessor::calcYieldDayAc(Inverter* iv, Parser& parser,
                                                                        const uint8_t* payload,
                                                                        InverterCategory category, uint32_t timestamp) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcYieldDayAc");
    if (NULL == iv)
        return {0.0, 0, DataManagement::DataRegistry::DefaultTtlInverterData};

    float yield = 0;
    for (uint8_t channel = 1; channel <= iv->info.numCh; channel++) {
        yield +=
            ParserHelper::getValue(parser, InverterField::YieldDay, static_cast<InverterCategory>(channel), payload);
        yield += iv->getYieldDayOffset(channel - 1);
    }
    return {yield, timestamp, DataManagement::DataRegistry::DefaultTtlInverterData};
}

std::tuple<float, uint32_t, uint16_t> InverterProcessor::calcUdcCh(Inverter* iv, Parser& parser, const uint8_t* payload,
                                                                   InverterCategory category, uint32_t timestamp) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcUdcCh");
    // arg0 = channel of source
    return {ParserHelper::getValue(parser, InverterField::Voltage, category, payload), timestamp,
            DataManagement::DataRegistry::DefaultTtlInverterData};
}

std::tuple<float, uint32_t, uint16_t> InverterProcessor::calcPowerDcSumAc(Inverter* iv, Parser& parser,
                                                                          const uint8_t* payload,
                                                                          InverterCategory category,
                                                                          uint32_t timestamp) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcPowerDcSumAc");
    if (NULL != iv) {
        float dcPower = 0;
        for (uint8_t channel = 1; channel <= iv->info.numCh; channel++) {
            dcPower +=
                ParserHelper::getValue(parser, InverterField::Power, static_cast<InverterCategory>(channel), payload);
        }
        return {dcPower, timestamp, DataManagement::DataRegistry::DefaultTtlInverterData};
    }
    return {0.0, 0, DataManagement::DataRegistry::DefaultTtlInverterData};
}

std::tuple<float, uint32_t, uint16_t> InverterProcessor::calcEffiencyAc(Inverter* iv, Parser& parser,
                                                                        const uint8_t* payload,
                                                                        InverterCategory category, uint32_t timestamp) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcEfficiencyAc");
    if (NULL != iv) {
        float acPower = ParserHelper::getValue(parser, InverterField::Power, InverterCategory::AcChannel, payload);
        auto [dcPower, ts, ttl] = calcPowerDcSumAc(iv, parser, payload, category, timestamp);
        if (dcPower > 0) {
            float eff = (acPower / dcPower * 100.0f);
            if (eff > 100.0f)
                eff = 100.0f;
            return {eff, timestamp, ttl};
        }
    }
    return {0.0, 0, DataManagement::DataRegistry::DefaultTtlInverterData};
}

std::tuple<float, uint32_t, uint16_t> InverterProcessor::calcIrradiation(Inverter* iv, Parser& parser,
                                                                         const uint8_t* payload,
                                                                         InverterCategory category,
                                                                         uint32_t timestamp) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcIrradiation");
    // arg0 = channel
    if (NULL != iv) {
        if (iv->channelMaxPower[static_cast<uint8_t>(category) - 1] > 0) {
            float value = ParserHelper::getValue(parser, InverterField::Power, category, payload) /
                          iv->channelMaxPower[static_cast<uint8_t>(category) - 1] * 100.0f;
            return {value, timestamp, DataManagement::DataRegistry::DefaultTtlInverterData};
        }
    }
    return {0.0, 0, DataManagement::DataRegistry::DefaultTtlInverterData};
}

std::tuple<float, uint32_t, uint16_t> InverterProcessor::calcMaxPowerAc(Inverter* iv, Parser& parser,
                                                                        const uint8_t* payload,
                                                                        InverterCategory category, uint32_t timestamp) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcMaxPowerAc");
    if (NULL != iv) {
        float acPower = ParserHelper::getValue(parser, InverterField::Power, InverterCategory::AcChannel, payload);
        auto result   = iv->stats.testPowerAc(acPower);
        return {result.first, result.second, DataManagement::DataPoint::Infinity};
    }
    return {0.0, 0, DataManagement::DataRegistry::DefaultTtlInverterData};
}

std::tuple<float, uint32_t, uint16_t> InverterProcessor::calcMaxPowerDc(Inverter* iv, Parser& parser,
                                                                        const uint8_t* payload,
                                                                        InverterCategory category, uint32_t timestamp) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcMaxPowerDc");
    // arg0 = channel
    if (NULL != iv) {
        float dcPower = ParserHelper::getValue(parser, InverterField::Power, category, payload);
        auto result   = iv->stats.testPowerDc(static_cast<uint8_t>(category), dcPower);
        return {result.first, result.second, DataManagement::DataPoint::Infinity};
    }
    return {0.0, 0, DataManagement::DataRegistry::DefaultTtlInverterData};
}

std::tuple<float, uint32_t, uint16_t> InverterProcessor::calcMaxTemperature(Inverter* iv, Parser& parser,
                                                                            const uint8_t* payload,
                                                                            InverterCategory category,
                                                                            uint32_t timestamp) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcMaxTemperature");
    // arg0 = channel
    if (NULL != iv) {
        float temp  = ParserHelper::getValue(parser, InverterField::Temperature, InverterCategory::Status, payload);
        auto result = iv->stats.testTemperature(temp);
        return {result.first, result.second, DataManagement::DataPoint::Infinity};
    }
    return {0.0, 0, DataManagement::DataRegistry::DefaultTtlInverterData};
}

std::tuple<float, uint32_t, uint16_t> InverterProcessor::calcVoltageAc(Inverter* iv, AhoyLib::Parser& parser,
                                                                       const uint8_t* payload,
                                                                       AhoyLib::InverterCategory category,
                                                                       uint32_t timestamp) {
    if (NULL != iv) {
        float voltage = ParserHelper::getValue(parser, InverterField::Voltage_1N, InverterCategory::AcChannel, payload);
        voltage += ParserHelper::getValue(parser, InverterField::Voltage_2N, InverterCategory::AcChannel, payload);
        voltage += ParserHelper::getValue(parser, InverterField::Voltage_3N, InverterCategory::AcChannel, payload);
        return {voltage / 3.0f, timestamp, DataManagement::DataRegistry::DefaultTtlInverterData};
    }
    return {0.0, 0, DataManagement::DataRegistry::DefaultTtlInverterData};
}

std::tuple<float, uint32_t, uint16_t> InverterProcessor::calcCurrentAc(Inverter* iv, AhoyLib::Parser& parser,
                                                                       const uint8_t* payload,
                                                                       AhoyLib::InverterCategory category,
                                                                       uint32_t timestamp) {
    if (NULL != iv) {
        float current = ParserHelper::getValue(parser, InverterField::Current_1, InverterCategory::AcChannel, payload);
        current += ParserHelper::getValue(parser, InverterField::Current_2, InverterCategory::AcChannel, payload);
        current += ParserHelper::getValue(parser, InverterField::Current_3, InverterCategory::AcChannel, payload);
        return {current / 3.0f, timestamp, DataManagement::DataRegistry::DefaultTtlInverterData};
    }
    return {0.0, 0, DataManagement::DataRegistry::DefaultTtlInverterData};
}

} // namespace AhoyLib
