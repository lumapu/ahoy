//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __AHOY_INVERTER_DATA_FIELDS_HPP__
#define __AHOY_INVERTER_DATA_FIELDS_HPP__

#pragma once

#include <cstdint>
#include <strings.h>
#include <cstring>
namespace AhoyLib
{

enum class InverterField : uint8_t {
    Voltage = 0,
    Current,
    Power,
    YieldDay,
    YieldTotal,
    Voltage_1N,
    Voltage_2N,
    Voltage_3N,
    Voltage_12,
    Voltage_23,
    Voltage_31,
    Current_1,
    Current_2,
    Current_3,
    Frequency,
    Temperature,
    Powerfactor,
    Efficiency,
    Irradiation,
    QAc,
    AlarmId,

    FirmwareVersion,
    FirmwareBuildYear,
    FirmwareBuildMonthDay,
    FirmwareBuildHourMinute,
    BootloaderVersion,

    //PID,
    RfHwVersion,
    RfFwVersion,

    ActivePowerControl,
    Partnumber,
    HardwareVersion,
    GridProfileCode,
    GridProfileVersion,

    PowerDc,
    MaxPower,
    MaxTemperature,
    Rssi,
    RssiIv,

    PowerState,
    LastHeartbeat,
    PayloadComplete,
    NumberOfActiveInverters,
    All = 0xFF
};

enum class InverterCategory : uint8_t {
    DcChannel1 = 1,
    DcChannel2 = 2,
    DcChannel3 = 3,
    DcChannel4 = 4,
    DcChannel5 = 5,
    DcChannel6 = 6,
    AcChannel = 7,
    Total,
    Status,
    Version,
    GridProfile,
    Unknown,
    All = 0xFF
};

enum class Calculation : uint8_t {
    YieldTotalAc = 0,
    YieldDayAc,
    VoltageDc,
    PowerSumDc,
    EfficiencyAc,
    IrradiationDc,
    MaxPowerAc,
    MaxPowerDc,
    MaxTemperature,
    VoltageAc, // 3-phase system, average
    CurrentAc // 3-phase system, average
};

struct EnumMapField {
    InverterField id;
    const char* name;
    const char* unit;
};

struct EnumMapCategory {
    InverterCategory id;
    const char* name;
};

constexpr EnumMapField inverterFields[] = {
    { InverterField::Voltage, "Voltage", "V"},
    { InverterField::Current, "Current", "A" },
    { InverterField::Power, "Power", "W" },
    { InverterField::YieldDay, "YieldDay", "Wh" },
    { InverterField::YieldTotal, "YieldTotal", "kWh" },
    { InverterField::Voltage_1N, "Voltage_1N", "V" },
    { InverterField::Voltage_2N, "Voltage_2N", "V" },
    { InverterField::Voltage_3N, "Voltage_3N", "V" },
    { InverterField::Voltage_12, "Voltage_12", "V" },
    { InverterField::Voltage_23, "Voltage_23", "V" },
    { InverterField::Voltage_31, "Voltage_31", "V" },
    { InverterField::Current_1, "Current_1", "A" },
    { InverterField::Current_2, "Current_2", "A" },
    { InverterField::Current_3, "Current_3", "A" },
    { InverterField::Frequency, "Frequency", "Hz" },
    { InverterField::Temperature, "Temperature", "°C" },
    { InverterField::Powerfactor, "Powerfactor", "" },
    { InverterField::Efficiency, "Efficiency", "%" },
    { InverterField::Irradiation, "Irradiation", "%" },
    { InverterField::QAc, "QAc", "var" },
    { InverterField::AlarmId, "AlarmId", "" },

    { InverterField::FirmwareVersion, "FirmwareVersion", "" },
    { InverterField::FirmwareBuildYear, "FirmwareBuildYear", "" },
    { InverterField::FirmwareBuildMonthDay, "FirmwareBuildMonthDay", "" },
    { InverterField::FirmwareBuildHourMinute, "FirmwareBuildHourMinute", "" },
    { InverterField::BootloaderVersion, "BootloaderVersion", "" },

    //{ InverterField::PID, "PID", "" },
    { InverterField::RfHwVersion, "RfHwVersion", "" },
    { InverterField::RfFwVersion, "RfFwVersion", "" },

    { InverterField::ActivePowerControl, "ActivePowerControl", "" },
    { InverterField::Partnumber, "Partnumber", "" },
    { InverterField::HardwareVersion, "HardwareVersion", "" },
    { InverterField::GridProfileCode, "GridProfileCode", "" },
    { InverterField::GridProfileVersion, "GridProfileVersion", "" },

    { InverterField::PowerDc, "PowerDc", "W" },
    { InverterField::MaxPower, "MaxPower", "W" },
    { InverterField::MaxTemperature, "MaxTemperature", "°C" },
    { InverterField::Rssi, "Rssi", "dBm" },
    { InverterField::RssiIv, "RssiIv", "dBm" },
    { InverterField::PowerState, "PowerState", "" },
    { InverterField::LastHeartbeat, "LastHeartbeat", "" },
    { InverterField::PayloadComplete, "PayloadComplete", "" },
    { InverterField::NumberOfActiveInverters, "NumberOfActiveInverters", "" },
    { InverterField::All, "All", "" }
};

constexpr EnumMapCategory inverterCategories[] = {
    { InverterCategory::DcChannel1, "Dc1" },
    { InverterCategory::DcChannel2, "Dc2" },
    { InverterCategory::DcChannel3, "Dc3" },
    { InverterCategory::DcChannel4, "Dc4" },
    { InverterCategory::DcChannel5, "Dc5" },
    { InverterCategory::DcChannel6, "Dc6" },
    { InverterCategory::AcChannel, "Ac" },
    { InverterCategory::Total, "Total" },
    { InverterCategory::Status, "Status" },
    { InverterCategory::Version, "Version" },
    { InverterCategory::GridProfile, "Grid" },
    { InverterCategory::Unknown, "Unknown" },
    { InverterCategory::All, "All" }
};

// DataAssignment to be a multiple of uin32_t otherwise padding will reduce performance
struct DataAssignment {
    InverterField field;
    InverterCategory category;
    uint8_t offset; // offset in payload buffer
    uint8_t length; // number of bytes in payload buffer
    uint16_t divisor;
};

struct Parser {
    const DataAssignment* assign;
    uint8_t length = 0;
    uint8_t pyldLen = 0; // expected payload length for plausibility check

