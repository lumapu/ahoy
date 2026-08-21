//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __AHOYINVERTERINFO_HPP__
#define __AHOYINVERTERINFO_HPP__

#pragma once

#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <stdio.h>

#include "common/AhoyTypes.hpp"

namespace AhoyLib {

class AhoyInverterInfo {
    public: /* types */
        enum class Type : uint8_t
        {
            INV_TYPE_1CH = 0,
            INV_TYPE_2CH,
            INV_TYPE_4CH,
            INV_TYPE_6CH
        };

        AhoyInverterInfo(const HmSerial &serial);

        inline Type getType() const {
            return (Type)(this->numCh / 2u);
        }

    public:
        HmSerial serial;
        HmSerial radioId;
        Generation generation;
        uint8_t numCh;
        uint16_t prodYear;
        uint8_t prodKw;

        int8_t rssi;

        uint16_t firmwareVersion;
        uint16_t firmwareBuild[3]; // year, month / day, hour / minute
        uint16_t bootloaderVersion;

        uint32_t partNumber;
        uint16_t hardwareVersion;
        uint16_t gridProfileCode;
        uint16_t gridProfileVersion;

        uint16_t powerCapacity;

        //uint16_t radioPID;
        uint32_t radioHardwareVersion;
        uint32_t radioFirmwareVersion;
};

} // namespace

#endif /*__AHOYINVERTERINFO_HPP__*/
