//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __INVERTERPROCESSOR_HPP__
    #define __INVERTERPROCESSOR_HPP__

    #include "hm/HmInverter.hpp"

namespace AhoyLib {

class InverterProcessor {
    private: /* types */
        using CalculationFunction = std::tuple<float, uint32_t, uint16_t> (InverterProcessor::*)(
            Inverter*, AhoyLib::Parser&, const uint8_t*, AhoyLib::InverterCategory, uint32_t timestamp);

        struct CalculationFunc {
                AhoyLib::Calculation type; // unique id
                CalculationFunction func;  // function pointer
        };

    public:
        explicit InverterProcessor();
        virtual ~InverterProcessor() = default;

        static constexpr uint8_t MaxAlarmFilterCodes = 16;
        void setup(bool serialDebug, bool alarmFilterEnabled, const uint16_t* alarmFilterCodes,
                   uint8_t alarmFilterCount);

        bool processPayload(Inverter* iv, const HmPacketId pid, const HmSubCmd cmd, const uint8_t* payload,
                            const uint8_t len, const int8_t rssi, const uint32_t ts);

    private:
        std::tuple<float, uint32_t, uint16_t> runCalculation(AhoyLib::Calculation c, Inverter* iv,
                                                             AhoyLib::Parser& parser, const uint8_t* payload,
                                                             AhoyLib::InverterCategory category, uint32_t timestamp);

        std::tuple<float, uint32_t, uint16_t> calcYieldTotalAc(Inverter* iv, AhoyLib::Parser& parser,
                                                               const uint8_t* payload,
                                                               AhoyLib::InverterCategory category, uint32_t timestamp);
        std::tuple<float, uint32_t, uint16_t> calcYieldDayAc(Inverter* iv, AhoyLib::Parser& parser,
                                                             const uint8_t* payload, AhoyLib::InverterCategory category,
                                                             uint32_t timestamp);
        std::tuple<float, uint32_t, uint16_t> calcUdcCh(Inverter* iv, AhoyLib::Parser& parser, const uint8_t* payload,
                                                        AhoyLib::InverterCategory category, uint32_t timestamp);
        std::tuple<float, uint32_t, uint16_t> calcPowerDcSumAc(Inverter* iv, AhoyLib::Parser& parser,
                                                               const uint8_t* payload,
                                                               AhoyLib::InverterCategory category, uint32_t timestamp);
        std::tuple<float, uint32_t, uint16_t> calcEffiencyAc(Inverter* iv, AhoyLib::Parser& parser,
                                                             const uint8_t* payload, AhoyLib::InverterCategory category,
                                                             uint32_t timestamp);
        std::tuple<float, uint32_t, uint16_t> calcIrradiation(Inverter* iv, AhoyLib::Parser& parser,
                                                              const uint8_t* payload,
                                                              AhoyLib::InverterCategory category, uint32_t timestamp);
        std::tuple<float, uint32_t, uint16_t> calcMaxPowerAc(Inverter* iv, AhoyLib::Parser& parser,
                                                             const uint8_t* payload, AhoyLib::InverterCategory category,
                                                             uint32_t timestamp);
        std::tuple<float, uint32_t, uint16_t> calcMaxPowerDc(Inverter* iv, AhoyLib::Parser& parser,
                                                             const uint8_t* payload, AhoyLib::InverterCategory category,
                                                             uint32_t timestamp);
        std::tuple<float, uint32_t, uint16_t> calcMaxTemperature(Inverter* iv, AhoyLib::Parser& parser,
                                                                 const uint8_t* payload,
                                                                 AhoyLib::InverterCategory category,
                                                                 uint32_t timestamp);
        std::tuple<float, uint32_t, uint16_t> calcVoltageAc(Inverter* iv, AhoyLib::Parser& parser,
                                                            const uint8_t* payload, AhoyLib::InverterCategory category,
                                                            uint32_t timestamp);
        std::tuple<float, uint32_t, uint16_t> calcCurrentAc(Inverter* iv, AhoyLib::Parser& parser,
                                                            const uint8_t* payload, AhoyLib::InverterCategory category,
                                                            uint32_t timestamp);

    private:
        // list of all available functions, mapped in hmDefines.h
        static constexpr CalculationFunc calcFunctions[] = {
            {AhoyLib::Calculation::YieldTotalAc, &InverterProcessor::calcYieldTotalAc},
            {AhoyLib::Calculation::YieldDayAc, &InverterProcessor::calcYieldDayAc},
            {AhoyLib::Calculation::VoltageDc, &InverterProcessor::calcUdcCh},
            {AhoyLib::Calculation::PowerSumDc, &InverterProcessor::calcPowerDcSumAc},
            {AhoyLib::Calculation::EfficiencyAc, &InverterProcessor::calcEffiencyAc},
            {AhoyLib::Calculation::IrradiationDc, &InverterProcessor::calcIrradiation},
            {AhoyLib::Calculation::MaxPowerAc, &InverterProcessor::calcMaxPowerAc},
            {AhoyLib::Calculation::MaxPowerDc, &InverterProcessor::calcMaxPowerDc},
            {AhoyLib::Calculation::MaxTemperature, &InverterProcessor::calcMaxTemperature},
            {AhoyLib::Calculation::VoltageAc, &InverterProcessor::calcVoltageAc},
            {AhoyLib::Calculation::CurrentAc, &InverterProcessor::calcCurrentAc}};

    private:
        bool serialDebug;
        bool isAlarmFiltered(uint16_t code) const;

        bool alarmFilterEnabled;
        uint16_t alarmFilterCodes[MaxAlarmFilterCodes];
        uint8_t alarmFilterCount;
};

} // namespace AhoyLib

#endif /*__INVERTERPROCESSOR_HPP__*/