    constexpr Parser()
        : assign (nullptr)
        , length (0)
        , pyldLen (0)
    {}

    constexpr Parser(const DataAssignment* assign, const uint8_t length, const uint8_t pyldLen)
        : assign (assign)
        , length (length)
        , pyldLen (pyldLen)
    {}
};

template<uint8_t N>
constexpr uint8_t arrayLength(const DataAssignment (&)[N]) { return N; }

static constexpr uint16_t CommandCalc = 0xffff;
inline constexpr DataAssignment EmptyAssignment[] = { InverterField::All, InverterCategory::Unknown, 0, 0, 0 };

inline constexpr DataAssignment InfoAssignment[] = {
    { InverterField::FirmwareVersion,         InverterCategory::Version, 0, 2, 1 },
    { InverterField::FirmwareBuildYear,       InverterCategory::Version, 2, 2, 1 },
    { InverterField::FirmwareBuildMonthDay,   InverterCategory::Version, 4, 2, 1 },
    { InverterField::FirmwareBuildHourMinute, InverterCategory::Version, 6, 2, 1 },
    { InverterField::BootloaderVersion,       InverterCategory::Version, 8, 2, 1 }
};
constexpr uint8_t InfoAssignmentListLength = arrayLength(InfoAssignment);
constexpr uint8_t InfoAssignmentPayloadLength = 14;


inline constexpr DataAssignment SimpleInfoAssignment[] = {
    { InverterField::Partnumber,         InverterCategory::Version,  2, 4, 1 },
    { InverterField::HardwareVersion,    InverterCategory::Version,  6, 2, 1 },
    { InverterField::GridProfileCode,    InverterCategory::GridProfile,  8, 2, 1 },
    { InverterField::GridProfileVersion, InverterCategory::GridProfile, 10, 2, 1 }
};
constexpr uint8_t SimpleInfoAssignmentListLength = arrayLength(SimpleInfoAssignment);
constexpr uint8_t SimpleInfoAssignmentPayloadLength = 14;


inline constexpr DataAssignment RfVersionAssignment[] = {
  /*{ InverterField::PID,         InverterCategory::Status,   0, 2, 1 },
    { InverterField::IvSN,        InverterCategory::Status,   2, 4, 1 }, */
    { InverterField::RfHwVersion, InverterCategory::Version,  6, 4, 1 },
    { InverterField::RfFwVersion, InverterCategory::Version, 10, 4, 1 }
};
constexpr uint8_t RfVersionAssignmentListLength = arrayLength(RfVersionAssignment);
constexpr uint8_t RfVersionAssignmentPayloadLength = 14;

inline constexpr DataAssignment RssiAssignment[] = {
    { InverterField::RssiIv, InverterCategory::Status, 1, 1, 1 }
};
constexpr uint8_t RssiAssignmentListLength = arrayLength(RssiAssignment);
constexpr uint8_t RssiAssignmentPayloadLength = 2;



inline constexpr DataAssignment SystemConfigParaAssignment[] = {
    { InverterField::ActivePowerControl,    InverterCategory::Status, 2, 2, 10   }/*,
    { InverterField::ReactivePowerControl,  CH0, 4, 2, 10   },
    { InverterField::PowerFactorControl,    CH0, 6, 2, 1000 }*/
};
constexpr uint8_t SystemConfigParaAssignmentListLength = arrayLength(SystemConfigParaAssignment);
constexpr uint8_t SystemConfigParaAssignmentPayloadLength = 14;
constexpr uint8_t SystemConfigParaAssignmentPayloadLengthNew = 36;


inline constexpr DataAssignment AlarmDataAssignment[] = {
    { InverterField::AlarmId, InverterCategory::Status, 0, 2, 1 }
};
constexpr uint8_t AlarmDataAssignmentListLength = arrayLength(AlarmDataAssignment);
constexpr uint8_t AlarmDataAssignmentPayloadLength = 0; // 0 equals no check of length
constexpr uint8_t AlarmDataLogEntryLength = 12;


constexpr uint8_t LossRatePayloadLength = 4;

//-------------------------------------
// HM300, HM350, HM400, HMS-350, HMS-500
//-------------------------------------
inline constexpr DataAssignment Inverter1InputAssignment[] = {
    { InverterField::Voltage,     InverterCategory::DcChannel1,  2, 2,   10 },
    { InverterField::Current,     InverterCategory::DcChannel1,  4, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel1,  6, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel1,  8, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel1, 12, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel1, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel1), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel1, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel1), CommandCalc },

    { InverterField::Voltage,        InverterCategory::AcChannel, 14, 2,   10 },
    { InverterField::Frequency,      InverterCategory::AcChannel, 16, 2,  100 },
    { InverterField::Power,          InverterCategory::AcChannel, 18, 2,   10 },
    { InverterField::QAc,            InverterCategory::AcChannel, 20, 2,   10 }, // signed
    { InverterField::Current,        InverterCategory::AcChannel, 22, 2,  100 },
    { InverterField::Powerfactor,    InverterCategory::AcChannel, 24, 2, 1000 }, // signed
    { InverterField::Temperature,    InverterCategory::Status,    26, 2,   10 }, // signed
    { InverterField::AlarmId,        InverterCategory::Status,    28, 2,    1 },
    { InverterField::YieldDay,       InverterCategory::Total,  static_cast<uint8_t>(Calculation::YieldDayAc), 0, CommandCalc },
    { InverterField::YieldTotal,     InverterCategory::Total,  static_cast<uint8_t>(Calculation::YieldTotalAc), 0, CommandCalc },
    { InverterField::PowerDc,        InverterCategory::Total,  static_cast<uint8_t>(Calculation::PowerSumDc), 0, CommandCalc },
    { InverterField::Efficiency,     InverterCategory::Status, static_cast<uint8_t>(Calculation::EfficiencyAc), 0, CommandCalc },
    { InverterField::MaxPower,       InverterCategory::AcChannel, static_cast<uint8_t>(Calculation::MaxPowerAc), 0, CommandCalc },
    { InverterField::MaxTemperature, InverterCategory::Status, static_cast<uint8_t>(Calculation::MaxTemperature), 0, CommandCalc }
};
constexpr uint8_t Inverter1InputAssignmentListLength = arrayLength(Inverter1InputAssignment);
constexpr uint8_t Inverter1InputAssignmentPayloadLength = 30;


