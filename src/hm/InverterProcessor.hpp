//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __INVERTER_PROCESSOR_HPP__
#define __INVERTER_PROCESSOR_HPP__

#pragma once

#include "HmInverter.hpp"
namespace AhoyLib
{

class InverterProcessor {
    private: /* types */
        using CalculationFunction = float (InverterProcessor::*)(Inverter*, AhoyLib::Parser&, const uint8_t*, AhoyLib::InverterCategory);

        struct CalculationFunc {
            AhoyLib::Calculation type;         // unique id
            CalculationFunction func; // function pointer
        };

    public:
        explicit InverterProcessor();
        virtual ~InverterProcessor() = default;

        void setup(bool serialDebug, bool showAlarm223);

        bool processPayload(Inverter* iv, const uint8_t cmd, const uint8_t* payload, const uint8_t len, const int8_t rssi, const uint32_t ts);

    private:
        float runCalculation(AhoyLib::Calculation c, Inverter* iv, AhoyLib::Parser& parser, const uint8_t* payload, AhoyLib::InverterCategory category);

        float calcYieldTotalAc(Inverter *iv, AhoyLib::Parser& parser, const uint8_t* payload, AhoyLib::InverterCategory category);
        float calcYieldDayAc(Inverter *iv, AhoyLib::Parser& parser, const uint8_t* payload, AhoyLib::InverterCategory category);
        float calcUdcCh(Inverter *iv, AhoyLib::Parser& parser, const uint8_t* payload, AhoyLib::InverterCategory category);
        float calcPowerDcSumAc(Inverter *iv, AhoyLib::Parser& parser, const uint8_t* payload, AhoyLib::InverterCategory category);
        float calcEffiencyAc(Inverter *iv, AhoyLib::Parser& parser, const uint8_t* payload, AhoyLib::InverterCategory category);
        float calcIrradiation(Inverter *iv, AhoyLib::Parser& parser, const uint8_t* payload, AhoyLib::InverterCategory category);
        float calcMaxPowerAc(Inverter *iv, AhoyLib::Parser& parser, const uint8_t* payload, AhoyLib::InverterCategory category);
        float calcMaxPowerDc(Inverter *iv, AhoyLib::Parser& parser, const uint8_t* payload, AhoyLib::InverterCategory category);
        float calcMaxTemperature(Inverter *iv, AhoyLib::Parser& parser, const uint8_t* payload, AhoyLib::InverterCategory category);
        float calcVoltageAc(Inverter* iv, AhoyLib::Parser& parser, const uint8_t* payload, AhoyLib::InverterCategory category);
        float calcCurrentAc(Inverter* iv, AhoyLib::Parser& parser, const uint8_t* payload, AhoyLib::InverterCategory category);

    private:
        // list of all available functions, mapped in hmDefines.h
        static constexpr CalculationFunc calcFunctions[] = {
            { AhoyLib::Calculation::YieldTotalAc,   &InverterProcessor::calcYieldTotalAc   },
            { AhoyLib::Calculation::YieldDayAc,     &InverterProcessor::calcYieldDayAc     },
            { AhoyLib::Calculation::VoltageDc,      &InverterProcessor::calcUdcCh          },
            { AhoyLib::Calculation::PowerSumDc,     &InverterProcessor::calcPowerDcSumAc   },
            { AhoyLib::Calculation::EfficiencyAc,   &InverterProcessor::calcEffiencyAc     },
            { AhoyLib::Calculation::IrradiationDc,  &InverterProcessor::calcIrradiation    },
            { AhoyLib::Calculation::MaxPowerAc,     &InverterProcessor::calcMaxPowerAc     },
            { AhoyLib::Calculation::MaxPowerDc,     &InverterProcessor::calcMaxPowerDc     },
            { AhoyLib::Calculation::MaxTemperature, &InverterProcessor::calcMaxTemperature },
            { AhoyLib::Calculation::VoltageAc,      &InverterProcessor::calcVoltageAc      },
            { AhoyLib::Calculation::CurrentAc,      &InverterProcessor::calcCurrentAc      }
        };

    private:
        bool serialDebug;
        bool showAlarm223;
};

} // namespace

#endif /* __INVERTER_PROCESSOR_HPP__ */