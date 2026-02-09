//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __PARSER_HELPER_HPP__
#define __PARSER_HELPER_HPP__

#pragma once

#include "InverterDataFields.hpp"

namespace AhoyLib
{

class ParserHelper {
    public:
        static const DataAssignment* findAssignment(const Parser& parser, const InverterField& field, const InverterCategory category) {
            for (size_t i = 0; i < parser.length; ++i) {
                if (parser.assign[i].field == field && parser.assign[i].category == category)
                    return &parser.assign[i];
            }
            return nullptr;
        }

        static float getValue(const Parser& parser, const InverterField& field, const InverterCategory category, const uint8_t* payload) {
            for (size_t i = 0; i < parser.length; ++i) {
                if (parser.assign[i].field == field && parser.assign[i].category == category) {
                    uint32_t val = 0;
                    std::memcpy(&val, payload + parser.assign[i].offset, parser.assign[i].length);
                    if ((float)(parser.assign[i].divisor) > 1)
                        return (float)(val) / (float)(parser.assign[i].divisor);
                    else
                        return (float)(val);
                }
                return 0;
            }
            return 0;
        }


        template<class T>
        static T assignment2Value(const DataAssignment& assign, const uint8_t* payload) {
            uint32_t val = 0;
            uint8_t ptr = assign.offset;
            uint8_t end = assign.offset + assign.length;

            do {
                val <<= 8;
                val |= payload[ptr];
            } while(++ptr != end);

            if ((InverterField::Temperature == assign.field) || (InverterField::QAc == assign.field) || (InverterField::Powerfactor == assign.field)) {
                // signed fields
                return ((T)val) / (T)(assign.divisor);
            } else {
                if ((T)(assign.divisor) > 1)
                    return (T)(val) / (T)(assign.divisor);
                else
                    return (T)(val);
            }
        }
};


#endif /* __PARSER_HELPER_HPP */

} // namespace