//-------------------------------------
// HM600, HM700, HM800
//-------------------------------------
inline constexpr DataAssignment HmSeries2InputAssignment[] = {
    { InverterField::Voltage,     InverterCategory::DcChannel1,  2, 2, 10   },
    { InverterField::Current,     InverterCategory::DcChannel1,  4, 2, 100  },
    { InverterField::Power,       InverterCategory::DcChannel1,  6, 2, 10   },
    { InverterField::YieldTotal,  InverterCategory::DcChannel1, 14, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel1, 22, 2, 1    },
    { InverterField::Irradiation, InverterCategory::DcChannel1, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel1), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel1, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel1), CommandCalc },

    { InverterField::Voltage,     InverterCategory::DcChannel2,  8, 2, 10   },
    { InverterField::Current,     InverterCategory::DcChannel2, 10, 2, 100  },
    { InverterField::Power,       InverterCategory::DcChannel2, 12, 2, 10   },
    { InverterField::YieldTotal,  InverterCategory::DcChannel2, 18, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel2, 24, 2, 1    },
    { InverterField::Irradiation, InverterCategory::DcChannel2, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel2), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel2, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel2), CommandCalc },

    { InverterField::Voltage,        InverterCategory::AcChannel, 26, 2, 10   },
    { InverterField::Current,        InverterCategory::AcChannel, 34, 2, 100  },
    { InverterField::Power,          InverterCategory::AcChannel, 30, 2, 10   },
    { InverterField::QAc,            InverterCategory::AcChannel, 32, 2, 10   }, // signed!
    { InverterField::Frequency,      InverterCategory::AcChannel, 28, 2, 100  },
    { InverterField::Powerfactor,    InverterCategory::AcChannel, 36, 2, 1000 }, // signed!
    { InverterField::Temperature,    InverterCategory::Status,    38, 2, 10   }, // signed!
    { InverterField::AlarmId,        InverterCategory::Status,    40, 2, 1    },
    { InverterField::YieldDay,       InverterCategory::Total,  static_cast<uint8_t>(Calculation::YieldDayAc), 0, CommandCalc },
    { InverterField::YieldTotal,     InverterCategory::Total,  static_cast<uint8_t>(Calculation::YieldTotalAc), 0, CommandCalc },
    { InverterField::PowerDc,        InverterCategory::Total,  static_cast<uint8_t>(Calculation::PowerSumDc), 0, CommandCalc },
    { InverterField::Efficiency,     InverterCategory::Status, static_cast<uint8_t>(Calculation::EfficiencyAc), 0, CommandCalc },
    { InverterField::MaxPower,       InverterCategory::AcChannel, static_cast<uint8_t>(Calculation::MaxPowerAc), 0, CommandCalc },
    { InverterField::MaxTemperature, InverterCategory::Status, static_cast<uint8_t>(Calculation::MaxTemperature), 0, CommandCalc }

};
constexpr uint8_t HmSeries2InputAssignmentListLength = arrayLength(HmSeries2InputAssignment);
constexpr uint8_t HmSeries2InputAssignmentPayloadLength = 42;


