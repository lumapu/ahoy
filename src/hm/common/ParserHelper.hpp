//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __PARSERHELPER_HPP__
    #define __PARSERHELPER_HPP__

    #include "hm/common/InverterDataFields.hpp"

namespace AhoyLib {

class ParserHelper {
    public:
        static const DataAssignment* findAssignment(const Parser& parser, const InverterField& field,
                                                    const InverterCategory category) {
            for (size_t i = 0; i < parser.length; ++i) {
                if (parser.assign[i].field == field && parser.assign[i].category == category)
                    return &parser.assign[i];
            }
            return nullptr;
        }

        static float getValue(const Parser& parser, const InverterField& field, const InverterCategory category,
                              const uint8_t* payload) {
            for (size_t i = 0; i < parser.length; ++i) {
                if ((parser.assign[i].field == field) && (parser.assign[i].category == category))
                    return assignment2Value<float>(parser.assign[i], payload);
            }
            return 0;
        }

        template <class T> static T assignment2Value(const DataAssignment& assign, const uint8_t* payload) {
            uint32_t val = 0;
            uint8_t ptr  = assign.offset;
            uint8_t end  = assign.offset + assign.length;

            do {
                val <<= 8;
                val |= payload[ptr];
            } while (++ptr != end);

            if (InverterField::RssiIv == assign.field) {
                // inverter RSSI is transmitted as signed 8 bit value
                return ((int8_t)val) / (T)(assign.divisor);
            } else if ((InverterField::Temperature == assign.field) || (InverterField::QAc == assign.field) ||
                       (InverterField::Powerfactor == assign.field)) {
                // signed fields - all of them are 16bits
                return ((int16_t)val) / (T)(assign.divisor);
            } else {
                if ((T)(assign.divisor) > 1)
                    return (T)(val) / (T)(assign.divisor);
                else
                    return (T)(val);
            }
        }

        static const char* categoryToChar(const InverterCategory& category) {
            for (const auto& cat : inverterCategories) {
                if (static_cast<uint8_t>(cat.id) == static_cast<uint8_t>(category))
                    return cat.name;
            }
            return "na";
        }

        static const char* fieldToChar(const InverterField& field) {
            for (const auto& fld : inverterFields) {
                if (static_cast<uint8_t>(fld.id) == static_cast<uint8_t>(field))
                    return fld.name;
            }
            return "na";
        }

        static const char* fieldUnitToChar(const InverterField& field) {
            for (const auto& fld : inverterFields) {
                if (static_cast<uint8_t>(fld.id) == static_cast<uint8_t>(field))
                    return fld.unit;
            }
            return "na";
        }
};

} // namespace AhoyLib

#endif /*__PARSERHELPER_HPP__*/
