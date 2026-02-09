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


        float calcYieldTotalCh0(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category);
        float calcYieldDayCh0(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category);
        float calcUdcCh(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category);
        float calcPowerDcCh0(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category);
        float calcEffiencyCh0(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category);
        float calcIrradiation(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category);
        float calcMaxPowerAcCh0(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category);
        float calcMaxPowerDc(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category);
        float calcMaxTemperature(Inverter *iv, Parser& parser, const uint8_t* payload, InverterCategory category);

    private:
        // list of all available functions, mapped in hmDefines.h
        static constexpr CalculationFunc calcFunctions[] = {
            { Calculation::YieldTotalAc,   &InverterProcessor::calcYieldTotalCh0  },
            { Calculation::YieldDayAc,     &InverterProcessor::calcYieldDayCh0    },
            { Calculation::VoltageDc,      &InverterProcessor::calcUdcCh          },
            { Calculation::PowerDcSum,     &InverterProcessor::calcPowerDcCh0     },
            { Calculation::EfficiencyAc,   &InverterProcessor::calcEffiencyCh0    },
            { Calculation::IrradiationDc,  &InverterProcessor::calcIrradiation    },
            { Calculation::MaxPowerAc,     &InverterProcessor::calcMaxPowerAcCh0  },
            { Calculation::MaxPowerDc,     &InverterProcessor::calcMaxPowerDc     },
            { Calculation::MaxTemperature, &InverterProcessor::calcMaxTemperature }
        };

    private:
        bool serialDebug;
        bool showAlarm223;
        Listener cbAlarm;
};

#endif /* __INVERTER_PROCESSOR_HPP__ */