//-------------------------------------
// HMS-800, HMS-1000
//-------------------------------------
inline constexpr DataAssignment HmsSeries2InputAssignment[] = {
    { InverterField::Voltage,     InverterCategory::DcChannel1,  2, 2,   10 },
    { InverterField::Current,     InverterCategory::DcChannel1,  6, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel1, 10, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel1, 14, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel1, 22, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel1, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel1), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel1, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel1), CommandCalc },

    { InverterField::Voltage,     InverterCategory::DcChannel2,  4, 2,   10 },
    { InverterField::Current,     InverterCategory::DcChannel2,  8, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel2, 12, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel2, 18, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel2, 24, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel2, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel2), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel2, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel2), CommandCalc },

    { InverterField::Voltage,        InverterCategory::AcChannel, 26, 2,   10 },
    { InverterField::Frequency,      InverterCategory::AcChannel, 28, 2,  100 },
    { InverterField::Power,          InverterCategory::AcChannel, 30, 2,   10 },
    { InverterField::QAc,            InverterCategory::AcChannel, 32, 2,   10 }, // signed!
    { InverterField::Current,        InverterCategory::AcChannel, 34, 2,  100 },
    { InverterField::Powerfactor,    InverterCategory::AcChannel, 36, 2, 1000 }, // signed!
    { InverterField::Temperature,    InverterCategory::Status,    38, 2,   10 }, // signed!
    { InverterField::AlarmId,        InverterCategory::Status,    40, 2,    1 },
    { InverterField::YieldDay,       InverterCategory::Total,  static_cast<uint8_t>(Calculation::YieldDayAc), 0, CommandCalc },
    { InverterField::YieldTotal,     InverterCategory::Total,  static_cast<uint8_t>(Calculation::YieldTotalAc), 0, CommandCalc },
    { InverterField::PowerDc,        InverterCategory::Total,  static_cast<uint8_t>(Calculation::PowerSumDc), 0, CommandCalc },
    { InverterField::Efficiency,     InverterCategory::Status, static_cast<uint8_t>(Calculation::EfficiencyAc), 0, CommandCalc },
    { InverterField::MaxPower,       InverterCategory::AcChannel, static_cast<uint8_t>(Calculation::MaxPowerAc), 0, CommandCalc },
    { InverterField::MaxTemperature, InverterCategory::Status, static_cast<uint8_t>(Calculation::MaxTemperature), 0, CommandCalc }

};
constexpr uint8_t HmsSeries2InputAssignmentListLength = arrayLength(HmsSeries2InputAssignment);
constexpr uint8_t HmsSeries2InputAssignmentPayloadLength = 42;


