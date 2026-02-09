//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "InverterProcessor.hpp"
#include "InverterDataFields.hpp"
#include "../dataManager/DataStore.hpp"
#include "ParserHelper.hpp"

InverterProcessor::InverterProcessor()
    : serialDebug { false }
    , showAlarm223 { true }
{ }

void InverterProcessor::setup(bool serialDebug, bool showAlarm223) {
    this->serialDebug = serialDebug;
    this->showAlarm223 = showAlarm223;
}

void InverterProcessor::setAlarmListener(Listener cb) {
    this->cbAlarm = cb;
}

bool InverterProcessor::processPayload(Inverter* iv, const uint8_t cmd, const uint8_t* payload, const uint8_t len, const int8_t rssi, const uint32_t ts) {
    if(GridOnProFilePara == cmd) {
        iv->addGridProfile(payload, len);
        return true; // do not place info in central data class
    } else if(GetLossRate == cmd) {
        iv->parseGetLossRate(payload, len);
        return true; // do not place info in central data class
    } else if(AlarmData == cmd) {
        bool foundAlarms = false;
        AhoyAlarmParser::parseAlarmLog(payload, len, [this, iv, &foundAlarms](AhoyAlarmParser::AlarmEntry entry) {
            if((!this->showAlarm223) && (entry.code == 223))
                return;
            iv->addAlarmEntry(entry);
            foundAlarms = true;
        });

        iv->setAlarmReadFlag();
        if (foundAlarms) {
            if (nullptr != this->cbAlarm)
                (this->cbAlarm)(iv);
        }
    }

    Parser parser = iv->getParser(cmd);

    if((parser.pyldLen != len) && (0 != parser.pyldLen)) {
        if(this->serialDebug) {
            Log.error("(#%d) plausibility check failed, expected %d bytes", iv->getIndex(), parser.pyldLen);
        }

        return false;
    }

    if((InverterDevInform_Simple == cmd) || (InverterDevInform_All == cmd)) {
        for (uint8_t i = 0; i < parser.length; i++) {
            const DataAssignment& assignment = parser.assign[i];
            uint32_t value;
            if(assignment.length > 2)
                value = ParserHelper::assignment2Value<uint16_t>(assignment, payload);
            else
                value = ParserHelper::assignment2Value<uint32_t>(assignment, payload);

            switch(assignment.field) {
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

                default: break;
            }
        }

        return true; // do not place info in central data class
    } else if(SystemConfigPara == cmd) {
        const DataAssignment& assignment = parser.assign[0];
        iv->stats.activePowerLimit.first = ParserHelper::assignment2Value<uint16_t>(assignment, payload);
        Log.info("(#%d) Inverter actual power limit: %d (read back)", iv->getIndex(), iv->stats.activePowerLimit.first);
    }

    iv->lastHeartbeat = ts;

    for (uint8_t i = 0; i < parser.length; i++) {
        const DataAssignment& assignment = parser.assign[i];
        float value = ParserHelper::assignment2Value<float>(assignment, payload);

        if(RealTimeRunData_Debug == cmd) {
            if(InverterField::PowerAc == assignment.field) {
                iv->setAcPower(value); // used to check whether inverter is producing
            }
        } else if (InverterField::YieldTotal == assignment.field) {
            value = ((float)(value) / (float)(assignment.divisor)) + iv->getYieldTotalCorrection(static_cast<uint8_t>(assignment.category) - 1);
        } else if (InverterField::YieldDay == assignment.field) {
            float currentYieldDay = (float)(value) / (float)(assignment.divisor);
            uint8_t idx = static_cast<uint8_t>(assignment.category) - 1;
            if (iv->getYieldDayLastValue(idx) > currentYieldDay)
                iv->addYieldDayOffset(idx, iv->getYieldDayLastValue(idx));
            iv->setYieldDayLastValue(idx, currentYieldDay);
            value = iv->getYieldDayLastValue(idx) + currentYieldDay;
        } else if(assignment.divisor == CommandCalc) {
            Calculation c = static_cast<Calculation>(assignment.offset);
            runCalculation(c, iv, parser, payload, static_cast<InverterCategory>(assignment.offset));
        }

        Data.setInverterData(iv->getIndex(), assignment.category, assignment.field, value);
    }

    #warning still needed?
    iv->setRssi(rssi);

    Data.setInverterData(iv->getIndex(), InverterCategory::Status, InverterField::Rssi, rssi);
    Data.setInverterData(iv->getIndex(), InverterCategory::Status, InverterField::PayloadComplete, 1.0f);

    return true;
}

