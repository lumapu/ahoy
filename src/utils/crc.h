//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __CRC_HPP__
#define __CRC_HPP__

#include <Arduino.h>
#include <cstdint>

#define CRC8_INIT               0x00
#define CRC8_POLY               0x01

#define CRC16_MODBUS_POLYNOM    0xA001

namespace ah {
    uint8_t crc8(uint8_t buf[], uint8_t len);
    uint16_t crc16(uint8_t buf[], uint8_t len, uint16_t start = 0xffff);
    uint32_t crc32(const uint8_t* buf, uint32_t length);
}

#endif /*__CRC_HPP__*/