//-------------------------------------
// HM1200, HM1500
//-------------------------------------
inline constexpr DataAssignment HmSeries4InputAssignment[] = {
    { InverterField::Voltage,     InverterCategory::DcChannel1,  2, 2,   10 },
    { InverterField::Current,     InverterCategory::DcChannel1,  4, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel1,  8, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel1, 12, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel1, 20, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel1, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel1), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel1, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel1), CommandCalc },

    { InverterField::Voltage,     InverterCategory::DcChannel2, static_cast<uint8_t>(Calculation::VoltageDc), static_cast<uint8_t>(InverterCategory::DcChannel1), CommandCalc },
    { InverterField::Current,     InverterCategory::DcChannel2,  6, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel2, 10, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel2, 16, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel2, 22, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel2, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel2), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel2, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel2), CommandCalc },

    { InverterField::Voltage,     InverterCategory::DcChannel3, 24, 2,   10 },
    { InverterField::Current,     InverterCategory::DcChannel3, 26, 2,  100 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel3, 34, 4, 1000 },
    { InverterField::Power,       InverterCategory::DcChannel3, 30, 2,   10 },
    { InverterField::YieldDay,    InverterCategory::DcChannel3, 42, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel3, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel3), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel3, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel3), CommandCalc },

    { InverterField::Voltage,     InverterCategory::DcChannel4, static_cast<uint8_t>(Calculation::VoltageDc), static_cast<uint8_t>(InverterCategory::DcChannel3), CommandCalc },
    { InverterField::Current,     InverterCategory::DcChannel4, 28, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel4, 32, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel4, 38, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel4, 44, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel4, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel4), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel4, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel4), CommandCalc },

    { InverterField::Voltage,        InverterCategory::AcChannel, 46, 2, 10   },
    { InverterField::Frequency,      InverterCategory::AcChannel, 48, 2, 100  },
    { InverterField::Power,          InverterCategory::AcChannel, 50, 2, 10   },
    { InverterField::QAc,            InverterCategory::AcChannel, 52, 2, 10   }, // signed!
    { InverterField::Current,        InverterCategory::AcChannel, 54, 2, 100  },
    { InverterField::Powerfactor,    InverterCategory::AcChannel, 56, 2, 1000 }, // signed!
    { InverterField::Temperature,    InverterCategory::Status,    58, 2, 10   }, // signed!
    { InverterField::AlarmId,        InverterCategory::Status,    60, 2, 1    },
    { InverterField::YieldDay,       InverterCategory::Total,  static_cast<uint8_t>(Calculation::YieldDayAc), 0, CommandCalc },
    { InverterField::YieldTotal,     InverterCategory::Total,  static_cast<uint8_t>(Calculation::YieldTotalAc), 0, CommandCalc },
    { InverterField::PowerDc,        InverterCategory::Total,  static_cast<uint8_t>(Calculation::PowerSumDc), 0, CommandCalc },
    { InverterField::Efficiency,     InverterCategory::Status, static_cast<uint8_t>(Calculation::EfficiencyAc), 0, CommandCalc },
    { InverterField::MaxPower,       InverterCategory::AcChannel, static_cast<uint8_t>(Calculation::MaxPowerAc),0, CommandCalc },
    { InverterField::MaxTemperature, InverterCategory::Status, static_cast<uint8_t>(Calculation::MaxTemperature), 0, CommandCalc }
};
constexpr uint8_t HmSeries4InputAssignmentListLength = arrayLength(HmSeries4InputAssignment);
constexpr uint8_t HmSeries4InputAssignmentPayloadLength = 62;


//-------------------------------------
// HMS-1600, HMS-1800, HMS-2000
//-------------------------------------
inline constexpr DataAssignment HmsSeries4InputAssignment[] = {
    { InverterField::Voltage,     InverterCategory::DcChannel1,  2, 2,   10 },
    { InverterField::Current,     InverterCategory::DcChannel1,  6, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel1, 10, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel1, 14, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel1, 22, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel1, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel1), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel1, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel1), CommandCalc },

    { InverterField::Voltage,     InverterCategory::DcChannel2,  4, 2,   10 },
    { InverterField::Current,     InverterCategory::DcChannel2,  8, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel2, 12, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel2, 18, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel2, 24, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel2, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel2), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel2, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel2), CommandCalc },

    { InverterField::Voltage,     InverterCategory::DcChannel3, 26, 2,   10 },
    { InverterField::Current,     InverterCategory::DcChannel3, 30, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel3, 34, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel3, 38, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel3, 46, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel3, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel3), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel3, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel3), CommandCalc },

    { InverterField::Voltage,     InverterCategory::DcChannel4, 28, 2,   10 },
    { InverterField::Current,     InverterCategory::DcChannel4, 32, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel4, 36, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel4, 42, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel4, 48, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel4, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel4), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel4, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel4), CommandCalc },

    { InverterField::Voltage,        InverterCategory::AcChannel, 50, 2,   10 },
    { InverterField::Frequency,      InverterCategory::AcChannel, 52, 2,  100 },
    { InverterField::Power,          InverterCategory::AcChannel, 54, 2,   10 },
    { InverterField::QAc,            InverterCategory::AcChannel, 56, 2,   10 }, // signed!
    { InverterField::Current,        InverterCategory::AcChannel, 58, 2,  100 },
    { InverterField::Powerfactor,    InverterCategory::AcChannel, 60, 2, 1000 }, // signed!
    { InverterField::Temperature,    InverterCategory::Status,    62, 2,   10 }, // signed!
    { InverterField::AlarmId,        InverterCategory::Status,    64, 2,    1 },
    { InverterField::YieldDay,       InverterCategory::Total,  static_cast<uint8_t>(Calculation::YieldDayAc),   0, CommandCalc },
    { InverterField::YieldTotal,     InverterCategory::Total,  static_cast<uint8_t>(Calculation::YieldTotalAc),   0, CommandCalc },
    { InverterField::PowerDc,        InverterCategory::Total,  static_cast<uint8_t>(Calculation::PowerSumDc),  0, CommandCalc },
    { InverterField::Efficiency,     InverterCategory::Status, static_cast<uint8_t>(Calculation::EfficiencyAc),  0, CommandCalc },
    { InverterField::MaxPower,       InverterCategory::AcChannel, static_cast<uint8_t>(Calculation::MaxPowerAc), 0, CommandCalc },
    { InverterField::MaxTemperature, InverterCategory::Status, static_cast<uint8_t>(Calculation::MaxTemperature),   0, CommandCalc }
};
constexpr uint8_t HmsSeries4InputAssignmentListLength = arrayLength(HmsSeries4InputAssignment);
constexpr uint8_t HmsSeries4InputAssignmentPayloadLength = 66;