float InverterProcessor::runCalculation(Calculation c, Inverter* iv, Parser& parser, const uint8_t* payload, InverterCategory category) {
    for (const auto& e : calcFunctions) {
        if (e.type == c) {
            return (this->*e.func)(iv, parser, payload, category);
        }
    }
    return NAN;
}

float InverterProcessor::calcYieldTotalCh0(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcYieldTotalCh0");
    if(NULL != iv) {
        float yield = 0;
        for(uint8_t channel = 1; channel <= iv->info.numCh; channel++) {
            yield += ParserHelper::getValue(parser, InverterField::YieldTotal, static_cast<InverterCategory>(channel), payload);
        }
        return yield;
    }
    return 0.0;
}

float InverterProcessor::calcYieldDayCh0(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcYieldDayCh0");
    if(NULL != iv) {
        float yield = 0;
        for(uint8_t channel = 1; channel <= iv->info.numCh; channel++) {
            yield += ParserHelper::getValue(parser, InverterField::YieldDay, static_cast<InverterCategory>(channel), payload);
        }
        return yield;
    }
    return 0.0;
}

float InverterProcessor::calcUdcCh(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcUdcCh");
    // arg0 = channel of source
    return ParserHelper::getValue(parser, InverterField::VoltageDc, category, payload);
}

float InverterProcessor::calcPowerDcCh0(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcPowerDcCh0");
    if(NULL != iv) {
        float dcPower = 0;
        for(uint8_t channel = 1; channel <= iv->info.numCh; channel++) {
            dcPower += ParserHelper::getValue(parser, InverterField::PowerDc, static_cast<InverterCategory>(channel), payload);
        }
        return dcPower;
    }
    return 0.0;
}

float InverterProcessor::calcEffiencyCh0(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcEfficiencyCh0");
    if(NULL != iv) {
        float acPower = ParserHelper::getValue(parser, InverterField::PowerAc, InverterCategory::AcChannel, payload);
        float dcPower = calcPowerDcCh0(iv, parser, payload, category);
        if(dcPower > 0)
            return acPower / dcPower * 100.0f;
    }
    return 0.0;
}

float InverterProcessor::calcIrradiation(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcIrradiation");
    // arg0 = channel
    if(NULL != iv) {
        if(iv->channelMaxPower[static_cast<uint8_t>(category) - 1] > 0)
            return ParserHelper::getValue(parser, InverterField::PowerDc, category, payload) / iv->channelMaxPower[static_cast<uint8_t>(category) - 1] * 100.0f;
    }
    return 0.0;
}

float InverterProcessor::calcMaxPowerAcCh0(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcMaxPowerAcCh0");
    if(NULL != iv) {
        float acPower = ParserHelper::getValue(parser, InverterField::PowerAc, InverterCategory::AcChannel, payload);
        return iv->stats.testPowerAc(acPower).second;
    }
    return 0;
}

float InverterProcessor::calcMaxPowerDc(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcMaxPowerDc");
    // arg0 = channel
    if(NULL != iv) {
        float dcPower = ParserHelper::getValue(parser, InverterField::PowerDc, category, payload);
        return iv->stats.testPowerDc(static_cast<uint8_t>(category), dcPower).second;
    }
    return 0;
}

float InverterProcessor::calcMaxTemperature(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category) {
    Log.verbose(DebugPrint::Function::Inverter, "hmInverter.h:calcMaxTemperature");
    // arg0 = channel
    if(NULL != iv) {
        float temp = ParserHelper::getValue(parser, InverterField::Temperature, InverterCategory::Status, payload);
        return iv->stats.testTemperature(temp).second;
    }
    return 0;
}