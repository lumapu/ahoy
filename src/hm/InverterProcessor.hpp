//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __INVERTER_PROCESSOR_HPP__
#define __INVERTER_PROCESSOR_HPP__

#pragma once

#include "HmInverter.hpp"

class InverterProcessor {
    private: /* types */
        using CalculationFunction = float (InverterProcessor::*)(Inverter*, Parser&, const uint8_t*, InverterCategory);
        using Listener = std::function<void(Inverter*)>;

        struct CalculationFunc {
            Calculation type;         // unique id
            CalculationFunction func; // function pointer
        };

    public:
        explicit InverterProcessor();
        virtual ~InverterProcessor() = default;

        void setup(bool serialDebug, bool showAlarm223);
        void setAlarmListener(Listener cb);

        bool processPayload(Inverter* iv, const uint8_t cmd, const uint8_t* payload, const uint8_t len, const int8_t rssi, const uint32_t ts);

    private:
        float runCalculation(Calculation c, Inverter* iv, Parser& parser, const uint8_t* payload, InverterCategory category);


        float calcYieldTotalAc(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category);
        float calcYieldDayAc(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category);
        float calcUdcCh(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category);
        float calcPowerDcSumAc(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category);
        float calcEffiencyAc(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category);
        float calcIrradiation(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category);
        float calcMaxPowerAc(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category);
        float calcMaxPowerDc(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category);
        float calcMaxTemperature(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category);

    private:
        // list of all available functions, mapped in hmDefines.h
        static constexpr CalculationFunc calcFunctions[] = {
            { Calculation::YieldTotalAc,   &InverterProcessor::calcYieldTotalAc   },
            { Calculation::YieldDayAc,     &InverterProcessor::calcYieldDayAc     },
            { Calculation::VoltageDc,      &InverterProcessor::calcUdcCh          },
            { Calculation::PowerSumDc,     &InverterProcessor::calcPowerDcSumAc   },
            { Calculation::EfficiencyAc,   &InverterProcessor::calcEffiencyAc     },
            { Calculation::IrradiationDc,  &InverterProcessor::calcIrradiation    },
            { Calculation::MaxPowerAc,     &InverterProcessor::calcMaxPowerAc     },
            { Calculation::MaxPowerDc,     &InverterProcessor::calcMaxPowerDc     },
            { Calculation::MaxTemperature, &InverterProcessor::calcMaxTemperature }
        };

    private:
        bool serialDebug;
        bool showAlarm223;
        Listener cbAlarm;
};

#endif /* __INVERTER_PROCESSOR_HPP__ */