//-------------------------------------
// MIT-5000-8T
// Reports 4 MPPT channels; each MPPT aggregates two physical panel inputs.
//-------------------------------------
inline constexpr DataAssignment MitSeries4InputAssignment[] = {
    { InverterField::Voltage,     InverterCategory::DcChannel1,  2, 2,   10 },
    { InverterField::Current,     InverterCategory::DcChannel1,  4, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel1,  6, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel1,  8, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel1, 12, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel1, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel1), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel1, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel1), CommandCalc },

    { InverterField::Voltage,     InverterCategory::DcChannel2, 14, 2,   10 },
    { InverterField::Current,     InverterCategory::DcChannel2, 16, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel2, 18, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel2, 20, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel2, 24, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel2, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel2), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel2, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel2), CommandCalc },

    { InverterField::Voltage,     InverterCategory::DcChannel3, 26, 2,   10 },
    { InverterField::Current,     InverterCategory::DcChannel3, 28, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel3, 30, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel3, 32, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel3, 36, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel3, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel3), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel3, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel3), CommandCalc },

    { InverterField::Voltage,     InverterCategory::DcChannel4, 38, 2,   10 },
    { InverterField::Current,     InverterCategory::DcChannel4, 40, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel4, 42, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel4, 44, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel4, 48, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel4, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel4), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel4, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel4), CommandCalc },

    { InverterField::Voltage_1N,     InverterCategory::AcChannel, 50, 2,   10 },
    { InverterField::Voltage_2N,     InverterCategory::AcChannel, 52, 2,   10 },
    { InverterField::Voltage_3N,     InverterCategory::AcChannel, 54, 2,   10 },
    { InverterField::Voltage_12,     InverterCategory::AcChannel, 56, 2,   10 },
    { InverterField::Voltage_23,     InverterCategory::AcChannel, 58, 2,   10 },
    { InverterField::Voltage_31,     InverterCategory::AcChannel, 60, 2,   10 },
    { InverterField::Voltage,        InverterCategory::AcChannel, static_cast<uint8_t>(Calculation::VoltageAc), 0, CommandCalc },
    { InverterField::Frequency,      InverterCategory::AcChannel, 62, 2,  100 },
    { InverterField::Power,          InverterCategory::AcChannel, 66, 2,   10 },
    { InverterField::QAc,            InverterCategory::AcChannel, 64, 2,   10 }, // signed!
    { InverterField::Current_1,      InverterCategory::AcChannel, 72, 2,  100 },
    { InverterField::Current_2,      InverterCategory::AcChannel, 74, 2,  100 },
    { InverterField::Current_3,      InverterCategory::AcChannel, 76, 2,  100 },
    { InverterField::Current,        InverterCategory::AcChannel, static_cast<uint8_t>(Calculation::CurrentAc), 0, CommandCalc },
    { InverterField::Powerfactor,    InverterCategory::AcChannel, 78, 2, 1000 }, // signed!
    { InverterField::Temperature,    InverterCategory::Status,    80, 2,   10 }, // signed!
    { InverterField::AlarmId,        InverterCategory::Status,    82, 2,    1 },
    { InverterField::YieldDay,       InverterCategory::Total,  static_cast<uint8_t>(Calculation::YieldDayAc),     0, CommandCalc },
    { InverterField::YieldTotal,     InverterCategory::Total,  static_cast<uint8_t>(Calculation::YieldTotalAc),   0, CommandCalc },
    { InverterField::PowerDc,        InverterCategory::Total,  static_cast<uint8_t>(Calculation::PowerSumDc),     0, CommandCalc },
    { InverterField::Efficiency,     InverterCategory::Status, static_cast<uint8_t>(Calculation::EfficiencyAc),   0, CommandCalc },
    { InverterField::MaxPower,       InverterCategory::AcChannel, static_cast<uint8_t>(Calculation::MaxPowerAc),   0, CommandCalc },
    { InverterField::MaxTemperature, InverterCategory::Status, static_cast<uint8_t>(Calculation::MaxTemperature), 0, CommandCalc }
};
constexpr uint8_t MitSeries4InputAssignmentListLength = arrayLength(MitSeries4InputAssignment);
constexpr uint8_t MitSeries4InputAssignmentPayloadLength = 90;
constexpr uint8_t MitSeries4InputAssignmentPayloadLengthNew = 94;

