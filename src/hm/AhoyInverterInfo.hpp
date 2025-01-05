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

#include "common/AhoyTypes.hpp" // e.g. AhoyLib::Serial

namespace AhoyLib
{

class AhoyInverterInfo
{
public: /* types */
    // commands
    enum class Command
    {
        DEV_INFO_SIMPLE     = 0x00, // 0x00
        DEV_INFO_ALL,               // 0x01
        SYS_CONFIG_PARA     = 0x05, // 0x05
        REAL_RUN_DATA_DEBUG = 0x0B, // 0x0B
        ALARM_DATA          = 0x11, // 0x11
        ALARM_UPDATE        = 0x12  // 0x12
    };

    struct HardwareInfo
    {
        uint32_t partNum;
        uint16_t version;
        uint16_t gridProfileCode;
        uint16_t gridProfileVersion;
    };

    struct FirmwareInfo
    {
        uint16_t version;
        uint16_t bootloaderVersion;
        uint8_t year; // only last 2 digits
        uint8_t month;
        uint8_t day;
        uint8_t hour;
        uint8_t min;
    };

    enum class Type : uint8_t
    {
        INV_TYPE_1CH = 0,
        INV_TYPE_2CH,
        INV_TYPE_4CH,
        INV_TYPE_6CH
    };

    AhoyInverterInfo(const HmSerial &serial);

    inline Type getType() const
    {
        return (Type)(this->numCh / 2u);
    }

public:
    HmSerial serial;
    Generation generation;
    uint8_t numCh;
    uint16_t prodYear;
    uint8_t prodKw;
};


} // namespace

#endif /*__AHOYINVERTERINFO_HPP__*/
