//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __AHOY_TOTAL_AGGREGATOR_HPP__
#define __AHOY_TOTAL_AGGREGATOR_HPP__

#include <cstdint>
#include "HmInverter.hpp"

class AhoyTotalAggregator {
    public:
        AhoyTotalAggregator();
        virtual ~AhoyTotalAggregator() = default;

        void payloadEvent(const Inverter* iv, const uint8_t cmd);

    private:

};

#endif /* __AHOY_TOTAL_AGGREGATOR_HPP__ */