//-------------------------------------
// HMT-1600, HMT-1800, HMT-2000
//-------------------------------------
inline constexpr DataAssignment HmtSeries4InputAssignment[] = {
    { InverterField::Voltage,     InverterCategory::DcChannel1,  2, 2,   10 },
    { InverterField::Current,     InverterCategory::DcChannel1,  4, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel1,  8, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel1, 12, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel1, 20, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel1, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel1), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel1, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel1), CommandCalc },

    { InverterField::Voltage,     InverterCategory::DcChannel2, static_cast<uint8_t>(Calculation::VoltageDc), static_cast<uint8_t>(InverterCategory::DcChannel1), CommandCalc },
    { InverterField::Current,     InverterCategory::DcChannel2,  6, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel2, 10, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel2, 16, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel2, 22, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel2, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel2), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel2, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel2), CommandCalc },

    { InverterField::Voltage,     InverterCategory::DcChannel3, 24, 2,   10 },
    { InverterField::Current,     InverterCategory::DcChannel3, 26, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel3, 30, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel3, 34, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel3, 42, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel3, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel3), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel3, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel3), CommandCalc },

    { InverterField::Voltage,     InverterCategory::DcChannel4, static_cast<uint8_t>(Calculation::VoltageDc), static_cast<uint8_t>(InverterCategory::DcChannel3), CommandCalc },
    { InverterField::Current,     InverterCategory::DcChannel4, 28, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel4, 32, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel4, 38, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel4, 44, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel4, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel4), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel4, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel4), CommandCalc },

    { InverterField::Voltage_1N,     InverterCategory::AcChannel, 68, 2,   10 },
    { InverterField::Voltage_2N,     InverterCategory::AcChannel, 70, 2,   10 },
    { InverterField::Voltage_3N,     InverterCategory::AcChannel, 72, 2,   10 },
    { InverterField::Voltage_12,     InverterCategory::AcChannel, 74, 2,   10 },
    { InverterField::Voltage_23,     InverterCategory::AcChannel, 76, 2,   10 },
    { InverterField::Voltage_31,     InverterCategory::AcChannel, 78, 2,   10 },
    { InverterField::Frequency,      InverterCategory::AcChannel, 80, 2,  100 },
    { InverterField::Power,          InverterCategory::AcChannel, 82, 2,   10 },
    { InverterField::QAc,            InverterCategory::AcChannel, 84, 2,   10 }, // signed!
    { InverterField::Current_1,      InverterCategory::AcChannel, 86, 2,  100 },
    { InverterField::Current_1,      InverterCategory::AcChannel, 88, 2,  100 },
    { InverterField::Current_1,      InverterCategory::AcChannel, 90, 2,  100 },
    { InverterField::Powerfactor,    InverterCategory::AcChannel, 92, 2, 1000 }, // signed!
    { InverterField::Temperature,    InverterCategory::Status,    94, 2,   10 }, // signed!
    { InverterField::AlarmId,        InverterCategory::Status,    96, 2,    1 },
    { InverterField::YieldDay,       InverterCategory::Total,  static_cast<uint8_t>(Calculation::YieldDayAc),     0, CommandCalc },
    { InverterField::YieldTotal,     InverterCategory::Total,  static_cast<uint8_t>(Calculation::YieldTotalAc),   0, CommandCalc },
    { InverterField::PowerDc,        InverterCategory::Total,  static_cast<uint8_t>(Calculation::PowerSumDc),     0, CommandCalc },
    { InverterField::Efficiency,     InverterCategory::Status, static_cast<uint8_t>(Calculation::EfficiencyAc),   0, CommandCalc },
    { InverterField::MaxPower,       InverterCategory::AcChannel, static_cast<uint8_t>(Calculation::MaxPowerAc),     0, CommandCalc },
    { InverterField::MaxTemperature, InverterCategory::Status, static_cast<uint8_t>(Calculation::MaxTemperature), 0, CommandCalc }
};
constexpr uint8_t HmtSeries4InputAssignmentListLength = arrayLength(HmtSeries4InputAssignment);
constexpr uint8_t HmtSeries4InputAssignmentPayloadLength = 98;


//-------------------------------------
// HMT-1800, HMT-2250
//-------------------------------------
inline constexpr DataAssignment HmtSeries6InputAssignment[] = {
    { InverterField::Voltage,     InverterCategory::DcChannel1,  2, 2,   10 },
    { InverterField::Current,     InverterCategory::DcChannel1,  4, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel1,  8, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel1, 12, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel1, 20, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel1, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel1), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel1, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel1), CommandCalc },

    { InverterField::Voltage,     InverterCategory::DcChannel2, static_cast<uint8_t>(Calculation::VoltageDc), static_cast<uint8_t>(InverterCategory::DcChannel1), CommandCalc },
    { InverterField::Current,     InverterCategory::DcChannel2,  6, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel2, 10, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel2, 16, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel2, 22, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel2, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel2), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel2, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel2), CommandCalc },

    { InverterField::Voltage,     InverterCategory::DcChannel3, 24, 2,   10 },
    { InverterField::Current,     InverterCategory::DcChannel3, 26, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel3, 30, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel3, 34, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel3, 42, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel3, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel3), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel3, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel3), CommandCalc },

    { InverterField::Voltage,     InverterCategory::DcChannel4, static_cast<uint8_t>(Calculation::VoltageDc), static_cast<uint8_t>(InverterCategory::DcChannel3), CommandCalc },
    { InverterField::Current,     InverterCategory::DcChannel4, 28, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel4, 32, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel4, 38, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel4, 44, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel4, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel4), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel4, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel4), CommandCalc },

    { InverterField::Voltage,     InverterCategory::DcChannel5, 46, 2,   10 },
    { InverterField::Current,     InverterCategory::DcChannel5, 48, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel5, 52, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel5, 56, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel5, 64, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel5, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel5), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel5, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel5), CommandCalc },

    { InverterField::Voltage,     InverterCategory::DcChannel6, static_cast<uint8_t>(Calculation::VoltageDc), static_cast<uint8_t>(InverterCategory::DcChannel5), CommandCalc },
    { InverterField::Current,     InverterCategory::DcChannel6, 50, 2,  100 },
    { InverterField::Power,       InverterCategory::DcChannel6, 54, 2,   10 },
    { InverterField::YieldTotal,  InverterCategory::DcChannel6, 60, 4, 1000 },
    { InverterField::YieldDay,    InverterCategory::DcChannel6, 66, 2,    1 },
    { InverterField::Irradiation, InverterCategory::DcChannel6, static_cast<uint8_t>(Calculation::IrradiationDc), static_cast<uint8_t>(InverterCategory::DcChannel6), CommandCalc },
    { InverterField::MaxPower,    InverterCategory::DcChannel6, static_cast<uint8_t>(Calculation::MaxPowerDc), static_cast<uint8_t>(InverterCategory::DcChannel6), CommandCalc },

    { InverterField::Voltage_1N,     InverterCategory::AcChannel, 68, 2,   10 },
    { InverterField::Voltage_2N,     InverterCategory::AcChannel, 70, 2,   10 },
    { InverterField::Voltage_3N,     InverterCategory::AcChannel, 72, 2,   10 },
    { InverterField::Voltage_12,     InverterCategory::AcChannel, 74, 2,   10 },
    { InverterField::Voltage_23,     InverterCategory::AcChannel, 76, 2,   10 },
    { InverterField::Voltage_31,     InverterCategory::AcChannel, 78, 2,   10 },
    { InverterField::Voltage,        InverterCategory::AcChannel, static_cast<uint8_t>(Calculation::VoltageAc), 0, CommandCalc },
    { InverterField::Frequency,      InverterCategory::AcChannel, 80, 2,  100 },
    { InverterField::Power,          InverterCategory::AcChannel, 82, 2,   10 },
    { InverterField::QAc,            InverterCategory::AcChannel, 84, 2,   10 }, // signed!
    { InverterField::Current_1,      InverterCategory::AcChannel, 86, 2,  100 },
    { InverterField::Current_2,      InverterCategory::AcChannel, 88, 2,  100 },
    { InverterField::Current_3,      InverterCategory::AcChannel, 90, 2,  100 },
    { InverterField::Current,        InverterCategory::AcChannel, static_cast<uint8_t>(Calculation::CurrentAc), 0, CommandCalc },
    { InverterField::Powerfactor,    InverterCategory::AcChannel, 92, 2, 1000 }, // signed!
    { InverterField::Temperature,    InverterCategory::Status,    94, 2,   10 }, // signed!
    { InverterField::AlarmId,        InverterCategory::Status,    96, 2,    1 },
    { InverterField::YieldDay,       InverterCategory::Total,  static_cast<uint8_t>(Calculation::YieldDayAc), 0, CommandCalc },
    { InverterField::YieldTotal,     InverterCategory::Total,  static_cast<uint8_t>(Calculation::YieldTotalAc), 0, CommandCalc },
    { InverterField::PowerDc,        InverterCategory::Total,  static_cast<uint8_t>(Calculation::PowerSumDc), 0, CommandCalc },
    { InverterField::Efficiency,     InverterCategory::Status, static_cast<uint8_t>(Calculation::EfficiencyAc), 0, CommandCalc },
    { InverterField::MaxPower,       InverterCategory::AcChannel, static_cast<uint8_t>(Calculation::MaxPowerAc), 0, CommandCalc },
    { InverterField::MaxTemperature, InverterCategory::Status, static_cast<uint8_t>(Calculation::MaxTemperature), 0, CommandCalc }
};
constexpr uint8_t HmtSeries6InputAssignmentListLength = arrayLength(HmtSeries6InputAssignment);
constexpr uint8_t HmtSeries6InputAssignmentPayloadLength = 98;

}// namespace

#endif /* __AHOY_INVERTER_DATA_FIELDS_HPP__ */
